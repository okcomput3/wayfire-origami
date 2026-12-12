// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
#include <wayfire/plugin.hpp>
#include <wayfire/config/config-manager.hpp>
#include <wayfire/plugins/animate/animate.hpp>
#include <wayfire/plugins/common/shared-core-data.hpp>
#include <wayfire/opengl.hpp>
#include <wayfire/vulkan.hpp>
#include <wayfire/output.hpp>
#include <wayfire/workarea.hpp>
#include <wayfire/toplevel-view.hpp>
#include <wayfire/view-transform.hpp>
#include <drm_fourcc.h>
#include <cstddef>
#include "gles.hpp"
#include "software.hpp"
#include "swan.hpp"
#include "vert.h"
#include "frag.h"

namespace plane
{
using instruction = wf::scene::render_instruction_t;
using texture = std::shared_ptr<wf::texture_t>;

static wf::geometry_t geometry(box b) { return {b.x,b.y,b.width,b.height}; }

struct gpu
{
    OpenGL::program_t prog;
    bool compiled = false;
    std::shared_ptr<wf::vk::graphics_pipeline_t> pipeline;
    struct triangle { glm::vec4 p[3], attr[3]; glm::vec4 material; };

    ~gpu()
    {
        if (compiled)
            wf::gles::run_in_context_if_gles([&] { prog.free_resources(); });
    }

    bool gles(const instruction& data, const mesh& frame, const texture& tex)
    {
        const auto& v = frame.vertices;
        wf::gles_texture_t src(tex);
        if (!compiled)
        {
            prog.compile(gl_vertex, gl_fragment);
            compiled = true;
        }
        if (prog.get_program_id(src.type) <= 0) return false;
        static_assert(offsetof(vertex,w) == 2*sizeof(float));
        GLint old_buffer, unit, bound;
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &old_buffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(src.target == GL_TEXTURE_2D ? GL_TEXTURE_BINDING_2D :
            0x8D67 /* GL_TEXTURE_BINDING_EXTERNAL_OES */, &bound);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        prog.use(src.type);
        prog.set_active_texture(src);
        prog.uniformMatrix4f("projection", wf::gles::render_target_orthographic_projection(data.target));
        prog.uniform1f("opacity", frame.alpha);
        prog.uniform1f("paper", frame.paper);
        prog.attrib_pointer("position",3,sizeof(vertex), &v[0].xy);
        prog.attrib_pointer("coord",2,sizeof(vertex), &v[0].uv);
        prog.attrib_pointer("light",1,sizeof(vertex), &v[0].light);
        wf::gles::for_each_scissor_rect(data.target, data.damage, [&] {
            glDrawArrays(GL_TRIANGLES, 0, GLsizei(v.size()));
        });
        prog.deactivate();
        glBindBuffer(GL_ARRAY_BUFFER,old_buffer);
        glBindTexture(src.target,bound);
        glActiveTexture(unit);
        return true;
    }

    bool vulkan(wf::vulkan_render_state_t& state, wf::vk::command_buffer_t& cmd,
        const instruction& data, const mesh& frame, const texture& tex)
    {
        if (!pipeline)
        {
            auto ctx = state.get_context();
            auto vs = ctx->load_shader_module(airplane_vert,sizeof(airplane_vert));
            auto fs = ctx->load_shader_module(airplane_frag,sizeof(airplane_frag));
            if (!vs || !fs)
            {
                vkDestroyShaderModule(ctx->get_device(),vs,nullptr);
                vkDestroyShaderModule(ctx->get_device(),fs,nullptr);
                return false;
            }
            wf::vk::pipeline_params_t params{};
            params.shaders = {{VK_SHADER_STAGE_VERTEX_BIT,vs}, {VK_SHADER_STAGE_FRAGMENT_BIT,fs}};
            params.descriptor_set_layouts = {wf::vk::pipeline_params_t::texture_descriptor_set_t{}};
            params.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            params.push_constants = {{VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(triangle)}};
            pipeline = std::make_shared<wf::vk::graphics_pipeline_t>(ctx,params);
        }
        auto sampler = state.get_descriptor_pool()->get_descriptor_set(cmd,tex);
        if (!sampler) return false;
        wf::vk::pipeline_specialization_t spec;
        spec.add_specialization_for_texture(tex);
        auto [layout,handle] = cmd.bind_pipeline(pipeline,data.target,spec);
        if (!layout || !handle) return false;
        cmd.set_full_viewport(data.target);
        cmd.bind_texture(tex);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&sampler,0,nullptr);
        wf::vk::texture_sampling_params_t sampling(tex);
        // Wayfire's framebuffer matrix maps logical top-left to buffer top-left
        // (-1,-1) and accounts for rotated outputs and subbuffers. It uses no GL calls.
        auto projection = wf::gles::render_target_orthographic_projection(data.target);
        const auto& v = frame.vertices;
        cmd.for_each_scissor_rect(data.target, data.damage & data.target.geometry, [&] {
            for (std::size_t i=0; i<v.size(); i+=3)
            {
                triangle t{}; t.material.x=frame.paper;
                for (int k=0; k<3; ++k)
                {
                    auto& s = v[i+k];
                    t.p[k] = (projection * glm::vec4(s.xy,0,1)) * s.w;
                    t.attr[k] = glm::vec4(s.uv * sampling.get_uv_scale() +
                        sampling.get_uv_offset(),s.light,float(frame.alpha));
                }
                vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(t),&t);
                vkCmdDraw(cmd,3,1,0,0);
            }
        });
        return true;
    }
};

