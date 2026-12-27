/* OpenGL 3.3 core. Only SDL3 is linked. The window can fall back to the
 * reference CPU renderer. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "video.h"
#include <SDL3/SDL_opengl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GL_CALLS(X) \
    X(void,Viewport,(GLint,GLint,GLsizei,GLsizei)) \
    X(void,Clear,(GLbitfield)) \
    X(void,ClearColor,(GLfloat,GLfloat,GLfloat,GLfloat)) \
    X(void,Enable,(GLenum)) \
    X(void,Disable,(GLenum)) \
    X(void,DepthMask,(GLboolean)) \
    X(void,BlendFunc,(GLenum,GLenum)) \
    X(void,BlendEquation,(GLenum)) \
    X(void,DrawArrays,(GLenum,GLint,GLsizei)) \
    X(GLuint,CreateShader,(GLenum)) \
    X(void,ShaderSource,(GLuint,GLsizei,const GLchar *const *,const GLint *)) \
    X(void,CompileShader,(GLuint)) \
    X(void,GetShaderiv,(GLuint,GLenum,GLint *)) \
    X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) \
    X(void,DeleteShader,(GLuint)) \
    X(GLuint,CreateProgram,(void)) \
    X(void,AttachShader,(GLuint,GLuint)) \
    X(void,LinkProgram,(GLuint)) \
    X(void,GetProgramiv,(GLuint,GLenum,GLint *)) \
    X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) \
    X(void,UseProgram,(GLuint)) \
    X(GLint,GetUniformLocation,(GLuint,const GLchar *)) \
    X(void,Uniform1i,(GLint,GLint)) \
    X(void,Uniform2f,(GLint,GLfloat,GLfloat)) \
    X(void,GenVertexArrays,(GLsizei,GLuint *)) \
    X(void,BindVertexArray,(GLuint)) \
    X(void,GenBuffers,(GLsizei,GLuint *)) \
    X(void,BindBuffer,(GLenum,GLuint)) \
    X(void,BufferData,(GLenum,GLsizeiptr,const void *,GLenum)) \
    X(void,EnableVertexAttribArray,(GLuint)) \
    X(void,VertexAttribPointer,(GLuint,GLint,GLenum,GLboolean,GLsizei,const void *)) \
    X(void,GenTextures,(GLsizei,GLuint *)) \
    X(void,BindTexture,(GLenum,GLuint)) \
    X(void,TexParameteri,(GLenum,GLenum,GLint)) \
    X(void,TexImage2D,(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void *)) \
    X(void,TexSubImage2D,(GLenum,GLint,GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,const void *)) \
    X(void,ReadPixels,(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void *)) \
    X(GLenum,GetError,(void))

enum { SKIN, SOLID, SHADOW, UI, RAIL, OVERLAY = MAT_TOTAL };
struct graphics {
    SDL_GLContext context;
#define SLOT(result,name,parameters) result (APIENTRY *name) parameters;
    GL_CALLS(SLOT)
#undef SLOT
    GLuint program, vao, vbo, texture[MAT_TOTAL+1];
    GLint scene, material, uv;
    const match_sheet *last[MAT_TOTAL];
    unsigned revision;
    int filtering;
};

/* Reintroduce homogeneous W after clipping. Keeping this value also
 * gives perspective-correct UVs and lighting with the regular interpolator. */
static const char vertex_shader[] =
    "#version 330 core\n"
    "layout(location=0) in vec3 point;\n"
    "layout(location=1) in vec2 texel;\n"
    "layout(location=2) in vec3 shade;\n"
    "uniform vec2 scene;\n"
    "uniform vec2 uv;\n"
    "out vec2 st;\n"
    /* Use the vertex marker, before rasterization can round a zero
     * UV slightly below zero at the seam between audience tiles. */
    "flat out int solid;\n"
    "out vec3 tint;\n"
    "void main(){\n"
    "  vec2 p = point.xy * vec2(2.,-2.) / scene + vec2(-1.,1.);\n"
    "  gl_Position = vec4(p * point.z, point.z - 256., point.z);\n"
    "  st = texel * uv;\n"
    "  solid = texel.x<0. ? 1 : 0;\n"
    "  tint = shade;\n"
    "}\n";

static const char pixel_shader[] =
    "#version 330 core\n"
    "uniform sampler2D sheet;\n"
    "uniform int material;\n"
    "in vec2 st;\n"
    "flat in int solid;\n"
    "in vec3 tint;\n"
    "out vec4 color;\n"
    "void main(){\n"
    "  if(material==3) color=texture(sheet,st);\n"
    "  else if(material==2){\n"
    "    float a=max(0.,1.-dot(st,st));\n"
    "    color=vec4(vec3(12.,9.,30.)/255.,a*a*tint.x);\n"
    "  } else if(material==1 || solid!=0) color=vec4(tint,1.);\n"
    "  else {\n"
    "    vec4 tex=texture(sheet,st);\n"
    "    if(tex.a<0.5) discard;\n"
    "    float a=material==4 ? .48*clamp((1./gl_FragCoord.w-1100.)/2400.,0.,1.) : 1.;\n"
    "    color=vec4(tex.rgb*tint,a);\n"
    "  }\n"
    "}\n";

