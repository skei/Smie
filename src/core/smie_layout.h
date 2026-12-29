#ifndef smie_layout_included
#define smie_layout_included
//----------------------------------------------------------------------

/*
  where the panels are: a tree. a node is either split into smaller parts, side by side or
  on top of each other, or it has panels, stacked as tabs.

    [layout]
    root   = split-h left:180 middle:* right:240
    middle = split-v graph:* log:120
    right  = tabs inspector knobs

  the first word is what it is. "tabs" without panels is an empty place. a name is another line here, or a panel. the number is the size in
  units, * is the rest. if there are several *, they share it. *2 gets twice as much as *

  nothing is drawn here, and nothing about what is in the panels is known
*/

#include <algorithm>
#include <map>
#include <memory>
#include "core/smie_config.h"

//----------------------------------------------------------------------

struct SMIE_Box {
  double x = 0.0;
  double y = 0.0;
  double w = 0.0;
  double h = 0.0;
  bool contains(double AXpos, double AYpos) const { return (AXpos >= x) && (AXpos < x + w) && (AYpos >= y) && (AYpos < y + h); }
};

//----------

struct SMIE_LayoutNode;
typedef std::unique_ptr<SMIE_LayoutNode> SMIE_LayoutPtr;

struct SMIE_LayoutNode {
  enum Type { TABS, SPLIT_H, SPLIT_V };         // SPLIT_H: side by side
  Type                        type      = TABS;
  SMIE_LayoutNode*            parent    = nullptr;
  bool                        is_rest   = true;
  double                      size      = 1.0;  // units, or the share of the rest
  std::vector<SMIE_LayoutPtr> children  = {};   // of a split
  SMIE_Strings                panels    = {};   // of tabs
  size_t                      active    = 0;
  bool                        is_kept   = false;  // tabs without panels, that stay so the others don't grow
  SMIE_Box                    box       = {};   // pixels, after SMIE_Layout::arrange()
};

enum SMIE_DockSide { SMIE_DOCK_TAB, SMIE_DOCK_LEFT, SMIE_DOCK_RIGHT, SMIE_DOCK_TOP, SMIE_DOCK_BOTTOM };

//----------

// where a panel was when it was closed: in the same tabs as these panels, or beside the part with them

struct SMIE_Place {
  SMIE_DockSide side          = SMIE_DOCK_TAB;
  size_t        index         = 0;      // of the tab
  bool          is_rest       = true;   // its size, and what was beside it
  double        size          = 1.0;
  bool          next_is_rest  = true;
  double        next_size     = 1.0;
  SMIE_Strings  panels        = {};
};

//----------------------------------------------------------------------

class SMIE_Layout {

private:

  SMIE_LayoutPtr  MRoot       = nullptr;
  double          MScale      = 1.0;
  double          MGap        = 4.0;    // between the parts, in units
  double          MMinSize    = 40.0;
  std::map<std::string,SMIE_Place> MPlaces = {};    // of panels that have been closed
  std::string     MSection    = "layout";

public:

  SMIE_Layout() {
    MRoot = makeTabs({});
  }

  //----------

  SMIE_LayoutNode* getRoot() { return MRoot.get(); }

//------------------------------
public: // config
//------------------------------

  // APanels: the panels there are. returns what is wrong, or empty if ok.
  // if something is wrong, the rest is still used

  // ASection: windows with panels have their own. AUsed: a panel can only be in one place, also when there are several layouts

  SMIE_Strings load(const SMIE_Config& AConfig, const SMIE_Strings& APanels, const std::string& ASection="layout", SMIE_Strings* AUsed=nullptr) {
    SMIE_Strings errors;
    SMIE_Strings used;
    if (!AUsed) AUsed = &used;
    MSection = ASection;
    if (AConfig.find(MSection,"root")) MRoot = loadNode(AConfig,APanels,"root",AUsed,&errors);
    else MRoot = makeTabs({});
    clean();
    MPlaces.clear();
    if (MSection != "layout") return errors;
    for (const SMIE_ConfigItem& item : AConfig.getSection("places")) loadPlace(item.key,SMIE_Config::splitWords(item.value));
    return errors;
  }

