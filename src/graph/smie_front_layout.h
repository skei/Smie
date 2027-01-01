#ifndef smie_front_layout_included
#define smie_front_layout_included
//----------------------------------------------------------------------

/*
  the front of the plugin: what the one who uses it sees.

  where things are, is saved together with what they show: in the knobs and nodes of the graph. so
  when a knob is removed, or moves into a container, the front follows.
  a graph that hasn't got a front, gets one from arrange() each time it is needed
*/

#include <algorithm>
#include "front/smie_front_item.h"
#include "graph/smie_graph.h"

#define SMIE_PICTURE_ENDINGS ".png .jpg .jpeg"

//----------------------------------------------------------------------

struct SMIE_Front {
  float                       width   = 0.0f;
  float                       height  = 0.0f;
  std::vector<SMIE_FrontItem> items   = {};
  SMIE_Strings                pictures = {};    // the files. SMIE_FrontItem::picture is 0 for the first
  SMIE_Strings                themes  = {};     // the ones that boxes have. SMIE_FrontItem::theme is 1 for the first
};

// up to 8 knobs that belong together, for hosts and controllers with 8 knobs. empty places are -1

struct SMIE_KnobPage {
  std::string name      = "";
  int         knobs[8]  = { -1, -1, -1, -1, -1, -1, -1, -1 };
  bool operator == (const SMIE_KnobPage& AOther) const { return (name == AOther.name) && std::equal(knobs,knobs + 8,AOther.knobs); }
};

typedef std::vector<SMIE_KnobPage> SMIE_KnobPages;

//----------------------------------------------------------------------

class SMIE_FrontLayout {

private:

  struct Cell {               // a knob or a view, on its way to a place
    SMIE_FrontPlace*  place;
    float             w;
    float             h;
  };

  struct Block {
    std::string       name;   // the node or container it is about
    std::string       title;  // empty = no box
    std::vector<Cell> cells;
    float             w = 0.0f;
    float             h = 0.0f;
  };

public:

  // everything on the front, in the order it is drawn

  static SMIE_Front get(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary) {
    if (AGraph.front_width <= 0.0f) {
      SMIE_Graph copy = AGraph;
      arrange(&copy,ALibrary);
      return get(copy,ALibrary);
    }
    SMIE_Front front;
    front.width = AGraph.front_width;
    front.height = AGraph.front_height;
    for (size_t i=0; i<AGraph.front_pictures.size(); i++) {
      front.items.push_back(makeItem(SMIE_FRONT_PICTURE,AGraph.front_pictures[i].place,(int)i));
      front.items.back().picture = addPicture(&front,AGraph.front_pictures[i].file);
    }
    addTexts(&front,AGraph,true);
    int view = 0;
    for (const SMIE_Node& node : AGraph.nodes) {
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      if (!module || !module->hasView()) continue;
      SMIE_FrontItem item = makeItem(SMIE_FRONT_VIEW,node.front,view++);
      item.text = node.name;
      if (module->hasMouse()) item.face = "mouse";
      int pin = module->findDrawnPin();
      for (size_t i=0; (pin >= 0) && (i<AGraph.knobs.size()); i++) {
        if ((AGraph.knobs[i].node == node.name) && (AGraph.knobs[i].pin == module->inputs[pin].name)) item.knob = (int)i;
      }
      if (node.front.used) front.items.push_back(item);
    }
    for (size_t i=0; i<AGraph.knobs.size(); i++) {
      const SMIE_Knob& knob = AGraph.knobs[i];
      const SMIE_Pin* pin = findPin(AGraph,ALibrary,knob);
      if (!knob.front.used || !pin) continue;
      SMIE_FrontItem item = makeItem(SMIE_FRONT_KNOB,knob.front,(int)i);
      item.text = knob.title;
      item.knob = (int)i;
      item.face = getFace(knob,*pin);
      if (!knob.picture.empty()) item.picture = addPicture(&front,knob.picture);
      item.frames = knob.frames;
      item.bare = knob.bare;
      front.items.push_back(item);
    }
    addTexts(&front,AGraph,false);
    if (AGraph.front_presets.used && !AGraph.presets.empty()) front.items.push_back(makeItem(SMIE_FRONT_PRESETS,AGraph.front_presets,0));
    sortAreas(&front.items);
    addThemes(&front,AGraph);
    return front;
  }

