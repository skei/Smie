#ifndef smie_frame_included
#define smie_frame_included
//----------------------------------------------------------------------

/*
  an empty window with a title bar, for panels that are taken out of the main window. a SAT_Window is put
  inside it, the same way as in a host, because the toolkit doesn't tell when a window of its own is closed.

  it has its own connection to the x server. call update() regularly
*/

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <xcb/xcb.h>

//----------------------------------------------------------------------

class SMIE_Frame {

private:

  xcb_connection_t* MConnection = nullptr;
  xcb_screen_t*     MScreen     = nullptr;
  xcb_window_t      MWindow     = 0;
  xcb_atom_t        MProtocols  = 0;
  xcb_atom_t        MDelete     = 0;
  std::string       MTitle      = "";

public:

  bool    is_closed = false;      // the user wants to close it
  double  x = 0.0;                // on the screen, without the title bar
  double  y = 0.0;
  double  w = 0.0;
  double  h = 0.0;

public:

  // AXpos can be NAN, then the window manager finds a place. AMain: it stays above the window this one is in

  SMIE_Frame(double AXpos, double AYpos, double AWidth, double AHeight, xcb_window_t AMain) {
    int number = 0;
    MConnection = xcb_connect(nullptr,&number);
    if (xcb_connection_has_error(MConnection)) return;
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(MConnection));
    for (; (number > 0) && (it.rem > 1); number--) xcb_screen_next(&it);
    MScreen = it.data;
    w = fmin(fmax(AWidth,100.0),MScreen->width_in_pixels);
    h = fmin(fmax(AHeight,60.0),MScreen->height_in_pixels);
    bool has_place = !std::isnan(AXpos);
    if (has_place) {                                            // some of it must be on the screen, there may be fewer screens now
      x = fmax(fmin(AXpos,MScreen->width_in_pixels - 60.0),60.0 - w);
      y = fmax(fmin(AYpos,MScreen->height_in_pixels - 60.0),0.0);
    }
    uint32_t values[] = { MScreen->black_pixel, XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_FOCUS_CHANGE };
    MWindow = xcb_generate_id(MConnection);
    xcb_create_window(MConnection,XCB_COPY_FROM_PARENT,MWindow,MScreen->root,(int16_t)x,(int16_t)y,(uint16_t)w,(uint16_t)h,0,
      XCB_WINDOW_CLASS_INPUT_OUTPUT,XCB_COPY_FROM_PARENT,XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK,values);
    MProtocols = getAtom("WM_PROTOCOLS");
    MDelete = getAtom("WM_DELETE_WINDOW");
    xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,MWindow,MProtocols,XCB_ATOM_ATOM,32,1,&MDelete);
    static const char name[] = "smie\0Smie";
    xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,MWindow,XCB_ATOM_WM_CLASS,XCB_ATOM_STRING,8,sizeof(name),name);
    if (has_place) {
      uint32_t hints[18] = {0};
      hints[0] = 1 | 512;                                       // the user chose it, and it is where the inside begins
      hints[1] = (uint32_t)(int32_t)x;
      hints[2] = (uint32_t)(int32_t)y;
      hints[17] = XCB_GRAVITY_STATIC;
      xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,MWindow,XCB_ATOM_WM_NORMAL_HINTS,XCB_ATOM_WM_SIZE_HINTS,32,18,hints);
    }
    xcb_window_t top = findTop(AMain);
    if (top) xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,MWindow,XCB_ATOM_WM_TRANSIENT_FOR,XCB_ATOM_WINDOW,32,1,&top);
    sync();
  }

  ~SMIE_Frame() {
    xcb_disconnect(MConnection);        // the window goes with it
  }

  SMIE_Frame(const SMIE_Frame&) = delete;
  SMIE_Frame& operator = (const SMIE_Frame&) = delete;

  //----------

  xcb_window_t getWindow() const { return MWindow; }      // 0 if it didn't work

  void show() {
    xcb_map_window(MConnection,MWindow);
    sync();
  }

  //----------

  void setTitle(const std::string& ATitle) {
    if (!MWindow || (ATitle == MTitle)) return;
    MTitle = ATitle;
    xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,MWindow,XCB_ATOM_WM_NAME,XCB_ATOM_STRING,8,ATitle.size(),ATitle.data());
    xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,MWindow,getAtom("_NET_WM_NAME"),getAtom("UTF8_STRING"),8,ATitle.size(),ATitle.data());
    xcb_flush(MConnection);
  }

  //----------

  // to the front, with the keyboard

  void raise() {
    if (!MWindow) return;
    uint32_t above = XCB_STACK_MODE_ABOVE;
    xcb_configure_window(MConnection,MWindow,XCB_CONFIG_WINDOW_STACK_MODE,&above);
    xcb_client_message_event_t message = {};
    message.response_type = XCB_CLIENT_MESSAGE;
    message.format = 32;
    message.window = MWindow;
    message.type = getAtom("_NET_ACTIVE_WINDOW");
    message.data.data32[0] = 1;
    xcb_send_event(MConnection,0,MScreen->root,XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY | XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT,(const char*)&message);
    xcb_flush(MConnection);
  }

  void move(double AXpos, double AYpos) {
    if (!MWindow) return;
    uint32_t values[] = { (uint32_t)(int32_t)AXpos, (uint32_t)(int32_t)AYpos };
    xcb_configure_window(MConnection,MWindow,XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y,values);
    xcb_flush(MConnection);
  }

  //----------

  // returns true if it has been moved, or got another size. AInside: gets the keyboard when the frame does

  bool update(xcb_window_t AInside) {
    if (!MWindow) return false;
    if (xcb_connection_has_error(MConnection)) { is_closed = true; return false; }
    bool changed = false;
    while (xcb_generic_event_t* event = xcb_poll_for_event(MConnection)) {
      switch (event->response_type & 0x7f) {
        case XCB_CONFIGURE_NOTIFY: changed = true; break;
        case XCB_CLIENT_MESSAGE: {
          xcb_client_message_event_t* message = (xcb_client_message_event_t*)event;
          if ((message->type == MProtocols) && (message->data.data32[0] == MDelete)) is_closed = true;
          break;
        }
        case XCB_FOCUS_IN: {
          if (((xcb_focus_in_event_t*)event)->detail == XCB_NOTIFY_DETAIL_INFERIOR) break;
          xcb_set_input_focus(MConnection,XCB_INPUT_FOCUS_PARENT,AInside,XCB_CURRENT_TIME);
          xcb_flush(MConnection);
          break;
        }
      }
      ::free(event);
    }
    return changed && readPlace();
  }