  //----------

  // the same as a [layout] section

  std::string toText(const std::string& ASection="layout") const {
    std::string result = "[" + ASection + "]\n";
    int count = 0;
    writeNode(MRoot.get(),"root",&count,&result);
    return result;
  }

  //----------

  // the same as a [places] section: name = side index size size-of-the-next panels

  std::string placesToText() const {
    static const char* sides[] = { "tab", "left", "right", "top", "bottom" };
    std::string result = "[places]\n";
    for (const auto& item : MPlaces) {
      const SMIE_Place& place = item.second;
      result += item.first + " = " + sides[place.side] + " " + std::to_string(place.index);
      result += std::string(" ") + (place.is_rest ? "*" : "") + SMIE_FloatToText((float)place.size);
      result += std::string(" ") + (place.next_is_rest ? "*" : "") + SMIE_FloatToText((float)place.next_size);
      for (const std::string& panel : place.panels) result += " " + panel;
      result += "\n";
    }
    return result;
  }

//------------------------------
public: // finding
//------------------------------

  std::vector<SMIE_LayoutNode*> getTabs() {
    std::vector<SMIE_LayoutNode*> result;
    collect(MRoot.get(),true,&result);
    return result;
  }

  std::vector<SMIE_LayoutNode*> getSplits() {
    std::vector<SMIE_LayoutNode*> result;
    collect(MRoot.get(),false,&result);
    return result;
  }

  // the tabs with this panel, or nullptr

  SMIE_LayoutNode* findPanel(const std::string& APanel) {
    for (SMIE_LayoutNode* node : getTabs()) {
      if (std::find(node->panels.begin(),node->panels.end(),APanel) != node->panels.end()) return node;
    }
    return nullptr;
  }

  // from left to right, and downwards

  SMIE_Strings getPanels() {
    SMIE_Strings result;
    for (SMIE_LayoutNode* node : getTabs()) result.insert(result.end(),node->panels.begin(),node->panels.end());
    return result;
  }

  SMIE_LayoutNode* findTabsAt(double AXpos, double AYpos) {
    for (SMIE_LayoutNode* node : getTabs()) if (node->box.contains(AXpos,AYpos)) return node;
    return nullptr;
  }

//------------------------------
public: // sizes
//------------------------------

  void arrange(SMIE_Box ABox, double AScale) {
    MScale = AScale;
    arrangeNode(MRoot.get(),ABox);
  }

  //----------

  // finds the divider at a position. it is after child number AIndex

  bool findDivider(double AXpos, double AYpos, SMIE_LayoutNode** ASplit, size_t* AIndex) {
    double extra = 2.0 * MScale;                    // easier to hit
    for (SMIE_LayoutNode* split : getSplits()) {
      for (size_t i=0; i+1<split->children.size(); i++) {
        SMIE_Box a = split->children[i]->box;
        SMIE_Box b = split->children[i+1]->box;
        SMIE_Box gap = a;
        if (split->type == SMIE_LayoutNode::SPLIT_H) { gap.x = a.x + a.w - extra; gap.w = b.x - gap.x + extra; }
        else                                         { gap.y = a.y + a.h - extra; gap.h = b.y - gap.y + extra; }
        if (!gap.contains(AXpos,AYpos)) continue;
        *ASplit = split;
        *AIndex = i;
        return true;
      }
    }
    return false;
  }

  //----------

  // ADelta: pixels. what one side gets, the other loses. call arrange() afterwards

