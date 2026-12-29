#ifndef smie_keyboard_included
#define smie_keyboard_included
//----------------------------------------------------------------------

/*
  the toolkit only tells which key was pressed, without shift and alt gr. and some keys have
  the same number as a letter: Delete and '.', Right and '\'', and so on.
  here we ask the x server for the rest.

  only for the gui thread
*/

#include <string>
#include "sat.h"
#include "gui/sat_window.h"
#include <xcb/xcb_keysyms.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>

//----------------------------------------------------------------------

struct SMIE_Key {
  std::string name;               // "A", "F5", "Left", or empty
  std::string text;               // what it writes, or empty
  bool        ctrl  = false;
  bool        shift = false;
  bool        alt   = false;
  uint32_t    code  = 0;          // the number from the toolkit

  std::string getShortcut() const {
    return name.empty() ? "" : std::string(ctrl ? "Ctrl+" : "") + (shift ? "Shift+" : "") + (alt ? "Alt+" : "") + name;
  }

};

//----------------------------------------------------------------------

class SMIE_Keyboard {

private:

  xcb_connection_t*   MConnection = nullptr;
  xcb_window_t        MWindow     = 0;
  xcb_key_symbols_t*  MSymbols    = nullptr;
  xkb_context*        MContext    = nullptr;
  xkb_compose_table*  MTable      = nullptr;    // for ^ and ~ and such, which wait for the next key
  xkb_compose_state*  MCompose    = nullptr;
  bool                MWasSpecial = false;      // the last key was an arrow or such

public:

  SMIE_Keyboard(SAT_Window* AWindow) {
    MConnection = AWindow->on_PainterOwner_getXcbConnection();
    MWindow = AWindow->getXcbWindow();
    MSymbols = xcb_key_symbols_alloc(MConnection);
    MContext = xkb_context_new((xkb_context_flags)(XKB_CONTEXT_NO_DEFAULT_INCLUDES | XKB_CONTEXT_NO_ENVIRONMENT_NAMES));
    if (MContext) MTable = xkb_compose_table_new_from_locale(MContext,getLocale(),XKB_COMPOSE_COMPILE_NO_FLAGS);
    if (MTable) MCompose = xkb_compose_state_new(MTable,XKB_COMPOSE_STATE_NO_FLAGS);
  }

  ~SMIE_Keyboard() {
    xkb_compose_state_unref(MCompose);
    xkb_compose_table_unref(MTable);
    xkb_context_unref(MContext);
    xcb_key_symbols_free(MSymbols);
  }

  //----------

  xcb_connection_t* getConnection() { return MConnection; }

  //----------

  // the toolkit doesn't ask for the keyboard, and most hosts don't give it to us either

  void grabFocus() {
    xcb_set_input_focus(MConnection,XCB_INPUT_FOCUS_PARENT,MWindow,XCB_CURRENT_TIME);
    xcb_flush(MConnection);
  }

  //----------

  // AKey and AState: from the toolkit

  SMIE_Key translate(uint32_t AKey, uint32_t AState) {
    SMIE_Key key;
    key.code  = AKey;
    key.ctrl  = (AState & SAT_STATE_CTRL);
    key.shift = (AState & SAT_STATE_SHIFT);
    key.alt   = (AState & SAT_STATE_ALT);

    // these are the only ones the toolkit changes

    switch (AKey) {
      case SAT_KEY_ENTER:     key.name = "Enter";     return key;
      case SAT_KEY_ESC:       key.name = "Escape";    return key;
      case SAT_KEY_BACKSPACE: key.name = "Backspace"; return key;
      case SAT_KEY_HOME:      if (isSpecial(AKey,XKB_KEY_Home))   { key.name = "Home";   return key; } break;
      case SAT_KEY_END:       if (isSpecial(AKey,XKB_KEY_End))    { key.name = "End";    return key; } break;
      case SAT_KEY_LEFT:      if (isSpecial(AKey,XKB_KEY_Left))   { key.name = "Left";   return key; } break;
      case SAT_KEY_RIGHT:     if (isSpecial(AKey,XKB_KEY_Right))  { key.name = "Right";  return key; } break;
      case SAT_KEY_DELETE:    if (isSpecial(AKey,XKB_KEY_Delete)) { key.name = "Delete"; return key; } break;
    }

    char name[64] = "";
    xkb_keysym_get_name(AKey,name,sizeof(name));
    key.name = name;
    bool keypad = (key.name.compare(0,3,"KP_") == 0);
    if (keypad && isNumLock()) AState |= SAT_STATE_SHIFT;         // the numbers are in the same place
    else if (keypad && (key.name.size() > 5)) key.name = key.name.substr(3);
    if (key.name == "Prior") key.name = "Page_Up";
    else if (key.name == "Next") key.name = "Page_Down";
    if (key.name == "KP_Enter") key.name = "Enter";
    else if (key.name == "space") key.name = "Space";
    else if ((key.name == "plus") || (key.name == "KP_Add")) key.name = "Plus";
    else if ((key.name == "minus") || (key.name == "KP_Subtract")) key.name = "Minus";
    else if ((key.name.size() == 1) && (key.name[0] >= 'a') && (key.name[0] <= 'z')) key.name[0] -= 32;
    if (!key.ctrl && !key.alt) key.text = compose(getSymbol(AKey,AState));
    if (keypad && !key.text.empty()) key.name = key.text;
    MWasSpecial = key.text.empty();
    return key;
  }

