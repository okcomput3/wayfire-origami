// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
#include <wayfire/toplevel-view.hpp>
#include <wayfire/workspace-set.hpp>
#include <drm_fourcc.h>
#include <cairo/cairo.h>

constexpr int W=690,H=440;
constexpr wf::geometry_t B{(1280-W)/2.,(720-H)/2.,W,H};

struct test_state : wf::toplevel_t
{
    test_state() { _current.geometry=B; _current.mapped=true; _pending=_committed=_current; }
    void commit() override { _committed=_pending; wf::txn::emit_object_ready(this); }
    void apply() override { _current=_committed; }
};

struct image_node : wf::scene::floating_inner_node_t
{
    std::shared_ptr<wf::texture_t> texture;
    image_node() : floating_inner_node_t(false)
    {
        auto surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,W,H);
        auto c=cairo_create(surface);
        auto ink=[&](unsigned rgb) { cairo_set_source_rgb(c,((rgb>>16)&255)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.); };
        auto circle=[&](double x,double y,double r,unsigned color) {
            ink(color);cairo_arc(c,x,y,r,0,6.2831853);cairo_fill(c);};
        auto path=[&](unsigned color,std::initializer_list<std::pair<double,double>> xy) {
            ink(color); cairo_new_path(c);for(auto [x,y]:xy) cairo_line_to(c,x,y);cairo_close_path(c); cairo_fill(c); };
        cairo_new_path(c);cairo_arc(c,W-13,13,13,-1.5707963,0);cairo_arc(c,W-13,H-13,13,0,1.5707963);
        cairo_arc(c,13,H-13,13,1.5707963,3.1415926);cairo_arc(c,13,13,13,3.1415926,4.712389);
        cairo_close_path(c);cairo_clip(c);
        ink(0xf9f6ee);cairo_paint(c);
        ink(0x243349);cairo_select_font_face(c,"DejaVu Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(c,15);
        cairo_move_to(c,24,29);cairo_show_text(c,"Mountain light");
        circle(W-84,23,4,0x99a3a9);circle(W-55,23,4,0x99a3a9);circle(W-26,23,10,0xe36a4e);
        ink(0xffffff);cairo_set_line_width(c,1.8);
        cairo_move_to(c,W-29.5,19.5);cairo_line_to(c,W-22.5,26.5);
        cairo_move_to(c,W-22.5,19.5);cairo_line_to(c,W-29.5,26.5);cairo_stroke(c);
        cairo_rectangle(c,0,46,W,H-46);cairo_clip(c);
        auto grad=cairo_pattern_create_linear(0,46,0,300);
        cairo_pattern_add_color_stop_rgb(grad,0,.32,.71,.83);
        cairo_pattern_add_color_stop_rgb(grad,1,1,.87,.65);
        cairo_set_source(c,grad);cairo_paint(c);cairo_pattern_destroy(grad);
        circle(485,164,66,0xffeabc);
        path(0x809da3,{{0,186},{86,218},{134,170},{259,263},{378,228},{474,262},{621,164},{690,216},{690,440},{0,440}});
        path(0x2b6074,{{0,295},{195,169},{226,177},{305,91},{387,185},{405,178},{533,310},{690,274},{690,440},{0,440}});
        path(0xed8063,{{305,91},{298,163},{247,236},{274,228},{229,273},{124,327},{0,334},{0,295},{195,169},{226,177}});
        path(0xfff0cb,{{195,169},{226,177},{305,91},{387,185},{330,154},{312,159},{299,139},{269,180},{275,164},{229,200},{218,190},{168,210}});
        path(0x154256,{{0,269},{107,305},{225,326},{300,320},{486,276},{612,202},{690,169},{690,440},{0,440}});
        path(0x0d293c,{{0,296},{287,362},{467,337},{690,246},{690,440},{0,440}});
        path(0x367d8e,{{0,353},{690,353},{690,440},{0,440}});
        path(0xfdb68c,{{444,353},{539,353},{513,360},{554,366},{478,369},{537,382},{473,386},{517,399},{443,391},{470,378},{420,374},{477,363}});
        for (int x=-10;x<284;x+=12) {
            double y=298+x*.39+9*std::sin(x*.13),h=34+19*std::sin(x*.67);
            path(0x0c2837,{{x-17.,y+h},{double(x),y-h},{x+17.,y+h}});
        }
        path(0x0c2837,{{0,295},{107,340},{240,387},{427,440},{0,440}});
        cairo_destroy(c);cairo_surface_flush(surface);
        auto t=wlr_texture_from_pixels(wf::get_core().renderer,DRM_FORMAT_ARGB8888,
            cairo_image_surface_get_stride(surface),W,H,cairo_image_surface_get_data(surface));
        texture=wf::texture_t::from_texture(t);
        cairo_surface_destroy(surface);
    }
    struct image_instance : wf::scene::simple_render_instance_t<image_node>
    {
        using simple_render_instance_t::simple_render_instance_t;
        void render(const wf::scene::render_instruction_t& data) override
        { data.pass->add_texture(self->texture,data.target,B,data.damage); }
    };
    wf::geometry_t get_bounding_box() override { return B; }
    void gen_render_instances(std::vector<wf::scene::render_instance_uptr>& instances,
        wf::scene::damage_callback cb,wf::output_t *out) override
    { instances.push_back(std::make_unique<image_instance>(this,cb,out)); }
};

struct test_view : wf::toplevel_view_interface_t
{
    bool mapped=false;
    void show(wf::output_t *output)
    {
        set_toplevel(std::make_shared<test_state>());
        set_surface_root_node(std::make_shared<image_node>());
        set_role(wf::VIEW_ROLE_TOPLEVEL);
        set_minimize_hint({620,645,40,40});
        set_output(output);
        wf::scene::readd_front(output->wset()->get_node(),get_root_node());
        mapped=true;
        get_root_node()->set_enabled(true);
        emit_view_map();
        damage();
    }
    void minimize(bool value)
    {
        wf::view_minimize_request_signal ev{this,value};
        get_output()->emit(&ev);
        set_minimized(value);
        damage();
    }
    void close() override
    {
        emit_view_pre_unmap();
        mapped=false;
        emit_view_unmap();
        wf::scene::set_node_enabled(get_root_node(),false);
        damage();
    }
    wlr_surface *get_keyboard_focus_surface() override {return nullptr;}
    bool is_mapped() const override {return mapped;}
    bool is_focusable() const override {return false;}
};