  void moveDivider(SMIE_LayoutNode* ASplit, size_t AIndex, double ADelta) {
    SMIE_LayoutNode* a = ASplit->children[AIndex].get();
    SMIE_LayoutNode* b = ASplit->children[AIndex+1].get();
    bool is_h = (ASplit->type == SMIE_LayoutNode::SPLIT_H);
    double size_a = is_h ? a->box.w : a->box.h;
    double size_b = is_h ? b->box.w : b->box.h;
    double smallest = MMinSize * MScale;
    if (size_a + size_b < smallest * 2.0) return;
    if (size_a + ADelta < smallest) ADelta = smallest - size_a;
    if (size_b - ADelta < smallest) ADelta = size_b - smallest;
    double both = a->size + b->size;                // if both are rest, they keep their share together
    if (a->is_rest && b->is_rest) {
      a->size = both * (size_a + ADelta) / (size_a + size_b);
      b->size = both - a->size;
      return;
    }
    if (!a->is_rest) a->size = (size_a + ADelta) / MScale;
    if (!b->is_rest) b->size = (size_b - ADelta) / MScale;
  }

//------------------------------
public: // changing
//------------------------------

  // moves a panel, or adds it if it isn't there. ATarget: tabs, or the root, to get a whole side of the window.
  // AIndex: before which tab, or -1. then it is last, or stays where it is

  void dock(const std::string& APanel, SMIE_LayoutNode* ATarget, SMIE_DockSide ASide, int AIndex=-1) {
    SMIE_LayoutNode* from = findPanel(APanel);
    if ((from == ATarget) && (((ASide == SMIE_DOCK_TAB) && (AIndex < 0)) || (ATarget->panels.size() == 1))) return;
    MPlaces.erase(APanel);
    for (auto& item : MPlaces) {                      // the ones that were together with it, aren't any more
      SMIE_Strings* panels = &item.second.panels;
      if ((item.second.side == SMIE_DOCK_TAB) && findPanel(item.first)) panels->erase(std::remove(panels->begin(),panels->end(),APanel),panels->end());
    }
    if (ATarget->type != SMIE_LayoutNode::TABS) {
      if (ASide != SMIE_DOCK_TAB) dockAtEdge(APanel,from,ASide);
      return;
    }
    size_t index = ((AIndex < 0) || (AIndex > (int)ATarget->panels.size())) ? ATarget->panels.size() : AIndex;
    if (from == ATarget) {
      size_t old = std::find(from->panels.begin(),from->panels.end(),APanel) - from->panels.begin();
      if (old < index) index--;
    }
    if (from) takePanel(from,APanel);
    if (ASide == SMIE_DOCK_TAB) {
      ATarget->panels.insert(ATarget->panels.begin() + index,APanel);
      ATarget->active = index;
    }
    else {
      bool is_h = (ASide == SMIE_DOCK_LEFT) || (ASide == SMIE_DOCK_RIGHT);
      bool first = (ASide == SMIE_DOCK_LEFT) || (ASide == SMIE_DOCK_TOP);
      splitNode(ATarget,is_h,first,APanel);
    }
    clean();
  }

  //----------

  void removePanel(const std::string& APanel) {
    SMIE_LayoutNode* from = findPanel(APanel);
    if (!from) return;
    rememberPlace(from,APanel);
    takePanel(from,APanel);
    from->is_kept = from->panels.empty() && isOnlyRest(from);
    clean();
  }

  // the others get the space

  void removeEmpty(SMIE_LayoutNode* ATabs) {
    for (SMIE_LayoutNode* tabs : getTabs()) if (tabs == ATabs) tabs->is_kept = false;
    clean();
  }

  //----------

  // puts a panel back where it was when it was closed. returns false if that place can't be found