  //----------

  // the box with this number, or nullptr

  static const SMIE_FrontItem* findOwner(const std::vector<SMIE_FrontItem>& AItems, int AArea) {
    if (AArea > 0) for (const SMIE_FrontItem& item : AItems) if (item.owns == AArea) return &item;
    return nullptr;
  }

  // is it in the box? the middle of it must be, or the middle of what it is in, on the same page.
  // APage: if the box has pages, it gets the one it is on

  static bool isInBox(const std::vector<SMIE_FrontItem>& AItems, const SMIE_FrontItem& ABox, const SMIE_FrontItem& AItem, int* APage=nullptr) {
    const SMIE_FrontItem* item = &AItem;
    while (item) {
      if ((item->kind == ABox.kind) && (item->index == ABox.index)) return false;           // itself
      if ((ABox.owns > 0) && (item->area == ABox.owns)) { if (APage) *APage = item->page; return true; }
      if ((ABox.owns <= 0) && (item->area == ABox.area) && (item->page == ABox.page)) {
        float x = item->x + item->w * 0.5f, y = item->y + item->h * 0.5f;
        if ((x > ABox.x) && (y > ABox.y) && (x < ABox.x + ABox.w) && (y < ABox.y + ABox.h) && (ABox.w * ABox.h > item->w * item->h)) return true;
      }
      item = findOwner(AItems,item->area);
    }
    return false;
  }

  //----------

  // the boxes on the front, as pages of knobs. small ones share a page, and large ones get more than one

  static SMIE_KnobPages getPages(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary) {
    struct Group { std::string name; float size; std::vector<SMIE_FrontItem> knobs; int box; int page; };       // each page is one
    SMIE_Front front = get(AGraph,ALibrary);
    std::vector<Group> groups;
    std::vector<SMIE_FrontItem> boxes, knobs;
    std::vector<bool> is_used(AGraph.knobs.size(),false);
    for (const SMIE_FrontItem& item : front.items) {
      if (item.kind == SMIE_FRONT_BOX) {
        boxes.push_back(item);
        if (item.tabs.empty()) groups.push_back({ item.text, item.w * item.h, {}, (int)boxes.size() - 1, 0 });
        for (size_t i=0; i<item.tabs.size(); i++) groups.push_back({ item.tabs[i], item.w * item.h, {}, (int)boxes.size() - 1, (int)i });
      }
      else if ((item.knob >= 0) && !is_used[item.knob]) { knobs.push_back(item); is_used[item.knob] = true; }
    }
    Group others = { "Knobs", 0.0f, {}, -1, 0 };
    for (const SMIE_FrontItem& knob : knobs) {
      Group* inside = &others;                                      // the smallest box around it
      for (Group& group : groups) {
        int page = 0;
        if (!isInBox(front.items,boxes[group.box],knob,&page) || (page != group.page)) continue;
        if ((inside == &others) || (group.size < inside->size)) inside = &group;
      }
      inside->knobs.push_back(knob);
    }
    for (size_t i=0; i<AGraph.knobs.size(); i++) {                  // not on the front, but the host has them
      SMIE_FrontItem item;
      item.knob = (int)i;
      item.y = front.height + 1000.0f;
      item.x = (float)i;
      if (!is_used[i] && findPin(AGraph,ALibrary,AGraph.knobs[i])) others.knobs.push_back(item);
    }
    groups.push_back(others);
    SMIE_KnobPages pages;
    int used = 8;
    for (Group& group : groups) {
      int count = group.knobs.size();
      std::string name = group.name.empty() ? "Knobs" : group.name;
      std::vector<SMIE_FrontItem>* all = &group.knobs;              // row by row, like reading. index is the number of the row
      std::stable_sort(all->begin(),all->end(),[](const SMIE_FrontItem& A, const SMIE_FrontItem& B) { return A.y < B.y; });
      float row = 0.0f;
      for (int i=0; i<count; i++) {
        bool is_new = (i > 0) && ((*all)[i].y - row > 20.0f);
        if ((i == 0) || is_new) row = (*all)[i].y;
        (*all)[i].index = (i > 0) ? (*all)[i-1].index + (is_new ? 1 : 0) : 0;
      }
      std::stable_sort(all->begin(),all->end(),[](const SMIE_FrontItem& A, const SMIE_FrontItem& B) { return (A.index != B.index) ? (A.index < B.index) : (A.x < B.x); });
      if ((count > 0) && (used + count <= 8)) pages.back().name += ", " + name;
      for (int i=0; i<count; i++) {
        if ((i == 0) ? (used + count > 8) : (used == 8)) {
          pages.push_back({});
          pages.back().name = name + ((i > 0) ? " " + std::to_string(i / 8 + 1) : "");
          used = 0;
        }
        pages.back().knobs[used++] = group.knobs[i].knob;
      }
    }
    return pages;
  }