//------------------------------
public: // for all windows
//------------------------------

  // the first of AWindows that is under the mouse, and can be seen there. returns its number, or -1.
  // APoint: where in that window. AScreen: where on the screen

  static int findUnderMouse(xcb_connection_t* AConnection, xcb_window_t AInside, const xcb_window_t* AWindows, int ACount, double* APoint, double* AScreen) {
    xcb_query_tree_reply_t* tree = xcb_query_tree_reply(AConnection,xcb_query_tree(AConnection,AInside),nullptr);
    xcb_window_t window = tree ? tree->root : 0;
    ::free(tree);
    bool is_first = true;
    while (window) {
      xcb_query_pointer_reply_t* reply = xcb_query_pointer_reply(AConnection,xcb_query_pointer(AConnection,window),nullptr);
      if (!reply) return -1;
      double x = reply->win_x, y = reply->win_y;
      if (is_first) { AScreen[0] = reply->root_x; AScreen[1] = reply->root_y; }
      is_first = false;
      xcb_window_t child = reply->child;
      ::free(reply);
      for (int i=0; i<ACount; i++) if (AWindows[i] == window) { APoint[0] = x; APoint[1] = y; return i; }
      window = child;
    }
    return -1;
  }

//------------------------------
private:
//------------------------------

  void sync() {
    ::free(xcb_get_input_focus_reply(MConnection,xcb_get_input_focus(MConnection),nullptr));
  }

  xcb_atom_t getAtom(const char* AName) {
    xcb_intern_atom_reply_t* reply = xcb_intern_atom_reply(MConnection,xcb_intern_atom(MConnection,0,strlen(AName),AName),nullptr);
    xcb_atom_t result = reply ? reply->atom : 0;
    ::free(reply);
    return result;
  }

  //----------

  bool readPlace() {
    xcb_get_geometry_reply_t* size = xcb_get_geometry_reply(MConnection,xcb_get_geometry(MConnection,MWindow),nullptr);
    xcb_translate_coordinates_reply_t* place = xcb_translate_coordinates_reply(MConnection,xcb_translate_coordinates(MConnection,MWindow,MScreen->root,0,0),nullptr);
    double old[] = { x, y, w, h };
    if (size) { w = size->width; h = size->height; }
    if (place) { x = place->dst_x; y = place->dst_y; }
    ::free(size);
    ::free(place);
    return (old[0] != x) || (old[1] != y) || (old[2] != w) || (old[3] != h);
  }

  //----------

  // the window that belongs to the program (or the host) that AWindow is in. the window manager
  // has marked it. there may be more windows outside of it, with the title bar

  xcb_window_t findTop(xcb_window_t AWindow) {
    xcb_atom_t mark = getAtom("WM_STATE");
    xcb_window_t last = 0;
    for (xcb_window_t window = AWindow; window && (window != MScreen->root); ) {
      last = window;
      xcb_get_property_reply_t* property = xcb_get_property_reply(MConnection,xcb_get_property(MConnection,0,window,mark,XCB_GET_PROPERTY_TYPE_ANY,0,1),nullptr);
      bool found = property && (property->type != XCB_NONE);
      ::free(property);
      if (found) return window;
      xcb_query_tree_reply_t* tree = xcb_query_tree_reply(MConnection,xcb_query_tree(MConnection,window),nullptr);
      window = tree ? tree->parent : 0;
      ::free(tree);
    }
    return last;
  }

};