  bool openPanel(const std::string& APanel) {
    if (findPanel(APanel)) return true;

    // another one can remember that they were in the same tabs. (this one was closed after that one)

    for (const auto& item : MPlaces) {
      if ((item.second.side != SMIE_DOCK_TAB) || (std::find(item.second.panels.begin(),item.second.panels.end(),APanel) == item.second.panels.end())) continue;
      SMIE_LayoutNode* tabs = findPanel(item.first);
      if (!tabs) continue;
      std::map<std::string,SMIE_Place>::iterator own = MPlaces.find(APanel);
      if ((own != MPlaces.end()) && (own->second.side == SMIE_DOCK_TAB) && !own->second.panels.empty()) continue;
      size_t place = std::find(item.second.panels.begin(),item.second.panels.end(),APanel) - item.second.panels.begin();
      addTab(tabs,(place < item.second.index) ? 0 : tabs->panels.size(),APanel);
      return true;
    }
    std::map<std::string,SMIE_Place>::iterator found = MPlaces.find(APanel);
    if (found == MPlaces.end()) return false;
    SMIE_Place place = found->second;
    if (place.side == SMIE_DOCK_TAB) {
      SMIE_LayoutNode* best = nullptr;
      size_t most = 0;
      for (SMIE_LayoutNode* tabs : getTabs()) {
        size_t count = countPanels(tabs,place.panels);
        if (count > most) { most = count; best = tabs; }
      }
      if (best) { addTab(best,place.index,APanel); return true; }

      // the others are closed too. the last of them knows where they were

      for (const std::string& other : place.panels) {
        std::map<std::string,SMIE_Place>::iterator next = MPlaces.find(other);
        if ((next == MPlaces.end()) || (next->second.side == SMIE_DOCK_TAB)) continue;
        return openEmpty(APanel,next->second) || openBeside(APanel,next->second);
      }
      return false;
    }
    return openEmpty(APanel,place) || openBeside(APanel,place);
  }

  //----------

  // brings it to the front of its tabs

  void showPanel(const std::string& APanel) {
    SMIE_LayoutNode* node = findPanel(APanel);
    if (!node) return;
    node->active = std::find(node->panels.begin(),node->panels.end(),APanel) - node->panels.begin();
  }

//------------------------------
private:
//------------------------------

  static void addTab(SMIE_LayoutNode* ATabs, size_t AIndex, const std::string& APanel) {
    size_t index = std::min(AIndex,ATabs->panels.size());
    ATabs->panels.insert(ATabs->panels.begin() + index,APanel);
    ATabs->active = index;
  }

  //----------

  // is this what takes the space the others don't use?

  static bool isOnlyRest(const SMIE_LayoutNode* ANode) {
    if (!ANode->parent || !ANode->is_rest) return false;
    for (const SMIE_LayoutPtr& child : ANode->parent->children) if ((child.get() != ANode) && child->is_rest) return false;
    return true;
  }

  // the empty place that is nearest to what was beside it

  bool openEmpty(const std::string& APanel, const SMIE_Place& APlace) {
    if (!APlace.is_rest) return false;
    SMIE_LayoutNode* best = nullptr;
    size_t most = 0;
    for (SMIE_LayoutNode* tabs : getTabs()) {
      if (!tabs->is_kept || !tabs->parent) continue;
      size_t count = countPanels(tabs->parent,APlace.panels) + 1;
      if (count > most) { most = count; best = tabs; }
    }
    if (!best) return false;
    addTab(best,0,APanel);
    clean();
    return true;
  }

  //----------

  static size_t countPanels(SMIE_LayoutNode* ANode, const SMIE_Strings& APanels) {
    size_t result = 0;
    for (const std::string& panel : ANode->panels) if (std::find(APanels.begin(),APanels.end(),panel) != APanels.end()) result++;
    for (SMIE_LayoutPtr& child : ANode->children) result += countPanels(child.get(),APanels);
    return result;
  }

  static void collectPanels(SMIE_LayoutNode* ANode, SMIE_Strings* AResult) {
    AResult->insert(AResult->end(),ANode->panels.begin(),ANode->panels.end());
    for (SMIE_LayoutPtr& child : ANode->children) collectPanels(child.get(),AResult);
  }

  //----------

