#ifndef smie_x_clipboard_included
#define smie_x_clipboard_included
//----------------------------------------------------------------------

/*
  shares the clipboard with other programs.

  in x11 there is no place where copied text is stored. the program that copied it has to give it
  to each program that asks. so we have a small invisible window, with a connection of its own because
  the toolkit doesn't know about these messages, and update() has to be called regularly.

  only for the gui thread
*/

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <xcb/xcb.h>
#include "core/smie_clipboard.h"

//----------------------------------------------------------------------

class SMIE_XClipboard
: public SMIE_Clipboard {

private:

  xcb_connection_t* MConnection = nullptr;
  xcb_window_t      MWindow     = 0;
  bool              MIsOwner    = false;
  bool              MHasAnswer  = false;    // to our own question
  xcb_atom_t        MAnswer     = 0;
  bool              MNewData    = false;
  xcb_atom_t        MClipboard  = 0;
  xcb_atom_t        MUtf8       = 0;
  xcb_atom_t        MTextPlain  = 0;
  xcb_atom_t        MTargets    = 0;
  xcb_atom_t        MIncr       = 0;
  xcb_atom_t        MData       = 0;

public:

  SMIE_XClipboard() {
    int number = 0;
    MConnection = xcb_connect(nullptr,&number);
    if (xcb_connection_has_error(MConnection)) return;
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(MConnection));
    for (; (number > 0) && (it.rem > 1); number--) xcb_screen_next(&it);
    uint32_t events = XCB_EVENT_MASK_PROPERTY_CHANGE;
    MWindow = xcb_generate_id(MConnection);
    xcb_create_window(MConnection,XCB_COPY_FROM_PARENT,MWindow,it.data->root,0,0,1,1,0,XCB_WINDOW_CLASS_INPUT_OUTPUT,XCB_COPY_FROM_PARENT,XCB_CW_EVENT_MASK,&events);
    MClipboard  = getAtom("CLIPBOARD");
    MUtf8       = getAtom("UTF8_STRING");
    MTextPlain  = getAtom("text/plain;charset=utf-8");
    MTargets    = getAtom("TARGETS");
    MIncr       = getAtom("INCR");
    MData       = getAtom("SMIE_CLIPBOARD");
  }

  ~SMIE_XClipboard() override {
    xcb_disconnect(MConnection);
  }

  //----------

  void setText(const std::string& AText) override {
    SMIE_Clipboard::setText(AText);
    if (!MData) return;
    xcb_set_selection_owner(MConnection,MWindow,MClipboard,XCB_CURRENT_TIME);
    xcb_flush(MConnection);
    MIsOwner = true;
  }

  //----------

  // waits a little for the other program

  std::string getText() override {
    update();
    if (MIsOwner || !MData) return SMIE_Clipboard::getText();
    xcb_get_selection_owner_reply_t* owner = xcb_get_selection_owner_reply(MConnection,xcb_get_selection_owner(MConnection,MClipboard),nullptr);
    bool nobody = !owner || (owner->owner == XCB_NONE);
    ::free(owner);
    if (nobody) return SMIE_Clipboard::getText();
    MHasAnswer = false;
    MNewData = false;
    xcb_delete_property(MConnection,MWindow,MData);
    xcb_convert_selection(MConnection,MWindow,MClipboard,MUtf8,MData,XCB_CURRENT_TIME);
    std::string text;
    if (!wait(&MHasAnswer) || !MAnswer) return "";
    MNewData = false;
    if (readData(&text) != MIncr) return clean(text);

    // a large text comes in pieces. an empty one is the end

    std::string all;
    while (wait(&MNewData)) {
      MNewData = false;
      std::string part;
      readData(&part);
      if (part.empty()) break;
      all += part;
      if (all.size() > 64 * 1024 * 1024) break;
    }
    return clean(all);
  }

  //----------

  // answers other programs

  void update() {
    if (!MData) return;
    while (xcb_generic_event_t* event = xcb_poll_for_event(MConnection)) {
      switch (event->response_type & 0x7f) {
        case XCB_SELECTION_REQUEST: answer((xcb_selection_request_event_t*)event); break;
        case XCB_SELECTION_CLEAR:   MIsOwner = false; break;
        case XCB_SELECTION_NOTIFY:  MHasAnswer = true; MAnswer = ((xcb_selection_notify_event_t*)event)->property; break;
        case XCB_PROPERTY_NOTIFY: {
          xcb_property_notify_event_t* property = (xcb_property_notify_event_t*)event;
          if ((property->atom == MData) && (property->state == XCB_PROPERTY_NEW_VALUE)) MNewData = true;
          break;
        }
      }
      ::free(event);
    }
  }