  //----------

  // how a knob looks: chosen for the front, or the same as in the graph

  static std::string getFace(const SMIE_Knob& AKnob, const SMIE_Pin& APin) {
    std::string face = AKnob.face.empty() ? APin.face : AKnob.face;
    return ((face == "none") || (face == "gfx")) ? "knob" : face;
  }

  static const SMIE_Strings& getFaces() {
    static const SMIE_Strings faces = { "knob", "slider", "number", "switch", "button", "list", "order" };
    return faces;
  }

  // it gets the size that kind wants, unless someone has chosen another size

  static void setFace(SMIE_Graph* AGraph, const SMIE_Library& ALibrary, size_t AKnob, const std::string& AFace) {
    const SMIE_Pin* pin = (AKnob < AGraph->knobs.size()) ? findPin(*AGraph,ALibrary,AGraph->knobs[AKnob]) : nullptr;
    if (!pin) return;
    if (AGraph->front_width <= 0.0f) arrange(AGraph,ALibrary);
    SMIE_Knob* knob = &AGraph->knobs[AKnob];
    float w = 0.0f, h = 0.0f;
    getSize(getFace(*knob,*pin),&w,&h);
    knob->face = AFace;
    if ((knob->front.w == w) && (knob->front.h == h)) getSize(AFace,&knob->front.w,&knob->front.h);
  }

  static const SMIE_Pin* findPin(const SMIE_Graph& AGraph, const SMIE_Library& ALibrary, const SMIE_Knob& AKnob) {
    int node = AGraph.findNode(AKnob.node);
    const SMIE_Module* module = (node >= 0) ? SMIE_Graph::findModule(ALibrary,AGraph.nodes[node]) : nullptr;
    int pin = module ? SMIE_Module::findPin(module->inputs,AKnob.pin) : -1;
    return (pin >= 0) ? &module->inputs[pin] : nullptr;
  }

  // how much room it wants

  static void getSize(const std::string& AFace, float* AWidth, float* AHeight) {
    *AWidth = 70.0f;
    *AHeight = 90.0f;
    if (AFace == "slider") { *AWidth = 140.0f; *AHeight = 50.0f; }
    if (AFace == "number") { *AWidth = 80.0f; *AHeight = 50.0f; }
    if (AFace == "list") { *AWidth = 110.0f; *AHeight = 50.0f; }
    if (AFace == "order") { *AWidth = 280.0f; *AHeight = 50.0f; }
    if ((AFace == "switch") || (AFace == "button")) *AHeight = 50.0f;
  }

  //----------

  // a new front with everything on it. what is in a container, or belongs to the same module, gets a box

