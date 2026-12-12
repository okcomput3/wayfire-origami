// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
#include <wayfire/plugin.hpp>
#include <wayfire/core.hpp>
#include <wayfire/compositor-view.hpp>
#include <wayfire/output.hpp>
#include <wayfire/output-layout.hpp>
#include <wayfire/render-manager.hpp>
#include <wayfire/scene-operations.hpp>
#include <wayfire/signal-definitions.hpp>
#include <wayfire/view-transform.hpp>
#include <wayfire/nonstd/wlroots-full.hpp>
#include <wayfire/util.hpp>
#include <cstdio>
#include "view.hpp"
class probe : public wf::plugin_interface_t
{
    std::shared_ptr<test_view> rect;
    wf::wl_timer<false> begin, min_timer, restore_timer, close_timer, end;
    long long t0 = 0;
    int count = 0;
    wf::signal::connection_t<wf::render_pass_end_signal> snap = [this](auto ev) {
        if (!rect) return;
        auto target = ev->pass.get_target();
        auto size = target.get_size();
        auto pix = wlr_pixman_renderer_get_buffer_image(ev->pass.get_wlr_renderer(), target.get_buffer());
        if (!pix || size.width!=1280 || size.height!=720) return;
        auto src = pixman_image_get_data(pix);
        auto stride = pixman_image_get_stride(pix)/4;
        int fg=0;
        for(int y=0;y<720;y+=3) for(int x=0;x<1280;x+=3)
            if((src[stride*y+x] & 0xffffff) != (src[0]&0xffffff)) fg++;
        auto bbox=rect->get_transformed_node()->get_bounding_box();
        auto time=wf::get_current_time()-t0;
        fprintf(stderr, "TEST %lld %d %.0f %.0f %.0f %.0f\n", time,fg,bbox.x,bbox.y,bbox.width,bbox.height);
        ++count;
    };
  public:
    void init() override {
        wf::get_core().connect(&snap);
        begin.set_timeout(160, [this] {
            auto out = wf::get_core().output_layout->get_outputs().at(0);
            t0 = wf::get_current_time();
            rect = wf::view_interface_t::create<test_view>();
            rect->show(out);
            fprintf(stderr,"PROBE: view created\n");
        });
        min_timer.set_timeout(2240,[this] { fprintf(stderr,"PROBE: minimize\n");rect->minimize(true); });
        restore_timer.set_timeout(getenv("REVERSE") ? 3300 : 3980,[this] { fprintf(stderr,"PROBE: restore\n");rect->minimize(false); });
        close_timer.set_timeout(5980, [this] {
            rect->close();
            fprintf(stderr,"PROBE: closing\n");
        });
        end.set_timeout(7890,[this]{
            if (!rect->has_transformer() && !rect->get_root_node()->is_enabled()) fprintf(stderr,"Cleanup OK\n");
            fprintf(stderr,"PROBE: captured %d frames\n",count);
            wf::get_core().shutdown();
        });
    }
    void fini() override {
        snap.disconnect();
        if(rect) { wf::scene::remove_child(rect->get_root_node()); rect.reset(); }
    }
};
DECLARE_WAYFIRE_PLUGIN(probe)