  void rememberPlace(SMIE_LayoutNode* AFrom, const std::string& APanel) {
    SMIE_Place place;
    if (AFrom->panels.size() > 1) {
      place.panels = AFrom->panels;
      place.index = std::find(AFrom->panels.begin(),AFrom->panels.end(),APanel) - AFrom->panels.begin();
      place.panels.erase(place.panels.begin() + place.index);
    }
    else {
      SMIE_LayoutNode* parent = AFrom->parent;
      if (!parent || (parent->children.size() < 2)) return;     // the last one of all
      size_t index = findChild(parent,AFrom);
      bool first = (index + 1 < parent->children.size());       // it is before the next one, or after the previous
      SMIE_LayoutNode* next = parent->children[first ? index + 1 : index - 1].get();
      bool is_h = (parent->type == SMIE_LayoutNode::SPLIT_H);
      place.side = is_h ? (first ? SMIE_DOCK_LEFT : SMIE_DOCK_RIGHT) : (first ? SMIE_DOCK_TOP : SMIE_DOCK_BOTTOM);
      place.is_rest = AFrom->is_rest;
      place.size = AFrom->size;
      place.next_is_rest = next->is_rest;
      place.next_size = next->size;
      collectPanels(next,&place.panels);
    }
    MPlaces[APanel] = place;
  }

  //----------

  bool openBeside(const std::string& APanel, const SMIE_Place& APlace) {
    size_t total = countPanels(MRoot.get(),APlace.panels);
    if (total == 0) return false;
    SMIE_LayoutNode* next = MRoot.get();              // the smallest part that has all of them
    for (bool found = true; found; ) {
      found = false;
      for (SMIE_LayoutPtr& child : next->children) if (countPanels(child.get(),APlace.panels) == total) { next = child.get(); found = true; break; }
    }
    bool is_h = (APlace.side == SMIE_DOCK_LEFT) || (APlace.side == SMIE_DOCK_RIGHT);
    bool first = (APlace.side == SMIE_DOCK_LEFT) || (APlace.side == SMIE_DOCK_TOP);
    bool is_same = next->parent && (next->parent->type == (is_h ? SMIE_LayoutNode::SPLIT_H : SMIE_LayoutNode::SPLIT_V));
    double size = next->size;
    SMIE_LayoutNode* fresh = splitNode(next,is_h,first,APanel);
    fresh->is_rest = APlace.is_rest;
    fresh->size = APlace.size;
    if (!is_same || (APlace.is_rest && next->is_rest)) {
      next->is_rest = APlace.next_is_rest;
      next->size = APlace.next_size;
    }
    else next->size = size;                           // the others keep the size they have now
    clean();
    return true;
  }

  //----------

  void loadPlace(const std::string& APanel, const SMIE_Strings& AWords) {
    static const SMIE_Strings sides = { "tab", "left", "right", "top", "bottom" };
    SMIE_Place place;
    if (AWords.size() < 5) return;
    size_t side = std::find(sides.begin(),sides.end(),AWords[0]) - sides.begin();
    float index = 0.0f;
    if ((side >= sides.size()) || !SMIE_ParseFloat(AWords[1],&index) || (index < 0.0f) || (index > 1000.0f)) return;
    if (!parseSize(AWords[2],&place.is_rest,&place.size) || !parseSize(AWords[3],&place.next_is_rest,&place.next_size)) return;
    place.side = (SMIE_DockSide)side;
    place.index = (size_t)index;
    place.panels.assign(AWords.begin() + 4,AWords.end());
    MPlaces[APanel] = place;
  }

  static bool parseSize(const std::string& AText, bool* AIsRest, double* ASize) {
    float value = 0.0f;
    *AIsRest = (AText[0] == '*');
    if (!SMIE_ParseFloat(*AIsRest ? AText.substr(1) : AText,&value) || !(value > 0.0f)) return false;
    *ASize = value;
    return true;
  }

  //----------

  static SMIE_LayoutPtr makeTabs(const SMIE_Strings& APanels) {
    SMIE_LayoutPtr node(new SMIE_LayoutNode());
    node->panels = APanels;
    return node;
  }

