#ifndef smie_actions_included
#define smie_actions_included
//----------------------------------------------------------------------

/*
  everything a user can do has a name, like "edit.undo". menus, toolbars and shortcuts
  only refer to the names, so a config can put them wherever it wants
*/

#include <algorithm>
#include <functional>
#include <map>
#include "core/smie_action_help.h"
#include "core/smie_config.h"

//----------------------------------------------------------------------

struct SMIE_Action {
  std::string           id;                     // "edit.undo"
  std::string           title;                  // in menus and on buttons
  std::string           menu;                   // "Edit". empty = not in a menu
  std::string           shortcut;               // "Ctrl+Z", or empty. a config can change it
  std::function<void()> run;
  std::function<bool()> enabled   = nullptr;    // nullptr = always
  std::function<bool()> checked   = nullptr;    // nullptr = never
  bool                  line      = false;      // a line above it in the menu
  bool                  fallback  = false;      // only used if nobody else has an action with this id
  std::string           about     = "";         // what it does. empty: see smie_action_help.h
};

//----------------------------------------------------------------------

class SMIE_Actions {

private:

  std::vector<SMIE_Action>          MActions    = {};
  std::map<std::string,std::string> MShortcuts  = {};     // from "Ctrl+Z" to "edit.undo"
  std::map<std::string,std::string> MOriginal   = {};     // before the user changed them

public:

  // the panel that has the keyboard can take over an action, like Copy and Undo in a text.
  // returns true if it does. *ARun is what to do, or nullptr if it can't be done now

  std::function<bool(const std::string& AId, std::function<void()>* ARun)> redirect = nullptr;

public:

  void add(const SMIE_Action& AAction) {
    SMIE_Action* old = const_cast<SMIE_Action*>(find(AAction.id));
    if (old && AAction.fallback) return;
    if (old && old->fallback) *old = AAction;
    else MActions.push_back(AAction);
    if (!AAction.shortcut.empty()) MShortcuts[normalize(AAction.shortcut)] = AAction.id;
  }

  //----------

  const SMIE_Action* find(const std::string& AId) const {
    for (const SMIE_Action& action : MActions) if (action.id == AId) return &action;
    return nullptr;
  }

  //----------

  static std::string getAbout(const SMIE_Action& AAction) { return AAction.about.empty() ? SMIE_GetActionHelp(AAction.id) : AAction.about; }

  //----------

  const std::vector<SMIE_Action>& getActions() const { return MActions; }

  //----------

  bool isEnabled(const SMIE_Action& AAction) const {
    std::function<void()> run;
    if (redirect && redirect(AAction.id,&run)) return run != nullptr;
    return !AAction.enabled || AAction.enabled();
  }

  //----------

  // returns false if there is nothing with this name, or it can't be done now

  bool run(const std::string& AId) const {
    const SMIE_Action* found = find(AId);
    if (!found || !isEnabled(*found)) return false;
    std::function<void()> run = found->run;
    if (redirect) redirect(AId,&run);
    run();
    return true;
  }

//------------------------------
public: // menus
//------------------------------

  // in the order they were added

  SMIE_Strings getMenus() const {
    SMIE_Strings result;
    for (const SMIE_Action& action : MActions) {
      if (!action.menu.empty() && (std::find(result.begin(),result.end(),action.menu) == result.end())) result.push_back(action.menu);
    }
    return result;
  }

  //----------

  std::vector<SMIE_Action> getMenu(const std::string& AMenu) const {
    std::vector<SMIE_Action> result;
    for (const SMIE_Action& action : MActions) if (action.menu == AMenu) result.push_back(action);
    return result;
  }

//------------------------------
public: // shortcuts
//------------------------------

  // the [keys] section: shortcut = action. without an action, the shortcut is removed