static GLuint compile(graphics *gl, GLenum kind, const char *source) {
    GLuint shader=gl->CreateShader(kind);
    if (!shader) return 0;
    gl->ShaderSource(shader,1,&source,NULL);
    gl->CompileShader(shader);
    GLint ok=0;
    gl->GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (!ok) {
        char info[1024]={0};
        gl->GetShaderInfoLog(shader,sizeof info,NULL,info);
        fprintf(stderr,"Shader error. %s\n",info);
        gl->DeleteShader(shader);
        return 0;
    }
    return shader;
}

static int pipeline(graphics *gl) {
#define LOAD(result,name,args) \
    gl->name=(result (APIENTRY *) args)SDL_GL_GetProcAddress("gl" #name); \
    if (!gl->name) return 0;
    GL_CALLS(LOAD)
#undef LOAD
    GLuint vs=compile(gl,GL_VERTEX_SHADER,vertex_shader);
    GLuint fs=compile(gl,GL_FRAGMENT_SHADER,pixel_shader);
    gl->program=gl->CreateProgram();
    if (!vs || !fs || !gl->program) return 0;
    gl->AttachShader(gl->program,vs);
    gl->AttachShader(gl->program,fs);
    gl->LinkProgram(gl->program);
    gl->DeleteShader(vs);
    gl->DeleteShader(fs);
    GLint ok=0;
    gl->GetProgramiv(gl->program,GL_LINK_STATUS,&ok);
    if (!ok) {
        char info[1024]={0};
        gl->GetProgramInfoLog(gl->program,sizeof info,NULL,info);
        fprintf(stderr,"GL program error. %s\n",info);
        return 0;
    }
    gl->UseProgram(gl->program);
    gl->scene=gl->GetUniformLocation(gl->program,"scene");
    gl->material=gl->GetUniformLocation(gl->program,"material");
    gl->uv=gl->GetUniformLocation(gl->program,"uv");
    gl->GenVertexArrays(1,&gl->vao);
    gl->BindVertexArray(gl->vao);
    gl->GenBuffers(1,&gl->vbo);
    gl->BindBuffer(GL_ARRAY_BUFFER,gl->vbo);
    for (unsigned i=0; i<3; ++i) gl->EnableVertexAttribArray(i);
    gl->VertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(match_vertex),NULL);
    gl->VertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(match_vertex),(void *)offsetof(match_vertex,u));
    gl->VertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(match_vertex),(void *)offsetof(match_vertex,color));
    gl->GenTextures(MAT_TOTAL+1,gl->texture);
    gl->filtering=-1;
    for (int i=0; i<=MAT_TOTAL; ++i) {
        gl->BindTexture(GL_TEXTURE_2D,gl->texture[i]);
        gl->TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        gl->TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        gl->TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        gl->TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    }
    gl->TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,UI_WIDTH,UI_HEIGHT,0,GL_BGRA,GL_UNSIGNED_BYTE,NULL);
    return gl->GetError()==GL_NO_ERROR;
}

void graphics_end(video *v) {
    /* Each window owns a single unshared context and all of its objects. */
    if (!v->gl) return;
    if (v->gl->context) SDL_GL_DestroyContext(v->gl->context);
    free(v->gl);
    v->gl=NULL;
    if (v->window) SDL_DestroyWindow(v->window);
    v->window=NULL;
    SDL_GL_ResetAttributes();
}

int graphics_init(video *v, const match_options *op, SDL_WindowFlags flags, int samples) {
    graphics *gl=v->gl=calloc(1,sizeof *gl);
    if (!gl) return 0;
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    if (samples) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,1);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,samples);
    }
    v->window=SDL_CreateWindow("OpenEhrgeiz  /  Native Versus",(int)op->width,(int)op->width*9/16,
                               flags|SDL_WINDOW_OPENGL);
    if (!v->window || !(gl->context=SDL_GL_CreateContext(v->window)) || !pipeline(gl)) {
        graphics_end(v);
        return 0;
    }
    v->synced=SDL_GL_SetSwapInterval(op->frames ? 0 : 1);
    return 1;
}

static int grab(graphics *gl, const match *g, const char *path, int x, int y, int w, int h) {
    if (w<=0 || h<=0 || w>8192 || h>8192) return 0;
    uint32_t *pixels=malloc((size_t)w*h*sizeof *pixels);
    if (!pixels) return 0;
    gl->ReadPixels(x,y,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels);
    for (int j=0; j<h/2; ++j) {
        uint32_t *top=pixels+w*j, *bottom=pixels+w*(h-1-j);
        for (int k=0; k<w; ++k) {
            uint32_t tmp=top[k];
            top[k]=bottom[k];
            bottom[k]=tmp;
        }
    }
    int ok=gl->GetError()==GL_NO_ERROR && match_snapshot(g,path,pixels,w,h);
    free(pixels);
    return ok;
}