  //----------

  SMIE_LayoutPtr loadNode(const SMIE_Config& AConfig, const SMIE_Strings& APanels, const std::string& AName, SMIE_Strings* AUsed, SMIE_Strings* AErrors) {
    const SMIE_ConfigItem* item = AConfig.find(MSection,AName);
    if (!item) {
      if (std::find(APanels.begin(),APanels.end(),AName) == APanels.end()) {
        AErrors->push_back(AConfig.getFile() + ": there is no panel, and no line in [" + MSection + "], called '" + AName + "'");
        return makeTabs({});
      }
      if (!use(AName,AUsed)) { AErrors->push_back(AConfig.getFile() + ": '" + AName + "' is in the layout twice"); return makeTabs({}); }
      return makeTabs({ AName });
    }
    if (!use("line " + MSection + " " + AName,AUsed)) { AErrors->push_back(AConfig.error(*item,"'" + AName + "' is used twice")); return makeTabs({}); }
    SMIE_Strings words = SMIE_Config::splitWords(item->value);
    SMIE_LayoutPtr node = makeTabs({});
    std::string type = words.empty() ? "" : words[0];
    if ((type == "tabs") || (type == "panel")) {
      node->is_kept = (words.size() == 1);
      for (size_t i=1; i<words.size(); i++) {
        std::string name = words[i];
        bool active = (name.back() == '*');         // the one in front
        if (active) name.pop_back();
        if (std::find(APanels.begin(),APanels.end(),name) == APanels.end()) AErrors->push_back(AConfig.error(*item,"there is no panel called '" + name + "'"));
        else if (!use(name,AUsed)) AErrors->push_back(AConfig.error(*item,"'" + name + "' is in the layout twice"));
        else {
          if (active) node->active = node->panels.size();
          node->panels.push_back(name);
        }
      }
      return node;
    }
    if ((type != "split-h") && (type != "split-v")) {
      AErrors->push_back(AConfig.error(*item,"this should start with split-h, split-v or tabs"));
      return node;
    }
    node->type = (type == "split-h") ? SMIE_LayoutNode::SPLIT_H : SMIE_LayoutNode::SPLIT_V;
    for (size_t i=1; i<words.size(); i++) {
      size_t colon = words[i].find(':');
      std::string size = (colon == std::string::npos) ? "*" : words[i].substr(colon + 1);
      SMIE_LayoutPtr child = loadNode(AConfig,APanels,words[i].substr(0,colon),AUsed,AErrors);
      child->is_rest = (!size.empty() && (size[0] == '*'));
      child->size = 1.0;
      if (size != "*") {
        float value = 0.0f;
        if (!SMIE_ParseFloat(child->is_rest ? size.substr(1) : size,&value) || (value <= 0.0f)) {
          AErrors->push_back(AConfig.error(*item,"'" + size + "' is not a size"));
          value = child->is_rest ? 1.0f : 200.0f;
        }
        child->size = value;
      }
      child->parent = node.get();
      node->children.push_back(std::move(child));
    }
    return node;
  }

  //----------

  static bool use(const std::string& AName, SMIE_Strings* AUsed) {
    if (std::find(AUsed->begin(),AUsed->end(),AName) != AUsed->end()) return false;
    AUsed->push_back(AName);
    return true;
  }

  //----------

  static void writeNode(const SMIE_LayoutNode* ANode, const std::string& AName, int* ACount, std::string* AText) {
    if (ANode->type == SMIE_LayoutNode::TABS) {
      *AText += AName + " = tabs";
      for (size_t i=0; i<ANode->panels.size(); i++) *AText += " " + ANode->panels[i] + (((i == ANode->active) && (i > 0)) ? "*" : "");
      *AText += "\n";
      return;
    }
    std::string line = AName + ((ANode->type == SMIE_LayoutNode::SPLIT_H) ? " = split-h" : " = split-v");
    SMIE_Strings names;
    for (const SMIE_LayoutPtr& child : ANode->children) {
      names.push_back("part." + std::to_string(++*ACount));
      line += " " + names.back() + ":" + (child->is_rest ? "*" : "") + SMIE_FloatToText((float)child->size);
    }
    *AText += line + "\n";
    for (size_t i=0; i<names.size(); i++) writeNode(ANode->children[i].get(),names[i],ACount,AText);
  }