  static void arrange(SMIE_Graph* AGraph, const SMIE_Library& ALibrary) {
    std::vector<Block> pictures, groups;
    Block singles;
    clear(AGraph);
    for (SMIE_Node& node : AGraph->nodes) {
      const SMIE_Module* module = SMIE_Graph::findModule(ALibrary,node);
      if (!module || !module->hasView()) continue;
      if (module->is_new_picture && !node.picture_asked) continue;  // so the front of an older graph looks as it did
      std::string name = getGroup(*AGraph,node);
      if (name == node.name) pictures.push_back({});
      Block* block = (name == node.name) ? &pictures.back() : findBlock(&groups,name);
      block->cells.push_back({ &node.front, module->width, module->height });
    }
    for (SMIE_Knob& knob : AGraph->knobs) {
      const SMIE_Pin* pin = findPin(*AGraph,ALibrary,knob);
      if (!pin || (pin->face == "gfx")) continue;                 // that one is in the picture
      Cell cell = { &knob.front, 0.0f, 0.0f };
      getSize(getFace(knob,*pin),&cell.w,&cell.h);
      findBlock(&groups,getGroup(*AGraph,AGraph->nodes[AGraph->findNode(knob.node)]))->cells.push_back(cell);
    }
    std::vector<Block> blocks = pictures;
    for (const Block& block : groups) {
      bool is_single = (block.cells.size() == 1) && !AGraph->nodes[AGraph->findNode(block.name)].isContainer();
      if (is_single) singles.cells.push_back(block.cells[0]);
      else blocks.push_back(block);
    }
    if (!singles.cells.empty()) blocks.push_back(singles);
    place(AGraph,&blocks);
  }

  // nothing on it

  static void clear(SMIE_Graph* AGraph) {
    for (SMIE_Node& node : AGraph->nodes) node.front.used = false;
    for (SMIE_Knob& knob : AGraph->knobs) knob.front.used = false;
    AGraph->front_texts.clear();
    AGraph->front_pictures.clear();
    AGraph->front_presets.used = false;
    AGraph->front_width = 0.0f;
    AGraph->front_height = 0.0f;
  }

//------------------------------
private:
//------------------------------

  static SMIE_FrontItem makeItem(int AKind, const SMIE_FrontPlace& APlace, int AIndex) {
    SMIE_FrontItem item;
    item.kind = AKind;
    item.x = APlace.x;
    item.y = APlace.y;
    item.w = APlace.w;
    item.h = APlace.h;
    item.index = AIndex;
    item.area = APlace.area;
    item.page = APlace.page;
    return item;
  }

  // what holds something must be before what is in it. a number that doesn't exist, or goes in circles, is no box

  static void sortAreas(std::vector<SMIE_FrontItem>* AItems) {
    bool has_areas = false;
    for (const SMIE_FrontItem& item : *AItems) if ((item.area > 0) || (item.owns > 0)) has_areas = true;
    if (!has_areas) return;
    std::vector<std::pair<int,size_t>> order;
    for (SMIE_FrontItem& item : *AItems) {
      int depth = 0;
      const SMIE_FrontItem* now = &item;
      while (now && (now->area > 0) && (depth <= 20)) { now = findOwner(*AItems,now->area); depth++; }
      if (!now || (depth > 20)) { item.area = 0; item.page = 0; depth = 0; }
      const SMIE_FrontItem* owner = findOwner(*AItems,item.area);
      if (owner) item.page = std::max(0,std::min(item.page,(int)owner->tabs.size() - 1));
      order.push_back({ depth, (size_t)(&item - &(*AItems)[0]) });
    }
    std::stable_sort(order.begin(),order.end(),[](const std::pair<int,size_t>& A, const std::pair<int,size_t>& B) { return A.first < B.first; });
    std::vector<SMIE_FrontItem> sorted;
    for (const auto& item : order) sorted.push_back((*AItems)[item.second]);
    *AItems = sorted;
  }

  // each file only once. returns which one it is