//------------------------------
private:
//------------------------------

  xcb_atom_t getAtom(const char* AName) {
    xcb_intern_atom_reply_t* reply = xcb_intern_atom_reply(MConnection,xcb_intern_atom(MConnection,0,strlen(AName),AName),nullptr);
    xcb_atom_t result = reply ? reply->atom : 0;
    ::free(reply);
    return result;
  }

  //----------

  // false if nothing has happened for half a second

  bool wait(const bool* AFlag) {
    std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    xcb_flush(MConnection);
    while (true) {
      update();
      if (*AFlag) return true;
      if (xcb_connection_has_error(MConnection) || (std::chrono::steady_clock::now() > end)) return false;
      pollfd fd = { xcb_get_file_descriptor(MConnection), POLLIN, 0 };
      poll(&fd,1,10);
    }
  }

  //----------

  // reads what the other program wrote, and removes it. returns the type

  xcb_atom_t readData(std::string* AText) {
    xcb_get_property_reply_t* reply = xcb_get_property_reply(MConnection,xcb_get_property(MConnection,1,MWindow,MData,XCB_GET_PROPERTY_TYPE_ANY,0,16 * 1024 * 1024),nullptr);
    if (!reply) return 0;
    xcb_atom_t type = reply->type;
    if (reply->format == 8) AText->assign((const char*)xcb_get_property_value(reply),xcb_get_property_value_length(reply));
    ::free(reply);
    xcb_flush(MConnection);
    return type;
  }

  //----------

  // line breaks from windows, and zeros

  static std::string clean(const std::string& AText) {
    std::string result;
    for (char c : AText) if (c && (c != '\r')) result += c;
    return result;
  }

  //----------

  void answer(const xcb_selection_request_event_t* ARequest) {
    xcb_selection_notify_event_t notify = {};
    notify.response_type = XCB_SELECTION_NOTIFY;
    notify.time      = ARequest->time;
    notify.requestor = ARequest->requestor;
    notify.selection = ARequest->selection;
    notify.target    = ARequest->target;
    xcb_atom_t property = ARequest->property ? ARequest->property : ARequest->target;
    if (ARequest->target == MTargets) {
      xcb_atom_t targets[] = { MTargets, MUtf8, MTextPlain };
      xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,ARequest->requestor,property,XCB_ATOM_ATOM,32,3,targets);
      notify.property = property;
    }
    else if ((ARequest->target == MUtf8) || (ARequest->target == MTextPlain)) {
      std::string text = SMIE_Clipboard::getText();
      if (text.size() < xcb_get_maximum_request_length(MConnection) * 4 - 64) {
        xcb_change_property(MConnection,XCB_PROP_MODE_REPLACE,ARequest->requestor,property,ARequest->target,8,text.size(),text.data());
        notify.property = property;
      }
    }
    char event[32] = {};                      // always 32 bytes are sent
    memcpy(event,&notify,sizeof(notify));
    xcb_send_event(MConnection,0,ARequest->requestor,0,event);
    xcb_flush(MConnection);
  }

};

//----------------------------------------------------------------------
#endif