  //----------

  static void collect(SMIE_LayoutNode* ANode, bool ATabs, std::vector<SMIE_LayoutNode*>* AResult) {
    if ((ANode->type == SMIE_LayoutNode::TABS) == ATabs) AResult->push_back(ANode);
    for (SMIE_LayoutPtr& child : ANode->children) collect(child.get(),ATabs,AResult);
  }

  //----------

  void arrangeNode(SMIE_LayoutNode* ANode, SMIE_Box ABox) {
    ANode->box = ABox;
    if (ANode->type == SMIE_LayoutNode::TABS) return;
    bool is_h = (ANode->type == SMIE_LayoutNode::SPLIT_H);
    double length = is_h ? ABox.w : ABox.h;
    double gap = std::min(MGap * MScale,length * 0.5 / ANode->children.size());
    double total = length - gap * (ANode->children.size() - 1);
    double fixed = 0.0, shares = 0.0;
    int num_rest = 0;
    for (SMIE_LayoutPtr& child : ANode->children) {
      if (child->is_rest) { shares += child->size; num_rest++; }
      else fixed += child->size * MScale;
    }

    // the fixed ones shrink if the window is too small, and grow if there is nothing else

    double available = total - num_rest * MMinSize * MScale;
    if (available < 0.0) available = 0.0;
    double factor = 1.0;
    if ((fixed > available) || (num_rest == 0)) factor = (fixed > 0.0) ? available / fixed : 0.0;
    double rest = total - fixed * factor;
    double pos = is_h ? ABox.x : ABox.y;
    for (SMIE_LayoutPtr& child : ANode->children) {
      double size = child->is_rest ? rest * child->size / shares : child->size * MScale * factor;
      SMIE_Box box = ABox;
      if (is_h) { box.x = pos; box.w = size; }
      else      { box.y = pos; box.h = size; }
      arrangeNode(child.get(),box);
      pos += size + gap;
    }
  }

  //----------

  // the whole left, right, top or bottom side

  void dockAtEdge(const std::string& APanel, SMIE_LayoutNode* AFrom, SMIE_DockSide ASide) {
    bool is_h = (ASide == SMIE_DOCK_LEFT) || (ASide == SMIE_DOCK_RIGHT);
    bool first = (ASide == SMIE_DOCK_LEFT) || (ASide == SMIE_DOCK_TOP);
    double size = is_h ? MRoot->box.w : MRoot->box.h;                   // the same size as before, if that isn't too much
    if (AFrom && (AFrom->box.w > 0.0)) size = std::min(size * 0.3,is_h ? AFrom->box.w : AFrom->box.h);
    else size *= 0.25;
    if (AFrom) takePanel(AFrom,APanel);
    SMIE_LayoutNode::Type type = is_h ? SMIE_LayoutNode::SPLIT_H : SMIE_LayoutNode::SPLIT_V;
    if (MRoot->type != type) {
      SMIE_LayoutPtr split(new SMIE_LayoutNode());
      split->type = type;
      MRoot->is_rest = true;
      MRoot->size = 1.0;
      MRoot->parent = split.get();
      split->children.push_back(std::move(MRoot));
      MRoot = std::move(split);
    }
    SMIE_LayoutPtr fresh = makeTabs({ APanel });
    fresh->is_rest = false;
    fresh->size = std::max(size / MScale,MMinSize);
    fresh->parent = MRoot.get();
    MRoot->children.insert(first ? MRoot->children.begin() : MRoot->children.end(),std::move(fresh));
    clean();
  }

