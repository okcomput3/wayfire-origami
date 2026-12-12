# Swan 3D and Airplane 3D for /way/wayfire

Native Wayfire 0.12 plugin, ABI 20260801, built for x86-64 with the headers and libraries in /way/wayfire and /way/deps. It registers the swan3d and airplane3d effects with the native animate plugin. No Compiz runtime is required.

## Animate dropdowns

After upgrading, reopen Wayfire Config Manager and select Effects → Animate. Open, Close and Minimize each offer Airplane 3D and Swan 3D. The included animate.xml updates the existing Airplane 3D menu overlay. If your settings editor does not already use that overlay, launch it with WAYFIRE_PLUGIN_XML_PATH=/way/wayfire/libexec/airplane3d/metadata /way/wayfire/bin/wcm.

## Try the swan

From the extracted airplane3d directory, run the nested demo with no installation.

    bash wayfire-airplane3d --demo

Alt+F4 closes the terminal. Super+M minimises it. Both fold the window into a swan, settle it above the bottom panel, swim back and forth and leave to the right. Restore reverses the effect. Opening brings a swan in from the left above the panel. It rises and unfolds into the window over 1.8 seconds. Super+Enter opens another terminal. Ctrl+Alt+Backspace exits the nested session.

## Upgrade an existing airplane installation

    bash install.sh --upgrade
    /way/wayfire/bin/wayfire-airplane3d --demo

The installer prints the backup folder under /way/wayfire/libexec, saves the previous plugin files there and checks each replacement. Restart Wayfire to load the new binary. From a login TTY, use the following to start a dedicated profile with Swan 3D for all three actions.

    /way/wayfire/bin/wayfire-airplane3d --swan

This creates ~/.config/wayfire-swan3d.ini on first use. Existing profiles are unchanged. For an existing profile, select Swan 3D under Effects → Animate → Open animation in Wayfire Config Manager. To use the swan in an existing profile, keep animate and airplane3d in the core plugin list and set the following options in the corresponding sections.

    [animate]
    open_animation = swan3d
    close_animation = swan3d
    minimize_animation = swan3d

    [airplane3d]
    swan_open_duration = 1800ms linear
    swan_duration = 6400ms linear

The swan uses the bottom of the reserved work area. With no reserved panel it leaves a small margin. The four corner folds use hinged triangles. The subsequent wing, neck and head folds are stylised and vary the panel dimensions to fit rectangular windows. The mesh turns white as the corners fold in.

## First installation

Run the following from the extracted directory as the user who owns /way/wayfire.

    bash install.sh
    /way/wayfire/bin/wayfire-airplane3d --demo

The demo opens a nested Wayfire session with a terminal. Super+Enter opens another terminal. Alt+F4 closes the active window. Ctrl+Alt+Backspace exits the demo.

To start a regular native session, use /way/wayfire/bin/wayfire-airplane3d from a login TTY. On first use it makes a separate ~/.config/wayfire-airplane3d.ini from wayfire.ini, retains available plugins, removes Compiz bridge entries and selects airplane3d for open, close and minimize. It prioritizes the plugins in /way/wayfire. Existing session launchers and wayfire.ini stay unchanged. To use your previous session, start it as usual.

To run the demo directly from the extracted package without installing, use ./wayfire-airplane3d --demo.

## Airplane settings

Keep animate and add airplane3d to the [core] plugins list. Select the desired actions in [animate]. The effect can be set by name in the Animate dropdowns or by editing the profile. Omit any actions you want to leave unchanged.

    [animate]
    open_animation = airplane3d
    close_animation = airplane3d
    minimize_animation = airplane3d

    [airplane3d]
    duration = 1500ms linear
    path_length = 1.0
    fly_to_taskbar = true

Duration is the total time. Path length ranges from 0.1 to 4.0. Closing tracks the pointer. Minimize and restore use the panel target when provided and otherwise follow the free flight path. The plugin uses its built-in defaults if its XML is absent. The launcher loads the XML from /way/wayfire/libexec/airplane3d/metadata.

## Rebuild and test

    make clean
    make test
    bash tests/headless.sh
    REVERSE=1 bash tests/headless.sh
    EFFECT=swan3d bash tests/headless.sh

The build requires a C++20 compiler, GLM, pkg-config, glslangValidator, Wayfire development headers and their dependencies. Tests additionally need spirv-val, Mesa EGL, Cairo, and a private Wayland runtime directory which the test creates. The headless test uses an in-process test toplevel and the Pixman renderer, and tests the GLES shaders in a separate surfaceless context. Vulkan shaders were compiled and validated, with live hardware rendering untested.

## Remove

After leaving the session, remove only the six installed files below. Keep the separate profile if you made edits.

    /way/wayfire/lib/x86_64-linux-gnu/wayfire/libairplane3d.so
    /way/wayfire/libexec/airplane3d/metadata/airplane3d.xml
    /way/wayfire/libexec/airplane3d/metadata/animate.xml
    /way/wayfire/libexec/airplane3d/profile.py
    /way/wayfire/libexec/airplane3d/demo.ini
    /way/wayfire/bin/wayfire-airplane3d

## Credits

### Swan 3D and the Wayfire conversion

Copyright (C) 2026 Andrew Pliatsikas &lt;futurebytestore@gmail.com&gt;

Andrew Pliatsikas developed Swan 3D and ported the animation to Wayfire. See AUTHORS for the contributor list.

### Original Compiz credits

Ported from [Compiz airplane3d.c](https://gitlab.com/compiz/compiz-plugins-extra/-/raw/master/src/animationaddon/airplane3d.c). Copyright (C) 2006 Erkin Bahceci. Airplane by Carlo Palma, based on original work by Mark J. Kilgard. Compiz animation code based on Wobbly and Minimize by David Reveman. The geometry, fold timings and trajectory are adapted for Wayfire scene nodes and programmable shaders. Narrow-window handling and software rasterization are included. GPL version 2 or later. See COPYING.

### Wayfire development
- Andrew Pliatsikas — Swan 3D concept, design and development