  SMIE_Strings setShortcuts(const SMIE_Config& AConfig) {
    SMIE_Strings errors;
    for (const SMIE_ConfigItem& item : AConfig.getSection("keys")) {
      std::string shortcut = normalize(item.key);
      if (shortcut.empty()) { errors.push_back(AConfig.error(item,"'" + item.key + "' is not a shortcut")); continue; }
      if (item.value.empty()) { MShortcuts.erase(shortcut); continue; }
      if (!find(item.value)) { errors.push_back(AConfig.error(item,"there is no action called '" + item.value + "'")); continue; }
      MShortcuts[shortcut] = item.value;
    }
    return errors;
  }

  //----------

  // one more shortcut for an action

  void bind(const std::string& AShortcut, const std::string& AId) { MShortcuts[normalize(AShortcut)] = AId; }

  //----------

  // the action for a shortcut, or empty

  std::string findShortcut(const std::string& AShortcut) const {
    auto it = MShortcuts.find(normalize(AShortcut));
    return (it == MShortcuts.end()) ? "" : it->second;
  }

  //----------

  // for the menus: the shortcut it came with if that is still in use, else the first one

  std::string getShortcut(const std::string& AId) const {
    const SMIE_Action* action = find(AId);
    if (action && !action->shortcut.empty() && (findShortcut(action->shortcut) == AId)) return normalize(action->shortcut);
    for (const auto& item : MShortcuts) if (item.second == AId) return item.first;
    return "";
  }

  //----------

  // all of them

  SMIE_Strings getShortcuts(const std::string& AId) const { return findKeys(MShortcuts,AId); }

//------------------------------
public: // shortcuts changed by the user
//------------------------------

  void keepOriginal() { MOriginal = MShortcuts; }

  void removeShortcuts(const std::string& AId) {
    for (const std::string& key : getShortcuts(AId)) MShortcuts.erase(key);
  }

  // takes the keys back from other actions that have them now

  void resetShortcuts(const std::string& AId) {
    removeShortcuts(AId);
    for (const std::string& key : findKeys(MOriginal,AId)) MShortcuts[key] = AId;
  }

  void resetShortcuts() { MShortcuts = MOriginal; }

  bool isChanged(const std::string& AId) const { return getShortcuts(AId) != findKeys(MOriginal,AId); }

  //----------

  // the same as a [keys] section, with what is different from the original

  std::string changesToText() const {
    std::string result = "[keys]\n";
    for (const auto& item : MShortcuts) {
      auto it = MOriginal.find(item.first);
      if ((it == MOriginal.end()) || (it->second != item.second)) result += item.first + " = " + item.second + "\n";
    }
    for (const auto& item : MOriginal) if (!MShortcuts.count(item.first)) result += item.first + " =\n";
    return result;
  }

  //----------

  // "shift+ctrl+z" -> "Ctrl+Shift+Z". empty if it isn't a shortcut

  static std::string normalize(const std::string& AText) {
    bool ctrl = false, shift = false, alt = false;
    std::string key;
    size_t begin = 0;
    while (begin <= AText.size()) {
      size_t end = AText.find('+',begin);
      if (end == std::string::npos) end = AText.size();
      std::string part = SMIE_Config::trim(AText.substr(begin,end - begin));
      for (char& c : part) if ((c >= 'A') && (c <= 'Z')) c += 32;
      if (part == "ctrl") ctrl = true;
      else if (part == "shift") shift = true;
      else if (part == "alt") alt = true;
      else if (part.empty() || !key.empty()) return "";
      else key = part;
      begin = end + 1;
    }
    if (key.empty()) return "";
    if (key[0] >= 'a' && key[0] <= 'z') key[0] -= 32;
    return std::string(ctrl ? "Ctrl+" : "") + (shift ? "Shift+" : "") + (alt ? "Alt+" : "") + key;
  }

private:

  static SMIE_Strings findKeys(const std::map<std::string,std::string>& AShortcuts, const std::string& AId) {
    SMIE_Strings result;
    for (const auto& item : AShortcuts) if (item.second == AId) result.push_back(item.first);
    return result;
  }

};

//----------------------------------------------------------------------
#endif