static bool software(const instruction& data, const mesh& frame, const texture& tex)
{
    auto bounds = wf::geometry_intersection(geometry(frame.bounds),data.target.geometry);
    if (bounds.width <= 0 || bounds.height <= 0) return true;
    int tw = tex->get_width(), th = tex->get_height();
    if (tw <= 0 || th <= 0 || int64_t(tw)*th > 16777216) return false;
    // Keep software-rendered intermediates bounded even on HiDPI outputs.
    double scale = std::min({double(data.target.scale),4096./bounds.width,4096./bounds.height});
    int width = std::max(1,int(std::ceil(bounds.width*scale)));
    int height = std::max(1,int(std::ceil(bounds.height*scale)));
    std::vector<uint32_t> source(tw*th), dest(width*height);
    const wlr_texture_read_pixels_options read{
        .data=source.data(), .format=DRM_FORMAT_ARGB8888, .stride=uint32_t(tw*4),
        .dst_x=0, .dst_y=0, .src_box={0,0,tw,th},
    };
    if (!wlr_texture_read_pixels(tex->get_wlr_texture(),&read)) return false;
    auto src = tex->get_source_box().value_or(wlr_fbox{0,0,double(tw),double(th)});
    raster(frame, {bounds.x,bounds.y,bounds.width,bounds.height},width,height,dest.data(),
        source.data(),tw,th,{src.x,src.y,src.width,src.height});
    auto result = wlr_texture_from_pixels(data.pass->get_wlr_renderer(), DRM_FORMAT_ARGB8888,
        width*4,width,height,dest.data());
    if (!result) return false;
    data.pass->add_texture(wf::texture_t::from_texture(result), data.target,bounds,data.damage);
    return true;
}

class transform final : public wf::scene::transformer_base_node_t
{
    struct instance final : public wf::scene::transformer_render_instance_t<transform>
    {
        using transformer_render_instance_t::transformer_render_instance_t;
        void transform_damage_region(wf::regionf_t& region) override
        {
            region = wf::regionf_t(self->get_bounding_box());
        }
        void render(const instruction& data) override
        {
            if (data.damage.empty()) return;
            auto& frame = self->current();
            if (frame.vertices.empty() || frame.alpha <= 0) return;
            auto bbox = self->get_children_bounding_box();
            if (bbox.width < 1 || bbox.height < 1) return;
            auto tex = get_texture(data.target.scale);
            // Let Wayfire normalize rotated client buffers before folding.
            if (tex && tex->get_transform() != WL_OUTPUT_TRANSFORM_NORMAL)
            {
                self->cached_damage |= bbox;
                tex = self->get_updated_contents(bbox,data.target.scale,children,_shown_on);
            }
            if (!tex) return;
            bool drawn = false;
            if (wf::get_core().is_gles2())
            {
                data.pass->custom_gles_subpass([&] {
                    drawn = self->renderer->gles(data,frame,tex);
                });
            } else if (wf::get_core().is_vulkan())
            {
                data.pass->custom_vulkan_subpass([&](auto& state, auto& cmd) {
                    drawn = self->renderer->vulkan(state,cmd,data,frame,tex);
                });
            } else if (wf::get_core().is_pixman())
                drawn = software(data,frame,tex);
            if (!drawn)
                data.pass->add_texture(tex,data.target,geometry(frame.bounds),data.damage,frame.alpha);
        }
    };
    std::shared_ptr<gpu> renderer;
    std::optional<box> last;
    mesh frame;
    motion state;
    const mesh& current()
    {
        auto bbox = get_children_bounding_box();
        box win{bbox.x,bbox.y,bbox.width,bbox.height};
        if (!last || *last != win)
        {
            last = win;
            frame = state.swan ? swan_mesh(win,state) : build(win,state);
        }
        return frame;
    }
  public:
    explicit transform(std::shared_ptr<gpu> r) : transformer_base_node_t(false),renderer(std::move(r)) {}
    void set(const motion& next)
    {
        state = next;
        last.reset();
    }
    wf::geometry_t get_bounding_box() override { return geometry(current().bounds); }
    std::string stringify() const override { return "airplane3d"; }
    void gen_render_instances(std::vector<wf::scene::render_instance_uptr>& instances,
        wf::scene::damage_callback push, wf::output_t *output) override
    {
        auto r = std::make_unique<instance>(this,push,output);
        if (r->has_instances()) instances.push_back(std::move(r));
    }
    wf::pointf_t to_local(const wf::pointf_t& p) override
    {
        auto uv = map_point(current(),{p.x,p.y},true);
        if (!uv || frame.alpha < .01) return {last->x-1,last->y-1};
        return {last->x + uv->x*last->width, last->y + uv->y*last->height};
    }
    wf::pointf_t to_global(const wf::pointf_t& p) override
    {
        auto& data = current();
        if (data.vertices.empty()) return p;
        auto pt = map_point(data,{(p.x-last->x)/last->width,(p.y-last->y)/last->height},false);
        return pt ? wf::pointf_t{pt->x,pt->y} : p;
    }
};