  static int addPicture(SMIE_Front* AFront, const std::string& AFile) {
    size_t index = std::find(AFront->pictures.begin(),AFront->pictures.end(),AFile) - AFront->pictures.begin();
    if (index == AFront->pictures.size()) AFront->pictures.push_back(AFile);
    return (int)index;
  }

  static void addTexts(SMIE_Front* AFront, const SMIE_Graph& AGraph, bool ABoxes) {
    for (size_t i=0; i<AGraph.front_texts.size(); i++) {
      const SMIE_FrontText& text = AGraph.front_texts[i];
      if (text.is_box != ABoxes) continue;
      SMIE_FrontItem item = makeItem(ABoxes ? SMIE_FRONT_BOX : SMIE_FRONT_TEXT,text.place,(int)i);
      item.text = text.text;
      item.size = text.size;
      item.owns = ABoxes ? text.owns : 0;
      if (ABoxes && (text.owns > 0)) item.tabs = text.tabs;
      AFront->items.push_back(item);
    }
  }

  //----------

  // everything has the colors of the smallest box around it that has a theme. it is in the box if the middle of it is

  static void addThemes(SMIE_Front* AFront, const SMIE_Graph& AGraph) {
    AFront->themes = AGraph.getBoxThemes();
    if (AFront->themes.empty()) return;
    for (SMIE_FrontItem& item : AFront->items) {
      float smallest = 0.0f;
      for (const SMIE_FrontItem& box : AFront->items) {
        if (box.kind != SMIE_FRONT_BOX) continue;
        const std::string& theme = AGraph.front_texts[box.index].theme;
        float size = box.w * box.h;
        bool is_inside = isInBox(AFront->items,box,item);
        if (theme.empty() || ((&box != &item) && !is_inside) || ((item.theme > 0) && (size >= smallest))) continue;
        item.theme = (int)(std::find(AFront->themes.begin(),AFront->themes.end(),theme) - AFront->themes.begin()) + 1;
        smallest = size;
      }
    }
  }

  //----------

  // the outermost container, or the node itself

  static std::string getGroup(const SMIE_Graph& AGraph, const SMIE_Node& ANode) {
    std::string name = ANode.name;
    std::string parent = ANode.parent;
    for (size_t i=0; !parent.empty() && (i<=AGraph.nodes.size()); i++) {
      name = parent;
      parent = AGraph.nodes[AGraph.findNode(parent)].parent;
    }
    return name;
  }

  // only makes a new one if it is needed

  static Block* findBlock(std::vector<Block>* ABlocks, const std::string& AName) {
    for (Block& block : *ABlocks) if (block.name == AName) return &block;
    Block block;
    block.name = AName;
    block.title = makeTitle(AName);
    ABlocks->push_back(block);
    return &ABlocks->back();
  }

  // "low_filter2" -> "Low filter 2"

  static std::string makeTitle(const std::string& AName) {
    std::string result;
    for (char c : AName) {
      if (c == '_') c = ' ';
      if (SMIE_IsDigit(c) && !result.empty() && !SMIE_IsDigit(result.back()) && (result.back() != ' ')) result += ' ';
      result += c;
    }
    if ((result[0] >= 'a') && (result[0] <= 'z')) result[0] += 'A' - 'a';
    if ((result.size() > 2) && (result.compare(result.size() - 2,2," 1") == 0)) result.resize(result.size() - 2);
    return result;
  }

  //----------

  static int countRows(const Block& ABlock, float AWidth, float* AUsed=nullptr) {
    int rows = 0;
    float width = 0.0f;
    for (const Cell& cell : ABlock.cells) {
      if ((rows == 0) || (width + cell.w > AWidth)) { rows++; width = 0.0f; }
      width += cell.w;
      if (AUsed) *AUsed = std::max(*AUsed,width);
    }
    return rows;
  }

  // in rows inside the block. returns the height. six knobs are three and three, and not five and a lonely one

