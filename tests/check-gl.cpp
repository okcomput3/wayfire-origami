// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
#include <wayfire/plugin.hpp>
#include <wayfire/opengl.hpp>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <cassert>
#include <cstdio>
#include "gles.hpp"
#include "fold.hpp"
#include "swan.hpp"
class gl_check : public wf::plugin_interface_t
{
 public:
    void init() override {
        auto display = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,EGL_DEFAULT_DISPLAY,nullptr);
        assert(eglInitialize(display,nullptr,nullptr));
        assert(eglBindAPI(EGL_OPENGL_ES_API));
        const EGLint configargs[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
        EGLConfig config;
        EGLint n;
        assert(eglChooseConfig(display,configargs,&config,1,&n) && n>0);
        const EGLint ctxargs[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
        auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,ctxargs);
        EGLint args[]={EGL_WIDTH,256,EGL_HEIGHT,192,EGL_NONE};
        auto surf=eglCreatePbufferSurface(display,config,args);
        assert(eglMakeCurrent(display,surf,surf,ctx));
        fprintf(stderr,"TESTGL renderer %s\n",glGetString(GL_RENDERER));
        OpenGL::program_t prog;
        prog.compile(plane::gl_vertex,plane::gl_fragment);
        for(auto ty : {wf::TEXTURE_TYPE_RGBA,wf::TEXTURE_TYPE_RGBX,wf::TEXTURE_TYPE_EXTERNAL})
            assert(prog.get_program_id(ty) > 0);
        GLuint tex;
        glGenTextures(1,&tex);
        glBindTexture(GL_TEXTURE_2D,tex);
        unsigned char pixels[]={255,0,0,255,0,255,0,255,0,0,255,255,255,255,255,255};
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,2,2,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glViewport(0,0,256,192);
        wf::gles_texture_t src(tex);
        src.invert_y=true;
        for (bool swan : {false,true})
        for(float p : {0.f,.16f,.38f,.57f,.61f,.68f,.85f,1.f}) {
            using plane::vertex;
            plane::motion state; state.progress=p; state.output={256,192}; state.target=glm::dvec2(170,100);
            auto frame=(swan ? plane::swan_mesh : plane::build)({0,0,256,192},state);
            auto& v=frame.vertices;
            glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
            prog.use(src.type);
            prog.set_active_texture(src);
            prog.uniformMatrix4f("projection", glm::ortho(0.f,256.f,0.f,192.f));
            prog.uniform1f("opacity",frame.alpha);
            prog.uniform1f("paper",frame.paper);
            prog.attrib_pointer("position",3,sizeof(vertex), &v[0].xy);
            prog.attrib_pointer("coord",2,sizeof(vertex), &v[0].uv);
            prog.attrib_pointer("light",1,sizeof(vertex), &v[0].light);
            glDrawArrays(GL_TRIANGLES,0,v.size());
            prog.deactivate();
            std::vector<uint32_t> capture(256*192);
            glReadPixels(0,0,256,192,GL_RGBA,GL_UNSIGNED_BYTE,capture.data());
            assert(glGetError()==GL_NO_ERROR);
            size_t used=0;
            for(auto pixel : capture) if (pixel >> 24) ++used;
            fprintf(stderr,"TESTGL %.2f: %zu pixels\n",p,used);
            if(p==0) {
                assert(used==256*192);
                assert(capture.front()==0xff0000ffu && capture.back()==0xffffffffu);
                assert(capture[255]==0xff00ff00u && capture[191*256]==0xffff0000u);
            }
            assert(p<1 ? used>0 : used==0);
        }
        prog.free_resources();
        glDeleteTextures(1,&tex);
        eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        eglDestroySurface(display,surf);
        eglDestroyContext(display,ctx);
        eglTerminate(display);
        fprintf(stderr,"TESTGL OK\n");
    }
};
DECLARE_WAYFIRE_PLUGIN(gl_check)