static void overlay(graphics *gl, const uint32_t *ui) {
    const match_vertex quad[]={
        {0,0,512,0,0,{0,0,0}}, {UI_WIDTH,0,512,1,0,{0,0,0}},
        {0,UI_HEIGHT,512,0,1,{0,0,0}}, {UI_WIDTH,UI_HEIGHT,512,1,1,{0,0,0}}
    };
    gl->Disable(GL_DEPTH_TEST);
    gl->Enable(GL_BLEND);
    gl->BlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    gl->BindTexture(GL_TEXTURE_2D,gl->texture[OVERLAY]);
    gl->TexSubImage2D(GL_TEXTURE_2D,0,0,0,UI_WIDTH,UI_HEIGHT,GL_BGRA,GL_UNSIGNED_BYTE,ui);
    gl->BufferData(GL_ARRAY_BUFFER,sizeof quad,quad,GL_STREAM_DRAW);
    gl->Uniform2f(gl->scene,UI_WIDTH,UI_HEIGHT);
    gl->Uniform2f(gl->uv,1,1);
    gl->Uniform1i(gl->material,UI);
    gl->DrawArrays(GL_TRIANGLE_STRIP,0,4);
}

static void map(graphics *gl, const match_frame *f, unsigned layer) {
    const match_sheet *s=f->surface[layer];
    gl->Uniform1i(gl->material,layer==MAT_RAIL ? RAIL : s ? SKIN : layer==MAT_SHADOW ? SHADOW : SOLID);
    if (s) {
        gl->BindTexture(GL_TEXTURE_2D,gl->texture[layer]);
        if (gl->last[layer]!=s) {
            gl->TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,(int)s->width,(int)s->height,
                           0,GL_BGRA,GL_UNSIGNED_BYTE,s->pixels);
        }
        if (gl->filtering!=f->filter || gl->last[layer]!=s) {
            int filter=f->filter ? GL_LINEAR : GL_NEAREST;
            gl->TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
            gl->TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
        }
        gl->last[layer]=s;
        gl->Uniform2f(gl->uv,(float)s->scale/s->width,(float)s->scale/s->height);
    } else gl->Uniform2f(gl->uv,1,1);
}

int graphics_present(video *v, match *g, const char *shot) {
    graphics *gl=v->gl;
    match_frame *f=&g->frame;
    int ww,wh,w,h;
    if (!SDL_GetWindowSizeInPixels(v->window,&ww,&wh)) return 0;
    video_area(ww,wh,&w,&h);
    if (!w || !h) return !shot;
    if (!match_prepare(g,UI_WIDTH,UI_HEIGHT)) return 0;
    gl->Viewport((ww-w)/2,(wh-h)/2,w,h);
    gl->ClearColor(.025f,.023f,.043f,1);
    gl->DepthMask(GL_TRUE);
    gl->Enable(GL_DEPTH_TEST);
    gl->Clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    gl->BufferData(GL_ARRAY_BUFFER,f->count*sizeof *f->point,f->point,GL_STREAM_DRAW);
    gl->Uniform2f(gl->scene,(float)f->width,(float)f->height);
    if (gl->revision!=g->revision) {
        /* The sheets retain their addresses across a stage switch. */
        for (unsigned i=0; i<MAT_TOTAL; ++i) gl->last[i]=NULL;
        gl->revision=g->revision;
    }
    for (unsigned i=0; i<MAT_TOTAL; ++i) {
        if (i==MAT_SHADOW && f->preview) {
            gl->DepthMask(GL_TRUE);
            gl->Clear(GL_DEPTH_BUFFER_BIT);
        }
        if (i==MAT_LIGHT || i==MAT_DIM || i==MAT_SHADOW || i==MAT_RAIL || i==MAT_SPARK) {
            gl->DepthMask(GL_FALSE);
            gl->Enable(GL_BLEND);
            gl->BlendEquation(i==MAT_DIM ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD);
            if (i!=MAT_SHADOW && i!=MAT_RAIL) gl->BlendFunc(GL_ONE,GL_ONE);
            else gl->BlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        } else {
            gl->DepthMask(GL_TRUE);
            gl->Disable(GL_BLEND);
        }
        map(gl,f,i);
        gl->DrawArrays(GL_TRIANGLES,(int)f->start[i],(int)(f->start[i+1]-f->start[i]));
    }
    gl->filtering=f->filter;
    overlay(gl,v->ui);
    if (shot && !grab(gl,g,shot,(ww-w)/2,(wh-h)/2,w,h)) return 0;
    return gl->GetError()==GL_NO_ERROR && SDL_GL_SwapWindow(v->window);
}