  static float placeCells(Block* ABlock, float AWidth, bool ASet, float AX, float AY, float* AUsed) {
    const float all = AWidth;
    float y = 0.0f;
    *AUsed = 0.0f;
    const int rows = countRows(*ABlock,AWidth,AUsed);
    while ((rows > 1) && (rows < (int)ABlock->cells.size()) && (countRows(*ABlock,AWidth - 10.0f) == rows)) AWidth -= 10.0f;
    for (size_t i=0; i<ABlock->cells.size(); ) {
      float width = 0.0f;
      float height = 0.0f;
      size_t end = i;
      while ((end < ABlock->cells.size()) && ((end == i) || (width + ABlock->cells[end].w <= AWidth))) {
        width += ABlock->cells[end].w;
        height = std::max(height,ABlock->cells[end].h);
        end++;
      }
      float x = roundf((all - width) * 0.5f);
      for (; i<end; i++) {
        const Cell& cell = ABlock->cells[i];
        if (ASet) *cell.place = { true, AX + x, AY + y + roundf((height - cell.h) * 0.5f), cell.w, cell.h };
        x += cell.w;
      }
      y += height;
    }
    return y;
  }

  //----------

  static void place(SMIE_Graph* AGraph, std::vector<Block>* ABlocks) {
    const float gap = 10.0f;
    const float title = 22.0f;                // above what is in a box
    float area = 0.0f;
    for (Block& block : *ABlocks) {
      block.h = placeCells(&block,360.0f,false,0.0f,0.0f,&block.w);
      block.w += 10.0f;
      block.h += block.title.empty() ? 0.0f : title + 6.0f;
      area += (block.w + gap) * (block.h + gap);
    }
    float most = std::max(300.0f,sqrtf(area * 1.9f));
    float right = 240.0f;
    float y = 46.0f;
    std::vector<size_t> rows;                 // where each one begins
    float x = 0.0f;
    for (size_t i=0; i<ABlocks->size(); i++) {
      if (rows.empty() || (x + (*ABlocks)[i].w > most)) {
        rows.push_back(i);
        x = 0.0f;
      }
      x += (*ABlocks)[i].w + gap;
      right = std::max(right,x - gap);
    }
    for (size_t row=0; row<rows.size(); row++) {
      size_t end = (row + 1 < rows.size()) ? rows[row + 1] : ABlocks->size();
      float height = 0.0f;
      float used = -gap;
      for (size_t i=rows[row]; i<end; i++) {
        height = std::max(height,(*ABlocks)[i].h);
        used += (*ABlocks)[i].w + gap;
      }
      float more = floorf((right - used) / (float)(end - rows[row]));     // all rows are equally wide
      x = gap;
      for (size_t i=rows[row]; i<end; i++) {
        Block* block = &(*ABlocks)[i];
        float width = (i + 1 == end) ? gap + right - x : block->w + more;
        float top = block->title.empty() ? 0.0f : title;
        float dummy;
        if (!block->title.empty()) AGraph->front_texts.push_back({ true, block->title, { true, x, y, width, height }, 12.0f, "" });
        float room = height - top - ((top > 0.0f) ? 6.0f : 0.0f);
        float needed = block->h - top - ((top > 0.0f) ? 6.0f : 0.0f);
        placeCells(block,width - 10.0f,true,x + 5.0f,y + top + roundf((room - needed) * 0.5f),&dummy);
        x += width + gap;
      }
      y += height + gap;
    }
    AGraph->front_width = right + gap * 2.0f;
    AGraph->front_height = std::max(y,80.0f);
    float presets = 0.0f;                     // at the right end of the title
    if (!AGraph->presets.empty()) {
      presets = std::min(180.0f,floorf(right * 0.5f));
      AGraph->front_presets = { true, gap + right - presets, 12.0f, presets, 22.0f };
      presets += gap;
    }
    AGraph->front_texts.push_back({ false, AGraph->info.name, { true, gap, 10.0f, right - presets, 26.0f }, 20.0f, "" });
  }

};

//----------------------------------------------------------------------
#endif