//----------------------------------------------------------------------

/*
  four thin windows, that show where a new window will be while its tab is dragged. nothing in smie can be
  drawn outside of its own windows, and a window that is empty in the middle needs more libraries
*/

class SMIE_Outline {

private:

  xcb_connection_t* MConnection = nullptr;
  xcb_window_t      MWindows[4] = {0};
  bool              MIsShown    = false;

public:

  ~SMIE_Outline() {
    if (!MWindows[0]) return;
    for (xcb_window_t window : MWindows) xcb_destroy_window(MConnection,window);
    xcb_flush(MConnection);
  }

  // AInside: any window on the same screen. AColor: 0xrrggbb. the mouse must not be on the lines, see SMIE_Frame::findUnderMouse

  void show(xcb_connection_t* AConnection, xcb_window_t AInside, double AXpos, double AYpos, double AWidth, double AHeight, uint32_t AColor) {
    if (!MWindows[0] && !create(AConnection,AInside,AColor)) return;
    int32_t x = (int32_t)AXpos, y = (int32_t)AYpos, w = (int32_t)AWidth, h = (int32_t)AHeight, line = 3;
    int32_t rects[4][4] = {{ x, y, w, line }, { x, y + h - line, w, line }, { x, y, line, h }, { x + w - line, y, line, h }};
    for (int i=0; i<4; i++) {
      uint32_t values[] = { (uint32_t)rects[i][0], (uint32_t)rects[i][1], (uint32_t)rects[i][2], (uint32_t)rects[i][3], XCB_STACK_MODE_ABOVE };
      xcb_configure_window(MConnection,MWindows[i],XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y | XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT | XCB_CONFIG_WINDOW_STACK_MODE,values);
      if (!MIsShown) xcb_map_window(MConnection,MWindows[i]);
    }
    MIsShown = true;
    xcb_flush(MConnection);
  }

  void hide() {
    if (!MIsShown) return;
    for (xcb_window_t window : MWindows) xcb_unmap_window(MConnection,window);
    MIsShown = false;
    xcb_flush(MConnection);
  }

private:

  bool create(xcb_connection_t* AConnection, xcb_window_t AInside, uint32_t AColor) {
    xcb_query_tree_reply_t* tree = xcb_query_tree_reply(AConnection,xcb_query_tree(AConnection,AInside),nullptr);
    if (!tree) return false;
    MConnection = AConnection;
    uint32_t values[] = { AColor, 1 };                          // 1: the window manager leaves it alone
    for (xcb_window_t& window : MWindows) {
      window = xcb_generate_id(MConnection);
      xcb_create_window(MConnection,XCB_COPY_FROM_PARENT,window,tree->root,0,0,1,1,0,
        XCB_WINDOW_CLASS_INPUT_OUTPUT,XCB_COPY_FROM_PARENT,XCB_CW_BACK_PIXEL | XCB_CW_OVERRIDE_REDIRECT,values);
    }
    ::free(tree);
    return true;
  }

};

//----------------------------------------------------------------------
#endif
