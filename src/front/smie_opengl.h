#ifndef smie_opengl_included
#define smie_opengl_included
//----------------------------------------------------------------------

/*
  asks for opengl 3.2, which the painter in the toolkit needs. include it before the rest of the toolkit.

  the toolkit asks for a context without saying which version. many drivers give the newest one, but those for older
  graphics cards, and older versions of mesa, give 3.0 or 3.1, also when they can do more. then the painter
  can't start, and the window crashes
*/

#include <stdio.h>
#include "sat.h"
#include "gui/x11/sat_glx.h"

//----------------------------------------------------------------------

inline int SMIE_IgnoreXError(Display*, XErrorEvent*) { return 0; }

inline GLXContext SMIE_CreateGlContext(Display* ADisplay, GLXFBConfig AConfig, int AType, GLXContext AShared, Bool ADirect) {
  typedef GLXContext (*Create)(Display*, GLXFBConfig, GLXContext, Bool, const int*);
  Create create = (Create)glXGetProcAddress((const GLubyte*)"glXCreateContextAttribsARB");
  const char* extensions = glXQueryExtensionsString(ADisplay,DefaultScreen(ADisplay));
  GLXContext context = nullptr;
  if (create && extensions && strstr(extensions,"GLX_ARB_create_context_profile")) {
    const int wanted[] = { 0x2091, 3, 0x2092, 2, 0x9126, 1, None };      // major version, minor version, core profile
    XSync(ADisplay,False);
    XErrorHandler handler = XSetErrorHandler(SMIE_IgnoreXError);         // else x11 ends the program if it isn't possible
    context = create(ADisplay,AConfig,AShared,ADirect,wanted);
    XSync(ADisplay,False);
    XSetErrorHandler(handler);
  }
  return context ? context : glXCreateNewContext(ADisplay,AConfig,AType,AShared,ADirect);
}

//----------

// is it possible to open a window at all? if not, the host should be told, instead of crashing.
// AInfo: write what it is, too

inline bool SMIE_TestOpenGl(bool AInfo=false) {
  Display* display = XOpenDisplay(nullptr);
  if (!display) { fprintf(stderr,"can't open a window: there is no x11 display\n"); return false; }
  const int attributes[] = { GLX_X_RENDERABLE, True, GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR, GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT, GLX_RENDER_TYPE, GLX_RGBA_BIT,
    GLX_BUFFER_SIZE, 24, GLX_DOUBLEBUFFER, True, GLX_RED_SIZE, 8, GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, GLX_STENCIL_SIZE, 8, None };     // as in the toolkit
  int count = 0;
  int major = 0, minor = 0;
  GLXFBConfig* configs = glXQueryExtension(display,nullptr,nullptr) ? glXChooseFBConfig(display,DefaultScreen(display),attributes,&count) : nullptr;
  if (configs && (count > 0)) {
    GLXContext context = SMIE_CreateGlContext(display,configs[0],GLX_RGBA_TYPE,nullptr,True);
    XVisualInfo* visual = glXGetVisualFromFBConfig(display,configs[0]);
    if (context && visual) {
      Display* old_display = glXGetCurrentDisplay();
      GLXContext old_context = glXGetCurrentContext();
      GLXDrawable old_draw = glXGetCurrentDrawable();
      GLXDrawable old_read = glXGetCurrentReadDrawable();
      XSetWindowAttributes look = {};
      look.colormap = XCreateColormap(display,DefaultRootWindow(display),visual->visual,AllocNone);
      Window window = XCreateWindow(display,DefaultRootWindow(display),0,0,16,16,0,visual->depth,InputOutput,visual->visual,CWColormap | CWBorderPixel,&look);
      if (glXMakeContextCurrent(display,window,window,context)) {
        typedef const GLubyte* (*GetString)(GLenum);
        GetString get = (GetString)glXGetProcAddress((const GLubyte*)"glGetString");     // the toolkit has one with that name, but not yet
        const char* version = get ? (const char*)get(GL_VERSION) : nullptr;
        if (version) sscanf(version,"%i.%i",&major,&minor);
        const char* renderer = get ? (const char*)get(GL_RENDERER) : nullptr;
        if (AInfo) printf("opengl:   %s, %s%s\n",version ? version : "no version",renderer ? renderer : "no name",glXIsDirect(display,context) ? "" : ", indirect");
        glXMakeContextCurrent(display,None,None,nullptr);
      }
      if (old_context) glXMakeContextCurrent(old_display,old_draw,old_read,old_context);
      XDestroyWindow(display,window);
      XFreeColormap(display,look.colormap);
    }
    if (visual) XFree(visual);
    if (context) glXDestroyContext(display,context);
  }
  if (configs) XFree(configs);
  XCloseDisplay(display);
  if ((major > 3) || ((major == 3) && (minor >= 2))) return true;
  if (major == 0) fprintf(stderr,"can't open a window: opengl doesn't work on this machine\n");
  else fprintf(stderr,"can't open a window: it needs opengl 3.2, and this machine has %i.%i\n",major,minor);
  return false;
}

inline bool SMIE_HasOpenGl() {
  static bool result = SMIE_TestOpenGl();
  return result;
}

//----------

#define glXCreateNewContext SMIE_CreateGlContext      // what the toolkit uses

//----------

// the painter fills shapes with the help of the stencil buffer, and expects it to be empty when a new picture begins. the
// toolkit doesn't empty it. a row at the edge of a shape can be left there, and then it is seen the next time something is
// filled in the same place. after the size of the window has changed, anything can be in it. call this first in every paint

inline void SMIE_ClearStencil() {
  glStencilMask(0xff);
  glClearStencil(0);
  glClear(GL_STENCIL_BUFFER_BIT);
}

//----------------------------------------------------------------------
#endif