  //----------

  static void takePanel(SMIE_LayoutNode* AFrom, const std::string& APanel) {
    size_t index = std::find(AFrom->panels.begin(),AFrom->panels.end(),APanel) - AFrom->panels.begin();
    AFrom->panels.erase(AFrom->panels.begin() + index);
    if ((AFrom->active > index) || (AFrom->active >= AFrom->panels.size())) if (AFrom->active > 0) AFrom->active--;
  }

  //----------

  // returns the new part

  SMIE_LayoutNode* splitNode(SMIE_LayoutNode* ATarget, bool AHorizontal, bool AFirst, const std::string& APanel) {
    SMIE_LayoutNode::Type type = AHorizontal ? SMIE_LayoutNode::SPLIT_H : SMIE_LayoutNode::SPLIT_V;
    SMIE_LayoutNode* parent = ATarget->parent;

    // if it isn't in a split of this kind already, it is replaced by one

    if (!parent || (parent->type != type)) {
      SMIE_LayoutPtr split(new SMIE_LayoutNode());
      split->type    = type;
      split->parent  = parent;
      split->is_rest = ATarget->is_rest;
      split->size    = ATarget->size;
      SMIE_LayoutPtr& place = parent ? parent->children[findChild(parent,ATarget)] : MRoot;
      SMIE_LayoutPtr target = std::move(place);
      target->is_rest = true;
      target->size    = 1.0;
      target->parent  = split.get();
      split->children.push_back(std::move(target));
      parent = split.get();
      place = std::move(split);
    }
    SMIE_LayoutPtr fresh = makeTabs({ APanel });
    ATarget->size *= 0.5;                           // half of the space each
    fresh->is_rest = ATarget->is_rest;
    fresh->size    = ATarget->size;
    fresh->parent  = parent;
    SMIE_LayoutNode* result = fresh.get();
    parent->children.insert(parent->children.begin() + findChild(parent,ATarget) + (AFirst ? 0 : 1),std::move(fresh));
    return result;
  }

  //----------

  static size_t findChild(SMIE_LayoutNode* AParent, SMIE_LayoutNode* AChild) {
    for (size_t i=0; i<AParent->children.size(); i++) if (AParent->children[i].get() == AChild) return i;
    return 0;
  }

  //----------

  // no empty tabs except the ones that are kept, no splits with less than two parts, and always something that takes the rest

  void clean() {
    if (!cleanNode(MRoot.get()) || getPanels().empty()) MRoot = makeTabs({});
    while (MRoot->children.size() == 1) {
      SMIE_LayoutPtr child = std::move(MRoot->children[0]);
      MRoot = std::move(child);
      MRoot->parent = nullptr;
    }
  }

  // returns false if it should be removed

  bool cleanNode(SMIE_LayoutNode* ANode) {
    if (ANode->type == SMIE_LayoutNode::TABS) {
      if (!ANode->panels.empty()) ANode->is_kept = false;
      return ANode->is_kept || !ANode->panels.empty();
    }
    for (size_t i=0; i<ANode->children.size(); ) {
      SMIE_LayoutPtr& child = ANode->children[i];
      if (!cleanNode(child.get())) { ANode->children.erase(ANode->children.begin() + i); continue; }
      if (child->children.size() == 1) {
        SMIE_LayoutPtr only = std::move(child->children[0]);
        only->is_rest = child->is_rest;
        only->size    = child->size;
        only->parent  = ANode;
        child = std::move(only);
      }
      i++;
    }
    if (ANode->children.empty()) return false;
    bool any_rest = false;
    for (SMIE_LayoutPtr& child : ANode->children) if (child->is_rest) any_rest = true;
    if (!any_rest) { ANode->children.back()->is_rest = true; ANode->children.back()->size = 1.0; }
    return true;
  }

};

//----------------------------------------------------------------------
#endif