  //----------

  // the toolkit has the same number for some keys as X11 has for a letter: Delete is a dot, and Right is '. the one that is
  // down now is the right one. on a busy computer it can be up again already. then it is what the keyboard doesn't have
  // as a letter, or the same kind as the last one

  bool isSpecial(xcb_keysym_t ALetter, xcb_keysym_t ASpecial) {
    if (isDown(ASpecial)) MWasSpecial = true;
    else if (isDown(ALetter)) MWasSpecial = false;
    else if (!getSymbol(ALetter,0)) MWasSpecial = true;
    return MWasSpecial;
  }

  //----------

  // is this key down now? AKey: from the toolkit

  bool isDown(xcb_keysym_t AKeysym) {
    xcb_query_keymap_reply_t* reply = xcb_query_keymap_reply(MConnection,xcb_query_keymap(MConnection),nullptr);
    xcb_keycode_t* codes = xcb_key_symbols_get_keycode(MSymbols,AKeysym);
    bool result = false;
    for (int i=0; reply && codes && (codes[i] != XCB_NO_SYMBOL); i++) {
      if (reply->keys[codes[i] / 8] & (1 << (codes[i] % 8))) result = true;
    }
    ::free(codes);    // not from us, so the leak detector in the toolkit shouldn't see it
    ::free(reply);
    return result;
  }

//------------------------------
private:
//------------------------------

  bool isNumLock() {
    xcb_query_pointer_reply_t* reply = xcb_query_pointer_reply(MConnection,xcb_query_pointer(MConnection,MWindow),nullptr);
    bool result = reply && (reply->mask & XCB_MOD_MASK_2);
    ::free(reply);
    return result;
  }

  //----------

  static const char* getLocale() {
    for (const char* name : { "LC_ALL", "LC_CTYPE", "LANG" }) {
      const char* locale = getenv(name);
      if (locale && locale[0]) return (strcmp(locale,"C") && strcmp(locale,"POSIX")) ? locale : "en_US.UTF-8";
    }
    return "en_US.UTF-8";
  }

  //----------

  // finds the key again, and looks at what it writes with shift and alt gr

  xcb_keysym_t getSymbol(uint32_t AKey, uint32_t AState) {
    xcb_keycode_t* codes = xcb_key_symbols_get_keycode(MSymbols,AKey);
    if (!codes) return 0;
    xcb_keysym_t result = 0;
    for (int i=0; !result && (codes[i] != XCB_NO_SYMBOL); i++) {
      xcb_keysym_t plain = xcb_key_symbols_get_keysym(MSymbols,codes[i],0);
      if (plain != AKey) continue;
      xcb_keysym_t shifted = xcb_key_symbols_get_keysym(MSymbols,codes[i],1);
      bool shift = (AState & SAT_STATE_SHIFT);
      if ((AState & SAT_STATE_CAPS) && (xkb_keysym_to_upper(plain) != plain)) shift = !shift;
      if (AState & SAT_STATE_ALTGR) result = xcb_key_symbols_get_keysym(MSymbols,codes[i],shift ? 5 : 4);
      else if (shift) result = shifted ? shifted : xkb_keysym_to_upper(plain);
      else result = plain;
    }
    ::free(codes);
    return result;
  }

  //----------

  // on many keyboards ^ and ~ only wait for the next key: ^ and e is ê, and ^ and space is ^

  std::string compose(xcb_keysym_t ASymbol) {
    char text[64] = "";
    if (MCompose && ASymbol && (xkb_compose_state_feed(MCompose,ASymbol) == XKB_COMPOSE_FEED_ACCEPTED)) {
      switch (xkb_compose_state_get_status(MCompose)) {
        case XKB_COMPOSE_COMPOSING: return "";
        case XKB_COMPOSE_CANCELLED: xkb_compose_state_reset(MCompose); return "";
        case XKB_COMPOSE_COMPOSED:
          xkb_compose_state_get_utf8(MCompose,text,sizeof(text));
          xkb_compose_state_reset(MCompose);
          return text;
        default: break;
      }
    }
    if (!ASymbol || (xkb_keysym_to_utf8(ASymbol,text,sizeof(text)) <= 0)) return "";
    if ((unsigned char)text[0] < 32 || text[0] == 127) return "";
    return text;
  }

};

//----------------------------------------------------------------------
#endif