template<class T> static T option(const std::string& key, T fallback)
{
    auto opt = wf::get_core().config->get_option<T>("airplane3d/" + key);
    return opt ? opt->get_value() : fallback;
}

class animation final : public wf::animate::animation_base_t
{
    wf::animation::duration_t clock;
    std::shared_ptr<transform> node;
    wayfire_view view;
    motion state;
    bool minimize = false, taskbar = false;
    void update_target(bool initial)
    {
        auto output = view->get_output();
        if (!output) return;
        auto geo = output->get_relative_geometry();
        state.output = {geo.width,geo.height};
        if (state.swan) { auto area = output->workarea->get_workarea(); state.bottom = area.y + area.height; return; }
        if (minimize)
        {
            if (taskbar)
                if (auto top = wf::toplevel_cast(view))
                {
                    auto hint = top->get_minimize_hint();
                    if (hint.width > 0 && hint.height > 0)
                        state.target = {hint.x + .5*hint.width, hint.y + .5*hint.height};
                }
        } else if (initial || (!state.incoming && clock.get_direction()))
        {
            auto pos = output->get_cursor_position();
            if (std::isfinite(pos.x) && std::isfinite(pos.y))
                state.target = {std::clamp(pos.x,0.,geo.width),std::clamp(pos.y,0.,geo.height)};
        }
    }
  public:
    explicit animation(std::shared_ptr<gpu> r, bool swan=false) : node(std::make_shared<transform>(std::move(r))) { state.swan = swan; }
    void init(wayfire_view v, wf::animation_description_t dur, wf::animate::animation_type type) override
    {
        view = v;
        minimize = type & WF_ANIMATE_MINIMIZE_STATE_ANIMATION;
        taskbar = option("fly_to_taskbar",true);
        state.path = option("path_length",1.);
        state.incoming = type & WF_ANIMATE_SHOWING_ANIMATION;
        state.opening = state.swan && type == wf::animate::ANIMATION_TYPE_MAP;
        if (state.opening && dur.length_ms > 0)
            dur = option("swan_open_duration",wf::animation_description_t{1800,wf::animation::smoothing::linear,"linear"});
        state.progress = state.incoming ? 1. : 0.;
        clock = wf::animation::duration_t(wf::create_option(dur));
        if (state.incoming) clock.reverse();
        clock.start();
        update_target(true);
        node->set(state);
        view->get_transformed_node()->add_transformer(node,wf::TRANSFORMER_HIGHLEVEL+1,
            state.swan ? (minimize ? "swan3d-minimize" : "swan3d") : (minimize ? "airplane3d-minimize" : "airplane3d"));
        LOGD((state.swan ? "swan3d: " : "airplane3d: "),int(type)," duration ",dur.length_ms,"ms");
    }
    bool step() override
    {
        state.progress = clock.progress();
        update_target(false);
        node->set(state);
        return clock.running();
    }
    void reverse() override { clock.reverse(); }
    ~animation() override
    {
        if (view) view->get_transformed_node()->rem_transformer(node);
    }
};

class plugin final : public wf::plugin_interface_t
{
    wf::shared_data::ref_ptr_t<wf::animate::animate_effects_registry_t> registry;
    bool registered = false, swan_registered = false;
  public:
    void init() override
    {
        if (registry->has_effect("airplane3d")) return;
        registry->register_effect("airplane3d",{
            .generator = [r=std::make_shared<gpu>()] { return std::make_unique<animation>(r); },
            .default_duration = [] {
                return option("duration",wf::animation_description_t{1500,wf::animation::smoothing::linear,"linear"});
            }
        });
        registered = true;
        if (!registry->has_effect("swan3d"))
        {
            registry->register_effect("swan3d",{
                .generator = [r=std::make_shared<gpu>()] { return std::make_unique<animation>(r,true); },
                .default_duration = [] {
                    return option("swan_duration",wf::animation_description_t{6400,wf::animation::smoothing::linear,"linear"});
                }
            });
            swan_registered = true;
        }
        LOGI("airplane3d: registered native Wayfire animation");
    }
    void fini() override
    {
        if (!registered) return;
        // Release animate's view-owned hooks before removing the generator.
        for (auto& view : wf::get_core().get_all_views())
        {
            if (swan_registered)
                for (auto key : {"animation-hook-swan3d","animation-hook-swan3d-minimize"})
                    if (view->has_data(key)) view->erase_data(key);
            for (auto key : {"animation-hook-airplane3d","animation-hook-airplane3d-minimize"})
                if (view->has_data(key)) view->erase_data(key);
        }
        registry->unregister_effect("airplane3d");
        if (swan_registered) registry->unregister_effect("swan3d");
        swan_registered = false;
        registered = false;
    }
};
} // namespace plane
DECLARE_WAYFIRE_PLUGIN(plane::plugin)
