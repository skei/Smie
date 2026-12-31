#ifndef smie_ext_graph_included
#define smie_ext_graph_included
//----------------------------------------------------------------------

/*
  extension "graph": the graph, the list of modules, and the inspector.

  in the graph, inputs are on top of a module, outputs below. signals are solid, params are dashed

  drag from pin to pin      connect
  drag from an input        move the wire, or drop it anywhere to remove it
  drop a new wire anywhere  suggests modules that fit
  drag a module             move it, and the others that are selected. one without wires can be let go on a wire
  drag from the list        a new module. on another one it takes its place, on a wire it goes in between, on a pin
                            it is connected. see graph/smie_drop.h
  click with shift          select several
  drag the background       select what is inside. with shift: also keep the others
  drag with right or middle scroll
  wheel                     zoom
  right-click               menu, and new modules
  double-click background   show everything
  a module as an icon       rest the mouse on it, and it opens as long as the mouse is there. a wire can be let go on it
  double-click container    open it. the names above the graph go back out

  inside a container there are two more boxes, 'in' and 'out', with the pins it has on the outside.
  drag a wire to the box itself to make a new pin
*/

#include "app/smie_panel.h"
#include "front/smie_front.h"
#include "extensions/smie_ext_browser.h"
#include "extensions/smie_ext_pictures.h"
#include "extensions/smie_ext_sounds.h"

#define SMIE_MIN_ZOOM  0.2
#define SMIE_MAX_ZOOM  3.0

//----------------------------------------------------------------------

//----------------------------------------------------------------------

inline std::string SMIE_GetGroupTitle(const std::string& AGroup) { return AGroup.empty() ? "other modules" : AGroup; }

class SMIE_GraphPanel
: public SMIE_ValuePanel {

private:

  struct PinBox {
    std::string   name;
    bool          is_input;
    SMIE_PinType  type;
    SAT_Rect      rect;         // the part with the name, in pixels
    SAT_Point     point;        // where the wire goes
  };

  struct FaceBox {
    std::string   meter;        // the variable, or empty. then it is a param
    bool          is_view = false;    // a picture. pin is the param that is turned in it, if there is one
    bool          is_wired = false;           // something else decides the value
    SMIE_Pin      pin;
    SAT_Rect      rect;
  };

  struct NodeBox {
    std::string         name;
    SAT_Rect            rect;
    std::vector<PinBox> pins;
    std::vector<FaceBox> faces;
    bool                is_voice = false;     // runs once for each note
    double              height   = 0.0;       // in units, when it is large
    bool                is_icon  = false;     // small, and not opened. the wires go to the middle of it
    int                 edge     = 0;         // 1 = 'in', 2 = 'out' of the container we are inside. then name is the container
  };

  enum Action { NOTHING, SCROLL, MOVE_NODE, DRAG_WIRE, SELECT, SCROLL_BAR };

  std::vector<NodeBox>  MBoxes      = {};     // where everything was drawn last time
  double                MZoom       = 1.0;
  SAT_Point             MOffset     = {0,0};  // in units
  Action                MAction     = NOTHING;
  uint32_t              MButton     = 0;
  SAT_Point             MStart      = {0,0};  // where the button was pressed
  bool                  MHasMoved   = false;
  SAT_Point             MMoveRest   = {0,0};  // nodes are moved in whole units. this is what is left
  std::string           MClickNode  = "";     // select only this one, if it isn't moved
  SMIE_Strings          MKeep       = {};     // selected before we started to drag a box
  std::string           MWireNode   = "";     // where the wire being dragged is fixed
  std::string           MWirePin    = "";
  bool                  MWireFromInput = false;
  bool                  MWireIsOld  = false;  // it was connected to MOldWire
  SMIE_Wire             MOldWire    = {};
  std::string           MPushNode   = "";     // the button being held
  std::string       MPictureNode  = "";       // the module that has the mouse in its picture, or empty
  SAT_Rect          MPictureRect  = {};
  SMIE_PictureMouse MPicture      = {};
  SMIE_PictureDrawing MPictureDrawing = {};
  uint32_t          MWindow       = 0;        // see SMIE_App::window
  SMIE_Pin              MPushPin    = {};
  std::vector<float>    MMeters     = {};     // how they were drawn last time
  SAT_Rect              MBars[2]    = {};     // the scroll bars, at the bottom and at the right. no size: everything can be seen
  double                MBarSpeed[2] = {0,0}; // how much the graph moves for each pixel
  int                   MBar        = 0;      // the one being dragged
  bool                  MEdgeReady  = false;  // a drag that starts at the edge doesn't scroll before the mouse has been away from it
  SMIE_DropPlace        MDropPlace  = {};     // what is under a module on its way in. it is lit up
  SMIE_DropPlace        MDropNext   = {};     // it was let go, see finishDrop
  SMIE_Document::SMIE_DropKind MDropKind = SMIE_Document::DROP_MODULE;
  std::string           MDropName   = "";
  SAT_Point             MDropMouse  = {0,0};
  std::string           MDropWhat   = "";     // the module, and MDropPlace, MDropResult and MDropAfter are for this one
  uint32_t              MDropRevision = 0;
  SMIE_DropResult       MDropResult = {};
  SMIE_Graph            MDropAfter  = {};     // how the graph would be
  std::string           MOpenIcon   = "";     // a small module that is large, as long as the mouse is on it
  std::string           MIconWait   = "";     // the one that the mouse rests on, and since when
  double                MIconTime   = 0.0;
  double                MEdgeTime   = 0.0;    // when it was scrolled last time. 0 = it isn't at the edge

public:

  SMIE_GraphPanel(SMIE_App* AApp)
  : SMIE_ValuePanel(AApp) {
  }

//------------------------------
public: // drawing
//------------------------------

  void draw() override {
    if (MApp->window != MWindow) MPictureDrawing.forget();
    MWindow = MApp->window;
    MPictureDrawing.begin(MPainter);
    fill(getRect(),SMIE_ColorBack);
    MMeters.clear();
    MWatched.clear();
    SAT_Rect rect = getRect();
    if (MDocument->show_all) showAll();
    if (!MDocument->show_node.empty()) centerNode();
    MDocument->center_x = (rect.w * 0.5) / Z() - MOffset.x;
    MDocument->center_y = (rect.h * 0.4) / Z() - MOffset.y;
    layout();
    if (scrollAtEdge()) layout();
    finishSmall();
    finishDrop();
    findDrop();
    if (openIcon()) layout();
    for (const SMIE_Wire& wire : MDocument->graph.wires) {
      if (MDocument->graph.getScope(wire) != MDocument->scope) continue;
      if ((MAction == DRAG_WIRE) && MWireIsOld && (wire.to_node == MOldWire.to_node) && (wire.to_pin == MOldWire.to_pin)) continue;
      drawWire(wire);
    }
    for (const NodeBox& box : MBoxes) {
      if (box.edge) drawEdge(box);
      else drawNode(box);
    }
    if (MAction == DRAG_WIRE) {
      const PinBox* pin = findPin(MWireNode,MWirePin,MWireFromInput);
      if (pin) {
        if (MWireFromInput) drawCurve(MMouse,pin->point,pin->type,true);
        else drawCurve(pin->point,MMouse,pin->type,true);
        std::string node, name;
        const NodeBox* over = nullptr;
        const PinBox* over_pin = nullptr;
        if (!findMousePin(&over,&over_pin) && findIconPin(&node,&name)) {
          frame(findBox(node)->rect,SMIE_ColorSignal,3.0 * Z(),4.0 * Z());
          MApp->hint = "Let go to connect it to " + node + "." + name + ", or wait, and choose another pin";
        }
      }
    }
    if ((MAction == SELECT) && MHasMoved) {
      SAT_Color color = SMIE_ColorParam;
      color.a = 0.15;
      fill(getBox(),color);
      frame(getBox(),SMIE_ColorParam,S(1));
    }
    drawDrop();
    drawBars();
    if (!MDocument->scope.empty()) drawPath();
    else if (MBoxes.empty()) drawText(rect,"drag modules here, or right-click",SMIE_ColorDim,0);
  }

  //----------

  bool isMoving() override {
    if (isAtEdge() || !MOpenIcon.empty() || !MIconWait.empty()) return true;
    const NodeBox* icon = findMouseNode();
    if (icon && icon->is_icon) return true;               // it opens soon
    size_t index = 0;
    for (const NodeBox& box : MBoxes) {
      for (const FaceBox& face : box.faces) {
        if (face.is_view) return true;
        if (face.meter.empty()) continue;
        if ((index >= MMeters.size()) || (fabsf(MDocument->getMeter(box.name,face.meter) - MMeters[index]) > 0.004f)) return true;
        index++;
      }
    }
    return SMIE_ValuePanel::isMoving();
  }

//------------------------------
private:
//------------------------------

  double Z() { return MZoom * MApp->scale; }

  //----------

  // while something is dragged to the edge, or out of the panel, the graph scrolls. how far into the zone the mouse is, on each axis

  SAT_Point getEdge() const {
    SAT_Rect rect = getRect();
    double zone = S(20);
    SAT_Point result = SAT_Point(0,0);
    if (MMouse.x < rect.x + zone) result.x = MMouse.x - (rect.x + zone);
    if (MMouse.x > rect.x + rect.w - zone) result.x = MMouse.x - (rect.x + rect.w - zone);
    if (MMouse.y < rect.y + zone) result.y = MMouse.y - (rect.y + zone);
    if (MMouse.y > rect.y + rect.h - zone) result.y = MMouse.y - (rect.y + rect.h - zone);
    return result;
  }

  bool isAtEdge() const {
    if (!MHasMoved || !MEdgeReady || ((MAction != MOVE_NODE) && (MAction != DRAG_WIRE) && (MAction != SELECT))) return false;
    SAT_Point edge = getEdge();
    return (edge.x != 0.0) || (edge.y != 0.0);
  }

  // pixels in a second. faster further out

  double getEdgeSpeed(double AEdge) const {
    if (AEdge == 0.0) return 0.0;
    double speed = fmin(S(60) + fabs(AEdge) * 10.0,S(2000));
    return (AEdge < 0.0) ? -speed : speed;
  }

  // called for each picture. true if it has moved

  bool scrollAtEdge() {
    if (!isAtEdge()) { MEdgeTime = 0.0; return false; }
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    double time = (MEdgeTime > 0.0) ? fmin(now - MEdgeTime,0.1) : 0.0;
    MEdgeTime = now;
    SAT_Point edge = getEdge();
    double dx = getEdgeSpeed(edge.x) * time;
    double dy = getEdgeSpeed(edge.y) * time;
    if (MAction != MOVE_NODE) {               // no further than to the last module
      SAT_Rect rect = getRect();
      double left = 0, right = 0, up = 0, down = 0;
      for (const NodeBox& box : MBoxes) {
        left  = fmax(left,rect.x + S(40) - box.rect.x);
        up    = fmax(up,rect.y + S(40) - box.rect.y);
        right = fmax(right,box.rect.x + box.rect.w - rect.x - rect.w + S(40));
        down  = fmax(down,box.rect.y + box.rect.h - rect.y - rect.h + S(40));
      }
      dx = fmin(fmax(dx,-left),right);
      dy = fmin(fmax(dy,-up),down);
    }
    if ((dx == 0.0) && (dy == 0.0)) return false;
    MOffset.x -= dx / Z();
    MOffset.y -= dy / Z();
    MStart.x -= dx;
    MStart.y -= dy;
    if (MAction == MOVE_NODE) moveNodes(dx / Z(),dy / Z());
    if (MAction == SELECT) { layout(); selectInBox(); }
    return true;
  }

  // in units

  void moveNodes(double AMoveX, double AMoveY) {
    MMoveRest.x += AMoveX;
    MMoveRest.y += AMoveY;
    double dx = round(MMoveRest.x);
    double dy = round(MMoveRest.y);
    MMoveRest.x -= dx;
    MMoveRest.y -= dy;
    for (SMIE_Node& node : MDocument->graph.nodes) {
      if (!MDocument->isSelected(node.name)) continue;
      node.xpos += dx;
      node.ypos += dy;
    }
  }

  void selectInBox() {
    SAT_Rect box = getBox();
    MDocument->selection = MKeep;
    for (const NodeBox& node : MBoxes) {
      SAT_Rect r = node.rect;
      bool inside = !node.edge && (r.x < box.x + box.w) && (r.x + r.w > box.x) && (r.y < box.y + box.h) && (r.y + r.h > box.y);
      if (inside && !MDocument->isSelected(node.name)) MDocument->selection.push_back(node.name);
    }
    MDocument->revision++;
  }

  //----------

  // not larger than 1:1

  void showAll() {
    MDocument->show_all = false;
    MZoom = 1.0;
    MOffset = SAT_Point(0,0);
    layout();
    if (MBoxes.empty()) return;
    SAT_Rect panel = getRect();
    double x1 = MBoxes[0].rect.x, y1 = MBoxes[0].rect.y, x2 = x1, y2 = y1;
    for (const NodeBox& box : MBoxes) {
      x1 = fmin(x1,box.rect.x);
      y1 = fmin(y1,box.rect.y);
      x2 = fmax(x2,box.rect.x + box.rect.w);
      y2 = fmax(y2,box.rect.y + box.rect.h);
    }
    double scale = MApp->scale;
    double margin = 30.0 * scale;
    double zoom = fmin(1.0,fmin((panel.w - margin * 2.0) / (x2 - x1),(panel.h - margin * 2.0) / (y2 - y1)));
    if (zoom < SMIE_MIN_ZOOM) zoom = SMIE_MIN_ZOOM;
    MZoom = zoom;
    MOffset.x = (panel.w * 0.5) / Z() - ((x1 + x2) * 0.5 - panel.x) / scale;
    MOffset.y = (panel.h * 0.5) / Z() - ((y1 + y2) * 0.5 - panel.y) / scale;
  }

  //----------

  // the zoom stays

  void centerNode() {
    int node = MDocument->graph.findNode(MDocument->show_node);
    MDocument->show_node = "";
    if (node < 0) return;
    SAT_Rect rect = getRect();
    MOffset.x = rect.w * 0.5 / Z() - MDocument->graph.nodes[node].xpos - 50.0;
    MOffset.y = rect.h * 0.5 / Z() - MDocument->graph.nodes[node].ypos - 25.0;
  }

  //----------

  // they show how much there is outside, and can be dragged

  void drawBars() {
    MBars[0] = MBars[1] = SAT_Rect(0,0,0,0);
    if (MBoxes.empty()) return;
    SAT_Rect rect = getRect();
    double x1 = 1e9, y1 = 1e9, x2 = -1e9, y2 = -1e9;
    for (const NodeBox& box : MBoxes) {
      x1 = fmin(x1,box.rect.x);
      y1 = fmin(y1,box.rect.y);
      x2 = fmax(x2,box.rect.x + box.rect.w);
      y2 = fmax(y2,box.rect.y + box.rect.h);
    }
    double size = S(6), edge = S(2);
    bool is_x = (x1 < rect.x - 1.0) || (x2 > rect.x + rect.w + 1.0);
    bool is_y = (y1 < rect.y - 1.0) || (y2 > rect.y + rect.h + 1.0);
    if (is_x) {
      double from = fmin(x1,rect.x), all = fmax(x2,rect.x + rect.w) - from, track = rect.w - S(12);
      double length = fmax(track * rect.w / all,S(24));
      MBarSpeed[0] = (track > length) ? (all - rect.w) / (track - length) : 0.0;
      MBars[0] = SAT_Rect(rect.x + edge + (track - length) * (rect.x - from) / (all - rect.w),rect.y + rect.h - size - edge,length,size);
    }
    if (is_y) {
      double from = fmin(y1,rect.y), all = fmax(y2,rect.y + rect.h) - from, track = rect.h - S(12);
      double length = fmax(track * rect.h / all,S(24));
      MBarSpeed[1] = (track > length) ? (all - rect.h) / (track - length) : 0.0;
      MBars[1] = SAT_Rect(rect.x + rect.w - size - edge,rect.y + edge + (track - length) * (rect.y - from) / (all - rect.h),size,length);
    }
    for (int i=0; i<2; i++) {
      if (MBars[i].w <= 0.0) continue;
      bool bright = isOnBar(i) || ((MAction == SCROLL_BAR) && (MBar == i));
      fill(MBars[i],bright ? SMIE_ColorDim : SMIE_ColorLine,S(3));
    }
  }

  // easier to hit than it looks

  bool isOnBar(int AIndex) const {
    SAT_Rect bar = MBars[AIndex];
    return (bar.w > 0.0) && isHover(SAT_Rect(bar.x - S(3),bar.y - S(3),bar.w + S(6),bar.h + S(6)));
  }

  //----------

  // finds the place for everything in the container that is open

  void layout() {
    static const SMIE_Pins none = {};
    MBoxes.clear();
    SAT_Rect panel = getRect();
    double z = Z();
    const std::vector<SMIE_Node>& nodes = MDocument->graph.nodes;
    std::vector<bool> voices = MDocument->graph.findShownVoices(MDocument->library);
    double x1 = 1e9, y1 = 1e9, y2 = -1e9;
    for (size_t i=0; i<nodes.size(); i++) {
      if (nodes[i].parent != MDocument->scope) continue;
      const SMIE_Module* module = MDocument->findModule(nodes[i]);
      NodeBox box;
      box.name = nodes[i].name;
      box.is_voice = voices[i];
      box.rect.x = panel.x + (nodes[i].xpos + MOffset.x) * z;
      box.rect.y = panel.y + (nodes[i].ypos + MOffset.y) * z;
      layoutBox(&box,box.name,module ? module->inputs : none,module ? module->outputs : none,module,nodes[i].show ? (nodes[i].show_main ? 1 : 2) : 0,MDocument->showsPicture(nodes[i]));
      box.height = box.rect.h / z;
      if (nodes[i].is_small) makeIcon(&box,box.name == MOpenIcon);
      x1 = fmin(x1,box.rect.x);
      y1 = fmin(y1,box.rect.y);
      y2 = fmax(y2,box.rect.y + box.rect.h);
      MBoxes.push_back(box);
    }
    for (size_t i=0; i + 1 < MBoxes.size(); i++) {        // on top of the others
      if (MBoxes[i].name == MOpenIcon) { std::rotate(MBoxes.begin() + i,MBoxes.begin() + i + 1,MBoxes.end()); break; }
    }
    int container = MDocument->graph.findNode(MDocument->scope);
    if (container < 0) return;
    if (y2 < y1) {                                        // it is empty
      x1 = panel.x + MOffset.x * z;
      y1 = panel.y + MOffset.y * z;
      y2 = y1;
    }

    // above and below the others

    NodeBox in, out;
    in.name = out.name = MDocument->scope;
    in.edge = 1;
    out.edge = 2;
    in.rect.x = out.rect.x = x1;
    in.rect.y = y1 - 76.0 * z;
    out.rect.y = y2 + 40.0 * z;
    layoutBox(&in,"in",none,nodes[container].box.inputs);
    layoutBox(&out,"out",nodes[container].box.outputs,none);
    MBoxes.push_back(in);
    MBoxes.push_back(out);
  }

  //----------

  // the size, and where the pins are. the corner must be set. AFace: the module, if it is one

  void layoutBox(NodeBox* ABox, const std::string& ATitle, const SMIE_Pins& AInputs, const SMIE_Pins& AOutputs, const SMIE_Module* AFace=nullptr, int AKnobs=0, bool APicture=false) {
    double z = Z();
    double row = 16.0 * z;
    double width = textWidth(ATitle,13.0 * z) + 20.0 * z;
    if (width < 80.0 * z) width = 80.0 * z;
    ABox->rect.h = 20.0 * z + (AInputs.empty() ? 0.0 : row);
    if (AFace && (AKnobs || APicture)) layoutFace(ABox,*AFace,AKnobs,APicture,&width);
    ABox->rect.h += AOutputs.empty() ? 0.0 : row;
    for (int side=0; side<2; side++) {
      double x = ABox->rect.x;
      for (const SMIE_Pin& pin : (side == 0) ? AInputs : AOutputs) {
        PinBox p;
        p.name = pin.name;
        p.type = ((side == 1) && !ABox->edge && MDocument->param_nodes.count(ABox->name)) ? SMIE_PIN_PARAM : pin.type;
        p.is_input = (side == 0);
        p.rect.w = textWidth(pin.name,11.0 * z) + 12.0 * z;
        p.rect.h = row;
        p.rect.x = x;
        p.rect.y = p.is_input ? ABox->rect.y : ABox->rect.y + ABox->rect.h - row;
        p.point.x = p.rect.x + p.rect.w * 0.5;
        p.point.y = p.is_input ? ABox->rect.y : ABox->rect.y + ABox->rect.h;
        x += p.rect.w;
        ABox->pins.push_back(p);
      }
      if (x - ABox->rect.x > width) width = x - ABox->rect.x;
    }
    ABox->rect.w = width;

    // what is on the face is in the middle, and meters go from side to side

    double used = 0.0;
    for (const FaceBox& face : ABox->faces) if (face.meter.empty() && !face.is_view) used += face.rect.w;
    for (FaceBox& face : ABox->faces) {
      if (face.is_view) face.rect.x += (width - face.rect.w) * 0.5;
      else if (face.meter.empty()) face.rect.x += (width - used) * 0.5;
      else face.rect.w = width - 16.0 * z;
    }
  }

  //----------

  // AIsOpen: it is large for a moment, and the title is where the icon was, so the mouse is on that

  void makeIcon(NodeBox* ABox, bool AIsOpen) {
    double z = Z();
    double size = SMIE_ICON_SIZE * z;
    if (AIsOpen) {
      bool has_inputs = !ABox->pins.empty() && ABox->pins[0].is_input;
      double move = size * 0.5 - (has_inputs ? 26.0 : 10.0) * z;
      ABox->rect.y += move;
      for (PinBox& pin : ABox->pins) { pin.rect.y += move; pin.point.y += move; }
      for (FaceBox& face : ABox->faces) face.rect.y += move;
      return;
    }
    double x = ABox->rect.x + ABox->rect.w * 0.5;
    ABox->is_icon = true;
    ABox->rect = SAT_Rect(x - size * 0.5,ABox->rect.y,size,size);
    ABox->faces.clear();
    for (PinBox& pin : ABox->pins) {
      pin.rect = SAT_Rect(-1e6,-1e6,0,0);                 // they can't be clicked
      pin.point = SAT_Point(x,pin.is_input ? ABox->rect.y : ABox->rect.y2());
    }
  }

  // the action was used. it is done here, because the heights are known

  void finishSmall() {
    if (!MDocument->toggle_small) return;
    MDocument->toggle_small = false;
    std::map<std::string,float> heights;
    std::string first;                                    // it stays where it is on the screen
    bool all = true;
    for (const NodeBox& box : MBoxes) {
      if (box.edge) continue;
      heights[box.name] = (float)box.height;
      if (!MDocument->isSelected(box.name)) all = false;
      else if (first.empty()) first = box.name;
    }
    if (first.empty()) return;
    MOpenIcon = "";
    float before = MDocument->graph.nodes[MDocument->graph.findNode(first)].ypos;
    MDocument->toggleSmall(heights);
    MOffset.y += before - MDocument->graph.nodes[MDocument->graph.findNode(first)].ypos;
    if (all) showAll();
    layout();
  }

  // opens a small module when the mouse has been on it for a moment, and closes it when the mouse leaves. true if something has changed.
  // MBoxes must be right

  bool openIcon() {
    if (!MOpenIcon.empty()) {
      const NodeBox* box = findBox(MOpenIcon);
      int node = MDocument->graph.findNode(MOpenIcon);
      bool is_used = (MAction == MOVE_NODE) || !MDragPin.empty() || !MPushNode.empty() || !MPictureNode.empty() || !MApp->typing.name.empty() || !MApp->popup.items.empty();
      if (box && (node >= 0) && MDocument->graph.nodes[node].is_small) {
        SAT_Rect rect = SAT_Rect(box->rect.x - S(8),box->rect.y - S(8),box->rect.w + S(16),box->rect.h + S(16));
        if (is_used || isHover(rect)) return false;
      }
      MOpenIcon = "";
      MIconWait = "";
      return true;
    }
    bool is_dragging = (MAction == DRAG_WIRE) || !MApp->drag.module.empty();
    const NodeBox* box = ((MAction == NOTHING) || is_dragging) ? findMouseNode() : nullptr;
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (!box || !box->is_icon) { MIconWait = ""; return false; }
    if (MIconWait != box->name) { MIconWait = box->name; MIconTime = now; }
    if (now - MIconTime < (is_dragging ? 0.35 : 0.6)) return false;
    MOpenIcon = MIconWait;
    MIconWait = "";
    return true;
  }

  // the module that a new wire goes to when it is let go on it, and the pin. only small ones: there is nothing else to let go on

  bool findIconPin(std::string* ANode, std::string* APin) {
    const NodeBox* box = (MAction == DRAG_WIRE) ? findMouseNode() : nullptr;
    if (!box || box->edge || !MDocument->graph.nodes[MDocument->graph.findNode(box->name)].is_small) return false;
    SMIE_Wire wire;
    if (MWireFromInput) wire = { "", "", MWireNode, MWirePin };
    else wire = { MWireNode, MWirePin, "", "" };
    *ANode = box->name;
    *APin = SMIE_Drop::findPin(MDocument->graph,MDocument->library,box->name,wire);
    return !APin->empty();
  }

  //----------

  // under the title: the params, and below them the meters. AKnobs: 0 = none, 1 = the main ones, 2 = all

  void layoutFace(NodeBox* ABox, const SMIE_Module& AModule, int AKnobs, bool APicture, double* AWidth) {
    double z = Z();
    double x = ABox->rect.x;
    double y = ABox->rect.y + ABox->rect.h;
    double height = 0.0;
    for (const SMIE_Pin& pin : AModule.inputs) {
      if (!AKnobs || (pin.type != SMIE_PIN_PARAM) || (pin.face == "none") || (pin.face == "gfx")) continue;
      if ((AKnobs == 1) && !AModule.main_params.empty() && !AModule.isMain(pin.name)) continue;
      FaceBox face;
      face.pin = pin;
      face.is_wired = MDocument->graph.findInputWire(ABox->name,pin.name);
      face.rect = SAT_Rect(x,y,50.0 * z,34.0 * z);
      if (pin.face == "knob") face.rect.h = 52.0 * z;
      if (pin.face == "slider") face.rect.w = 130.0 * z;
      if (pin.face == "number") face.rect.w = 70.0 * z;
      if (pin.face == "list") face.rect.w = 96.0 * z;
      x += face.rect.w;
      height = fmax(height,face.rect.h);
      ABox->faces.push_back(face);
    }
    for (FaceBox& face : ABox->faces) face.rect.y += (height - face.rect.h) * 0.5;
    if (x - ABox->rect.x > *AWidth) *AWidth = x - ABox->rect.x;
    if (APicture && AModule.hasView()) {
      FaceBox face;
      int pin = AModule.findDrawnPin();
      if ((pin >= 0) && !MDocument->graph.findInputWire(ABox->name,AModule.inputs[pin].name)) face.pin = AModule.inputs[pin];
      face.is_view = true;
      face.rect = SAT_Rect(ABox->rect.x,y + height + 2.0 * z,AModule.width * z,AModule.height * z);
      height += (AModule.height + 6.0) * z;
      *AWidth = fmax(*AWidth,(AModule.width + 16.0) * z);
      ABox->faces.push_back(face);
    }
    for (const std::string& meter : AModule.meters) {
      FaceBox face;
      face.meter = meter;
      face.rect = SAT_Rect(ABox->rect.x + 8.0 * z,y + height + 2.0 * z,0.0,8.0 * z);
      height += 14.0 * z;
      ABox->faces.push_back(face);
    }
    ABox->rect.h += height;
  }

  //----------

  // where we are, and the way out

  void drawPath() {
    SAT_Rect rect = getRect();
    double x = rect.x + S(8);
    SMIE_Strings path = MDocument->getPath();
    path.insert(path.begin(),"");
    for (size_t i=0; i<path.size(); i++) {
      std::string name = path[i];
      std::string title = name.empty() ? MDocument->graph.info.name : name;
      double width = fmin(textWidth(title,S(12)) + S(14),S(180));
      drawButton(SAT_Rect(x,rect.y + S(8),width,S(20)),title,[this,name]() { MDocument->openContainer(name); },i + 1 == path.size());
      x += width + S(4);
      if (i + 1 < path.size()) drawText(SAT_Rect(x,rect.y + S(8),S(10),S(20)),">",SMIE_ColorDim,0);
      x += S(14);
    }
  }

  //----------

  void drawEdge(const NodeBox& ABox) {
    double z = Z();
    bool can_drop = (MAction == DRAG_WIRE) && !MWireIsOld && (MWireFromInput == (ABox.edge == 1)) && isHover(ABox.rect);
    fill(ABox.rect,SMIE_ColorBar,4.0 * z);
    frame(ABox.rect,can_drop ? SMIE_ColorText : SMIE_ColorLine,(can_drop ? 2.0 : 1.0) * z,4.0 * z);
    SAT_Rect title = ABox.rect;
    title.y += ((ABox.edge == 2) && !ABox.pins.empty()) ? 16.0 * z : 0.0;
    title.h = 20.0 * z;
    drawText(title,(ABox.edge == 1) ? "in" : "out",SMIE_ColorDim,0,13.0 * z);
    drawPins(ABox);
  }

  //----------

  void drawNode(const NodeBox& ABox) {
    double z = Z();
    const SMIE_Node& node = MDocument->graph.nodes[MDocument->graph.findNode(ABox.name)];
    bool missing = !MDocument->findModule(node);
    bool selected = MDocument->isSelected(ABox.name);
    bool has_inputs = !ABox.pins.empty() && ABox.pins[0].is_input;
    bool container = node.isContainer();
    for (int i=2; ABox.is_voice && (i>0); i--) {          // looks like there are several of them
      SAT_Rect behind = SAT_Rect(ABox.rect.x + i * 3.0 * z,ABox.rect.y + i * 3.0 * z,ABox.rect.w,ABox.rect.h);
      fill(behind,SMIE_ColorPanel,4.0 * z);
      frame(behind,SMIE_ColorLine,1.0 * z,4.0 * z);
    }
    addArea(ABox.rect,nullptr);             // what is behind this one can't be clicked
    if (ABox.is_icon) { drawIcon(ABox,node,selected); return; }
    fill(ABox.rect,SMIE_ColorNode,4.0 * z);
    frame(ABox.rect,missing ? SMIE_ColorError : (selected ? SMIE_ColorText : SMIE_ColorLine),(selected ? 2.0 : 1.0) * z,4.0 * z);
    if (container) {
      SAT_Rect inner = SAT_Rect(ABox.rect.x + 3.0 * z,ABox.rect.y + 3.0 * z,ABox.rect.w - 6.0 * z,ABox.rect.h - 6.0 * z);
      frame(inner,SMIE_ColorLine,1.0 * z,2.0 * z);
    }
    SAT_Rect title = ABox.rect;
    title.x += 8.0 * z;
    title.w -= 16.0 * z;
    title.y += has_inputs ? 16.0 * z : 0.0;
    title.h = 20.0 * z;
    if (MAction == NOTHING) hint(ABox.rect,ABox.name + ": " + (container ? std::string("a container") + ((node.fast > 1) ? ", " + std::to_string(node.fast) + " times as fast" : "") + ". double-click to open it" : missing ? "there is no module called " + node.module : node.module + ". " + MDocument->findModule(node)->about));
    drawText(title,missing ? node.module + " ?" : ABox.name,missing ? SMIE_ColorError : SMIE_ColorText,0,13.0 * z);
    for (const FaceBox& face : ABox.faces) if (face.is_view) drawView(node,face);
    for (const FaceBox& face : ABox.faces) {
      if (face.is_view) continue;
      if (face.meter.empty()) drawFace(node,face,ABox.faces.size());
      else drawMeter(ABox.name,face);
    }
    drawPins(ABox);
  }

  //----------

  // the name is beside it, because the wires are above and below

  void drawIcon(const NodeBox& ABox, const SMIE_Node& ANode, bool ASelected) {
    double z = Z();
    const SMIE_Module* module = MDocument->findModule(ANode);
    SAT_Rect rect = ABox.rect;
    fill(rect,SMIE_ColorNode,6.0 * z);
    frame(rect,!module ? SMIE_ColorError : ASelected ? SMIE_ColorText : SMIE_ColorLine,(ASelected ? 2.0 : 1.0) * z,6.0 * z);
    SAT_Color color = module ? SMIE_FrontTheme::hex(MDocument->getTheme(MApp->theme).getGroupColor(ANode.isContainer() ? "containers" : module->group)) : SMIE_ColorError;
    double size = 24.0 * z;
    drawIconParts(module ? module->getIcon() : SMIE_GetUsualIcon("unknown",""),rect.x + (rect.w - size) * 0.5,rect.y + (rect.h - size) * 0.5,size,color);
    double width = textWidth(ABox.name,11.0 * z) + 4.0 * z;
    drawText(SAT_Rect(rect.x2() + 5.0 * z,rect.y,width,rect.h),ABox.name,ASelected ? SMIE_ColorText : SMIE_ColorDim,-1,11.0 * z);
    for (int side=0; side<2; side++) {                    // a dot where the wires are, if there are any
      for (const PinBox& pin : ABox.pins) {
        if (pin.is_input != (side == 0)) continue;
        bool used = pin.is_input && MDocument->graph.findInputWire(ABox.name,pin.name);
        if (!pin.is_input) for (const SMIE_Wire& wire : MDocument->graph.wires) if ((wire.from_node == ABox.name) && (wire.from_pin == pin.name)) used = true;
        if (!used) continue;
        MPainter->setFillColor(getPinColor(pin.type));
        MPainter->fillCircle(pin.point.x,pin.point.y,3.5 * z);
        break;
      }
    }
    if (MAction == NOTHING) hint(rect,ABox.name + ": " + (ANode.isContainer() ? std::string("a container") : !module ? "there is no module called " + ANode.module : ANode.module + ". " + module->about));
  }

  void drawIconParts(const SMIE_Icon& AIcon, double AXpos, double AYpos, double ASize, SAT_Color AColor) {
    double s = ASize / 24.0;
    MPainter->setDrawColor(AColor);
    MPainter->setFillColor(AColor);
    MPainter->setLineWidth(1.6 * s);
    for (const SMIE_IconPart& part : AIcon) {
      std::vector<double> n(part.numbers.size());
      for (size_t i=0; i<n.size(); i++) n[i] = part.numbers[i] * s + ((i & 1) ? AYpos : AXpos);
      if (part.kind == 'm') for (size_t i=2; i<n.size(); i+=2) MPainter->drawLine(n[i - 2],n[i - 1],n[i],n[i + 1]);
      if (part.kind == 'b') MPainter->drawCurveBezier(n[0],n[1],n[6],n[7],n[2],n[3],n[4],n[5]);
      if (part.kind == 'c') MPainter->drawCircle(n[0],n[1],part.numbers[2] * s);
      if (part.kind == 'd') MPainter->fillCircle(n[0],n[1],part.numbers[2] * s);
    }
  }

  //----------

  void drawMeter(const std::string& ANode, const FaceBox& AFace) {
    double z = Z();
    float value = MDocument->getMeter(ANode,AFace.meter);
    MMeters.push_back(value);
    fill(AFace.rect,SMIE_ColorBack,2.0 * z);
    SAT_Rect bar = AFace.rect;
    bar.w *= value;
    if (bar.w > 2.0 * z) fill(bar,(value >= 1.0f) ? SMIE_ColorError : SMIE_ColorSignal,2.0 * z);
  }

  //----------

  // what the module itself has drawn

  void drawView(const SMIE_Node& ANode, const FaceBox& AFace) {
    double z = Z();
    SAT_Rect rect = AFace.rect;
    MPainter->pushOverlappingClip(rect);
    {
      SMIE_PainterCanvas canvas(MPainter,rect.x,rect.y,z,SMIE_GetGraphTheme(&MApp->document.signs),&MPictureDrawing,[this](int AWhich) { return MApp->getViewPicture(AWhich); });
      SMIE_Canvas functions = canvas.getCanvas();
      functions.mouse_x = (float)((MMouse.x - rect.x) / z);
      functions.mouse_y = (float)((MMouse.y - rect.y) / z);
      functions.mouse_over = isHover(rect) && (MAction == NOTHING) && MDragPin.empty();
      functions.mouse_down = (MPictureNode == ANode.name);
      if (functions.mouse_down) memcpy(functions.mouse_keep,MPicture.keep,sizeof(functions.mouse_keep));
      MDocument->engine.draw(ANode.name,&functions,rect.w / z,rect.h / z);
    }
    MPainter->popClip();
    if (MDocument->hasMouse(ANode.name)) {
      std::string name = ANode.name;
      if (MPictureNode == name) MPictureRect = rect;
      hint(rect,name + ": click and drag in the picture");
      addArea(rect,[this,name,rect]() { MPictureNode = name; MPictureRect = rect; });
      return;
    }
    if (AFace.pin.name.empty()) return;
    std::string node = ANode.name;
    SMIE_Pin pin = MDocument->getShownPin(node,AFace.pin);
    float value = SMIE_Graph::getValue(ANode,pin);
    hint(rect,describePin(node,pin,true));
    addArea(rect,[this,node,pin,value]() { startDrag(node,pin,value,S(200),true); });
  }

  //----------

  // all the values a param can have, when they are only some

  void openChoices(const std::string& ANode, const SMIE_Pin& APin, float AValue) {
    SMIE_MenuItems items;
    int steps = SMIE_GetSteps(APin);
    for (int i=0; i<=steps; i++) {
      float value = APin.min_value + (APin.max_value - APin.min_value) * (float)i / (float)steps;
      SMIE_MenuItem item;
      item.title = formatPin(APin,value);
      item.checked = (SMIE_SnapValue(APin,AValue) == SMIE_SnapValue(APin,value));
      item.run = [this,ANode,APin,value]() {
        MDocument->setValue(ANode,APin,SMIE_SnapValue(APin,value));
        MDocument->endEdit();
      };
      items.push_back(item);
    }
    MApp->openPopup(MMouse.x,MMouse.y,items);
  }

  //----------

  // ACount: how many there are. if there is only one, it needs no name

  void drawFace(const SMIE_Node& ANode, const FaceBox& AFace, size_t ACount) {
    double z = Z();
    std::string node = ANode.name;
    SMIE_Pin pin = MDocument->getShownPin(node,AFace.pin);
    float value = SMIE_Graph::getValue(ANode,pin);
    if (AFace.is_wired) { drawWired(ANode,AFace,ACount); return; }
    bool is_list = (pin.face == "list") && (SMIE_GetSteps(pin) > 0);
    bool is_number = (pin.face == "number") || ((pin.face == "list") && !is_list);     // without steps there is nothing to choose from
    if (!is_number) hint(AFace.rect,describePin(node,pin,true));
    double amount = SMIE_ValueToKnob(pin,value);
    bool active = (MDragNode == node) && (MDragPin == pin.name);
    bool bright = active || (isHover(AFace.rect) && (MAction == NOTHING) && MDragPin.empty());
    bool has_name = (ACount > 1);
    SAT_Rect rect = AFace.rect;
    SAT_Rect label = SAT_Rect(rect.x + 2.0 * z,rect.y + 1.0 * z,rect.w - 4.0 * z,12.0 * z);
    double cx = rect.x + rect.w * 0.5;

    if (pin.face == "knob") {
      double r = 17.0 * z;
      drawDial(cx,rect.y + (rect.h - 13.0 * z) * 0.5 + 1.0 * z,r,amount,bright);
      label.y = rect.y + rect.h - 14.0 * z;
      if (bright) drawText(label,formatPin(pin,value),SMIE_ColorText,0,10.0 * z);
      else if (has_name) drawText(label,pin.name,SMIE_ColorDim,0,10.0 * z);
      addArea(rect,[this,node,pin,value]() { startDrag(node,pin,value,S(200),true); });
      return;
    }

    SAT_Rect inner = SAT_Rect(rect.x + 8.0 * z,rect.y + (has_name ? 15.0 : 9.0) * z,rect.w - 16.0 * z,16.0 * z);
    if (has_name && !(bright && (pin.face == "slider"))) drawText(label,pin.name,SMIE_ColorDim,0,10.0 * z);

    if (pin.face == "slider") {
      if (bright && has_name) drawText(label,formatPin(pin,value),SMIE_ColorText,0,10.0 * z);
      fill(inner,SMIE_ColorBack,3.0 * z);
      double x = inner.x + (inner.w - 6.0 * z) * amount;
      SAT_Color color = bright ? SMIE_ColorSignal : SMIE_ColorParam;
      fill(SAT_Rect(x,inner.y,6.0 * z,inner.h),color,2.0 * z);
      color.a = 0.3;
      if (x > inner.x) fill(SAT_Rect(inner.x,inner.y,x - inner.x,inner.h),color,3.0 * z);
      double length = inner.w - 6.0 * z;
      addArea(rect,[this,node,pin,value,length]() { startDrag(node,pin,value,length,false); });
    }
    else if (is_list) {
      fill(inner,SMIE_ColorBack,3.0 * z);
      drawText(SAT_Rect(inner.x + 5.0 * z,inner.y,inner.w - 18.0 * z,inner.h),formatPin(pin,value),bright ? SMIE_ColorSignal : SMIE_ColorText,-1,11.0 * z);
      double x = inner.x2() - 8.0 * z, y = inner.y + inner.h * 0.5;
      MPainter->setDrawColor(bright ? SMIE_ColorSignal : SMIE_ColorParam);
      MPainter->setLineWidth(1.5 * z);
      for (double side : { -3.0 * z, 3.0 * z }) MPainter->drawLine(x + side,y - 1.5 * z,x,y + 1.5 * z);
      addArea(rect,[this,node,pin,value]() { openChoices(node,pin,value); });
    }
    else if (is_number) {
      if (MApp->typing.name == getTypingName(node + "." + pin.name)) {      // there has to be room for typing, also when everything is small
        double w = fmax(inner.w,S(54)), h = fmax(inner.h,S(16));
        inner = SAT_Rect(cx - w * 0.5,inner.y + (inner.h - h) * 0.5,w,h);
      }
      fill(inner,SMIE_ColorBack,3.0 * z);
      drawValue(inner,node,pin,value,0,11.0 * z,true);
    }
    else if (pin.face == "switch") {
      bool on = (amount > 0.5);
      SAT_Rect track = SAT_Rect(cx - 13.0 * z,inner.y + 1.0 * z,26.0 * z,14.0 * z);
      fill(track,on ? SMIE_ColorParam : SMIE_ColorBack,7.0 * z);
      MPainter->setFillColor(bright ? SMIE_ColorText : (on ? SMIE_ColorBack : SMIE_ColorDim));
      MPainter->fillCircle(on ? track.x2() - 7.0 * z : track.x + 7.0 * z,track.y + 7.0 * z,5.0 * z);
      addArea(rect,[this,node,pin,on]() {
        MDocument->setValue(node,pin,on ? pin.min_value : pin.max_value);
        MDocument->endEdit();
      });
    }
    else {
      bool down = (MPushNode == node) && (MPushPin.name == pin.name);
      SAT_Rect key = SAT_Rect(cx - 13.0 * z,inner.y,26.0 * z,16.0 * z);
      fill(key,down ? SMIE_ColorSignal : (bright ? SMIE_ColorHover : SMIE_ColorBack),4.0 * z);
      frame(key,SMIE_ColorLine,1.0 * z,4.0 * z);
      addArea(rect,[this,node,pin]() {
        MPushNode = node;
        MPushPin = pin;
        MDocument->pushValue(node,pin.name,pin.max_value);
      });
    }
  }

  //----------

  // a param that something is connected to. it shows the value, but can't be turned

  void drawWired(const SMIE_Node& ANode, const FaceBox& AFace, size_t ACount) {
    double z = Z();
    const SMIE_Pin& pin = AFace.pin;
    SAT_Rect rect = AFace.rect;
    bool has_name = (ACount > 1);
    float value = 0.0f;
    bool known = getWatched(ANode.name,pin.name,&value);
    double amount = known ? SMIE_ValueToKnob(pin,value) : 0.0;
    std::string text = known ? formatPin(pin,value) : "-";
    hint(rect,describePin(ANode.name,pin,true));
    SAT_Rect label = SAT_Rect(rect.x + 2.0 * z,rect.y + 1.0 * z,rect.w - 4.0 * z,12.0 * z);
    if (pin.face == "knob") {
      double cx = rect.x + rect.w * 0.5;
      double cy = rect.y + (rect.h - 13.0 * z) * 0.5 + 1.0 * z;
      MPainter->setLineWidth(17.0 * z * 0.16);
      MPainter->setDrawColor(SMIE_ColorBack);
      MPainter->drawArc(cx,cy,17.0 * z * 0.9,M_PI * 0.75,M_PI * 2.25);
      MPainter->setDrawColor(SMIE_ColorDim);
      if (amount > 0.001) MPainter->drawArc(cx,cy,17.0 * z * 0.9,M_PI * 0.75,M_PI * (0.75 + 1.5 * amount));
      drawText(SAT_Rect(rect.x,cy - 6.0 * z,rect.w,12.0 * z),text,SMIE_ColorText,0,9.0 * z);
      label.y = rect.y + rect.h - 14.0 * z;
    }
    else {
      SAT_Rect inner = SAT_Rect(rect.x + 8.0 * z,rect.y + (has_name ? 15.0 : 9.0) * z,rect.w - 16.0 * z,16.0 * z);
      frame(inner,SMIE_ColorLine,1.0 * z,3.0 * z);
      if (pin.face == "slider") {
        SAT_Color color = SMIE_ColorDim;
        color.a = 0.3;
        if (amount > 0.0) fill(SAT_Rect(inner.x,inner.y,inner.w * amount,inner.h),color,3.0 * z);
      }
      drawText(inner,text,SMIE_ColorText,0,10.0 * z);
    }
    if (has_name) drawText(label,pin.name,SMIE_ColorDim,0,10.0 * z);
  }

  //----------

  SAT_Color getPinColor(SMIE_PinType AType) {
    if (AType >= SMIE_PIN_OWN) return SMIE_FrontTheme::hex(MDocument->getTheme(MApp->theme).getWireColor(SMIE_GetPinTypeName(AType),SMIE_GetPinType(AType).color));
    const SAT_Color* colors[] = { &SMIE_ColorSignal, &SMIE_ColorParam, &SMIE_ColorSpectrum, &SMIE_ColorPicture, &SMIE_ColorValues };      // as in SMIE_PinTypes
    static_assert(sizeof(colors) / sizeof(colors[0]) == SMIE_PIN_OWN,"each type of pin needs a color");
    return *colors[AType];
  }

  //----------

  void drawPins(const NodeBox& ABox) {
    double z = Z();
    for (const PinBox& pin : ABox.pins) {
      SAT_Color color = getPinColor(pin.type);
      bool can_drop = (MAction == DRAG_WIRE) && (pin.is_input != MWireFromInput);
      bool hover = isHover(pin.rect) && ((MAction == NOTHING) || can_drop);
      drawText(pin.rect,pin.name,hover ? SMIE_ColorText : SMIE_ColorDim,0,11.0 * z);
      if (hover) hint(pin.rect,describe(ABox,pin));
      double r = (hover ? 5.0 : 3.5) * z;
      MPainter->setFillColor(color);
      MPainter->fillCircle(pin.point.x,pin.point.y,r);
      bool is_knob = pin.is_input && (MDocument->findKnob(ABox.name,pin.name) >= 0);
      if (is_knob) {
        MPainter->setDrawColor(color);
        MPainter->setLineWidth(1.0 * z);
        MPainter->drawCircle(pin.point.x,pin.point.y,6.5 * z);
      }
    }
  }

  //----------

  void drawWire(const SMIE_Wire& AWire) {
    SAT_Point p1, p2;
    SMIE_PinType type;
    if (!findWireEnds(AWire,&p1,&p2,&type)) return;
    drawCurve(p1,p2,type,MDocument->isSelected(AWire.from_node) || MDocument->isSelected(AWire.to_node));
  }

  bool findWireEnds(const SMIE_Wire& AWire, SAT_Point* AFrom, SAT_Point* ATo, SMIE_PinType* AType) const {
    const NodeBox* from = findBox(AWire.from_node);
    const NodeBox* to = findBox(AWire.to_node);
    if (!from || !to) return false;
    const PinBox* a = findPin(AWire.from_node,AWire.from_pin,false);
    const PinBox* b = findPin(AWire.to_node,AWire.to_pin,true);
    *AFrom = a ? a->point : SAT_Point(from->rect.x + from->rect.w * 0.5,from->rect.y + from->rect.h);
    *ATo = b ? b->point : SAT_Point(to->rect.x + to->rect.w * 0.5,to->rect.y);
    *AType = a ? a->type : SMIE_PIN_SIGNAL;
    return true;
  }

  //----------

  // always leaves downwards, and arrives from above

  void findBend(SAT_Point AFrom, SAT_Point ATo, double* ABend, double* ASide) {
    double z = Z();
    *ABend = fmin(fmax(fabs(ATo.y - AFrom.y) * 0.5,20.0 * z),150.0 * z);
    *ASide = (ATo.y < AFrom.y) ? -90.0 * z : 0.0;         // a loop goes around the modules, on the left
  }

  // AT: how far along the wire, from 0 to 1

  static SAT_Point getCurvePoint(SAT_Point AFrom, SAT_Point ATo, double ABend, double ASide, double AT) {
    double u = 1.0 - AT;
    double c1 = 3.0 * u * u * AT;
    double c2 = 3.0 * u * AT * AT;
    SAT_Point p;
    p.x = u*u*u * AFrom.x + c1 * (AFrom.x + ASide) + c2 * (ATo.x + ASide) + AT*AT*AT * ATo.x;
    p.y = u*u*u * AFrom.y + c1 * (AFrom.y + ABend) + c2 * (ATo.y - ABend) + AT*AT*AT * ATo.y;
    return p;
  }

  void drawCurve(SAT_Point AFrom, SAT_Point ATo, SMIE_PinType AType, bool ABright) {
    double z = Z();
    double bend, side;
    findBend(AFrom,ATo,&bend,&side);
    SAT_Color color = getPinColor(AType);
    if (!ABright) color.a = 0.65;
    MPainter->setDrawColor(color);
    MPainter->setLineWidth(((ABright ? 2.5 : 1.8) + (SMIE_IsPointer(AType) ? 1.2 : 0.0)) * z);
    if (AType != SMIE_PIN_PARAM) {
      MPainter->drawCurveBezier(AFrom.x,AFrom.y,ATo.x,ATo.y,AFrom.x + side,AFrom.y + bend,ATo.x + side,ATo.y - bend);
      return;
    }
    double dash = 6.0 * z;                    // and just as much between them
    double walked = 0.0;
    SAT_Point previous = AFrom;
    for (int i=1; i<=48; i++) {
      SAT_Point p = getCurvePoint(AFrom,ATo,bend,side,i / 48.0);
      drawDashes(previous,p,dash,&walked);
      previous = p;
    }
  }

  // AWalked: how far we are along the wire, so the dashes go on from one piece to the next

  void drawDashes(SAT_Point AFrom, SAT_Point ATo, double ADash, double* AWalked) {
    double length = sqrt((ATo.x - AFrom.x) * (ATo.x - AFrom.x) + (ATo.y - AFrom.y) * (ATo.y - AFrom.y));
    double pos = 0.0;
    SAT_Rect panel = getRect();
    bool outside = (fmax(AFrom.x,ATo.x) < panel.x) || (fmin(AFrom.x,ATo.x) > panel.x + panel.w) || (fmax(AFrom.y,ATo.y) < panel.y) || (fmin(AFrom.y,ATo.y) > panel.y + panel.h);
    if (outside) { *AWalked += length; return; }
    while (pos < length) {
      double number = floor(*AWalked / ADash + 0.0001);
      double step = fmin((number + 1.0) * ADash - *AWalked,length - pos);
      double a = pos / length;
      double b = (pos + step) / length;
      if (fmod(number,2.0) < 0.5) MPainter->drawLine(AFrom.x + (ATo.x - AFrom.x) * a,AFrom.y + (ATo.y - AFrom.y) * a,AFrom.x + (ATo.x - AFrom.x) * b,AFrom.y + (ATo.y - AFrom.y) * b);
      pos += step;
      *AWalked += step;
    }
  }

//------------------------------
private: // finding
//------------------------------

  // for a pin of a module, or of the container we are inside

  std::string describe(const NodeBox& ABox, const PinBox& APin) {
    std::string text = describeKind(ABox,APin);
    bool is_param = !ABox.edge && !APin.is_input && MDocument->param_nodes.count(ABox.name);
    return text + (is_param ? ". a param now, because only params come in" : "");
  }

  std::string describeKind(const NodeBox& ABox, const PinBox& APin) {
    int node = MDocument->graph.findNode(ABox.name);
    const SMIE_Module* module = (node >= 0) ? MDocument->findModule(MDocument->graph.nodes[node]) : nullptr;
    if (!module) return "";
    int input = SMIE_Module::findPin(module->inputs,APin.name);
    int output = SMIE_Module::findPin(module->outputs,APin.name);
    if (APin.is_input != (ABox.edge != 0)) return (input >= 0) ? describePin(ABox.name,module->inputs[input],true) : "";
    if (input >= 0) return describePin(ABox.name,module->inputs[input],true);
    return (output >= 0) ? describePin(ABox.name,module->outputs[output],false) : "";
  }


  const NodeBox* findBox(const std::string& AName) const {
    for (const NodeBox& box : MBoxes) if (box.name == AName) return &box;
    return nullptr;
  }

  const PinBox* findPin(const std::string& ANode, const std::string& APin, bool AInput) const {
    for (const NodeBox& box : MBoxes) {
      if (box.name != ANode) continue;        // 'in' and 'out' have the same name
      for (const PinBox& pin : box.pins) if ((pin.is_input == AInput) && (pin.name == APin)) return &pin;
    }
    return nullptr;
  }

  // under the mouse. the ones drawn last are on top

  bool findMousePin(const NodeBox** ANode, const PinBox** APin) {
    double z = Z();
    for (size_t i=MBoxes.size(); i-- > 0; ) {
      for (const PinBox& pin : MBoxes[i].pins) {
        SAT_Rect rect = pin.rect;
        if (pin.is_input) rect.y -= 6.0 * z;
        rect.h += 6.0 * z;
        if (!isHover(rect)) continue;
        *ANode = &MBoxes[i];
        *APin = &pin;
        return true;
      }
      if (isHover(MBoxes[i].rect)) return false;
    }
    return false;
  }

  const NodeBox* findMouseNode() const {
    for (size_t i=MBoxes.size(); i-- > 0; ) if (isHover(MBoxes[i].rect)) return &MBoxes[i];
    return nullptr;
  }

//------------------------------
private: // mouse
//------------------------------

  void mouseDoubleClick() override {
    if (!MPictureNode.empty()) { MPicture.clickAgain(); sendPicture(); return; }
    if (findClick()) { if (!MDragPin.empty()) SMIE_ValuePanel::mouseDoubleClick(); return; }
    const NodeBox* node = findMouseNode();
    if (node && node->edge) return;
    if (node && MDocument->isContainer(node->name)) { MAction = NOTHING; MDocument->openContainer(std::string(node->name)); }
    else if (node) MApp->actions.run("module.edit");
    else MDocument->show_all = true;
  }

  //----------

  void mouseClick(uint32_t AButton, uint32_t AState) override {
    if (MAction != NOTHING) return;
    if ((AButton == SAT_BUTTON_LEFT) && (isOnBar(0) || isOnBar(1))) {
      MAction = SCROLL_BAR;
      MButton = AButton;
      MBar = isOnBar(0) ? 0 : 1;
      return;
    }
    if ((AButton == SAT_BUTTON_LEFT) && !MPictureNode.empty()) {
      MPicture.press(getPictureX(),getPictureY(),AState & SAT_STATE_SHIFT,AState & SAT_STATE_CTRL);
      sendPicture();
      return;
    }
    if ((AButton == SAT_BUTTON_LEFT) && findClick()) return;
    MStart = MMouse;
    MHasMoved = false;
    MEdgeReady = false;
    MButton = AButton;
    MMoveRest = SAT_Point(0,0);
    MClickNode = "";
    if (AButton != SAT_BUTTON_LEFT) { MAction = SCROLL; return; }
    const NodeBox* node = nullptr;
    const PinBox* pin = nullptr;
    if (findMousePin(&node,&pin)) { startWire(node->name,*pin); return; }
    node = findMouseNode();
    if (node && node->edge) node = nullptr;
    bool shift = (AState & SAT_STATE_SHIFT);
    if (node) {
      MAction = MOVE_NODE;
      if (shift) MDocument->toggleSelected(node->name);
      else if (MDocument->isSelected(node->name)) MClickNode = node->name;
      else MDocument->select(node->name);
    }
    else {
      MAction = SELECT;
      if (!shift) MDocument->select("");
      MKeep = MDocument->selection;
    }
  }

  //----------

  void startWire(const std::string& ANode, const PinBox& APin) {
    MAction = DRAG_WIRE;
    MWireNode = ANode;
    MWirePin = APin.name;
    MWireFromInput = APin.is_input;
    MWireIsOld = false;
    const SMIE_Wire* wire = APin.is_input ? MDocument->graph.findInputWire(ANode,APin.name) : nullptr;
    if (!wire) return;
    MOldWire = *wire;
    MWireIsOld = true;
    MWireNode = wire->from_node;
    MWirePin = wire->from_pin;
    MWireFromInput = false;
  }

  //----------

  void mouseMove(double ADeltaX, double ADeltaY, uint32_t AState) override {
    if (!MPictureNode.empty()) {
      MPicture.moveTo(getPictureX(),getPictureY(),AState & SAT_STATE_SHIFT,AState & SAT_STATE_CTRL);
      sendPicture();
      return;
    }
    if (!MDragPin.empty()) { SMIE_ValuePanel::mouseMove(ADeltaX,ADeltaY,AState); return; }
    if (MAction == SCROLL_BAR) {
      if (MBar == 0) MOffset.x -= ADeltaX * MBarSpeed[0] / Z();
      else MOffset.y -= ADeltaY * MBarSpeed[1] / Z();
      return;
    }
    if ((fabs(MMouse.x - MStart.x) > S(3)) || (fabs(MMouse.y - MStart.y) > S(3))) MHasMoved = true;
    if (!MHasMoved) return;
    if (MAction == SCROLL) {
      MOffset.x += ADeltaX / Z();
      MOffset.y += ADeltaY / Z();
    }
    if (MAction == MOVE_NODE) moveNodes(ADeltaX / Z(),ADeltaY / Z());
    if (MAction == SELECT) selectInBox();
    SAT_Point edge = getEdge();
    if (((edge.x == 0.0) && (edge.y == 0.0)) || !getRect().contains(MMouse.x,MMouse.y)) MEdgeReady = true;
  }

  //----------

  // the picture that has the mouse now, for modules with mouse:

  float getPictureX() { return (float)((MMouse.x - MPictureRect.x) / Z()); }
  float getPictureY() { return (float)((MMouse.y - MPictureRect.y) / Z()); }

  // a hand over the pictures that can be dragged, because nobody can see it on them

  int32_t getCursorShape() override {
    if (!MPictureNode.empty()) return SAT_CURSOR_FINGER;
    if ((MAction != NOTHING) || !MDragPin.empty()) return SAT_CURSOR_DEFAULT;
    for (const NodeBox& box : MBoxes) for (const FaceBox& face : box.faces) {
      if (face.is_view && isHover(face.rect) && MDocument->hasMouse(box.name)) return SAT_CURSOR_FINGER;
    }
    return SAT_CURSOR_DEFAULT;
  }

  //----------

  void sendPicture() {
    MDocument->sendMouse(MPictureNode,&MPicture,(float)(MPictureRect.w / Z()),(float)(MPictureRect.h / Z()));
  }

  //----------

  SAT_Rect getBox() const {
    return SAT_Rect(fmin(MStart.x,MMouse.x),fmin(MStart.y,MMouse.y),fabs(MMouse.x - MStart.x),fabs(MMouse.y - MStart.y));
  }

  //----------

  void mouseRelease(uint32_t AButton) override {
    if ((AButton == SAT_BUTTON_LEFT) && !MPictureNode.empty()) {
      MPicture.release();
      sendPicture();
      MPictureNode = "";
      MDocument->endEdit();
      return;
    }
    if ((AButton == SAT_BUTTON_LEFT) && !MPushNode.empty()) {
      MDocument->pushValue(MPushNode,MPushPin.name,MPushPin.min_value);
      MPushNode = "";
      return;
    }
    if (!MDragPin.empty()) { SMIE_ValuePanel::mouseRelease(AButton); return; }
    if (AButton != MButton) return;
    Action action = MAction;
    std::string icon, icon_pin;
    bool on_icon = findIconPin(&icon,&icon_pin);
    MAction = NOTHING;
    if (action == MOVE_NODE) {
      if (MHasMoved && !dropMoved()) MDocument->changed("",false);
      else if (!MClickNode.empty()) MDocument->select(MClickNode);
    }
    if ((action == SCROLL) && !MHasMoved && (AButton == SAT_BUTTON_RIGHT)) openMenu();
    if (action != DRAG_WIRE) return;
    const NodeBox* node = nullptr;
    const PinBox* pin = nullptr;
    if (!findMousePin(&node,&pin) && on_icon) {
      if (!MWireIsOld || (icon != MOldWire.to_node)) connectWire(icon,icon_pin);
      return;
    }
    if (!pin) {
      node = findMouseNode();
      if (node && !MWireIsOld && (node->edge == (MWireFromInput ? 1 : 2))) { MDocument->addPin(MWireNode,MWirePin,MWireFromInput); return; }
      if (MWireIsOld) MDocument->disconnect(MOldWire.to_node,MOldWire.to_pin);
      else if (!node) suggest();
      return;
    }
    if (pin->is_input == MWireFromInput) return;
    connectWire(node->name,pin->name);
  }

  // the wire that was dragged, to this pin

  void connectWire(const std::string& ANode, const std::string& APin) {
    SMIE_Wire wire;
    if (MWireFromInput) wire = { ANode, APin, MWireNode, MWirePin };
    else wire = { MWireNode, MWirePin, ANode, APin };
    if (MWireIsOld) MDocument->moveWire(MOldWire,wire);
    else if (MDocument->needsDelay(wire,"delay1")) offerDelay(wire);
    else MDocument->connect(wire);
  }

  //----------

  // the wire would make a loop, and something in it must be able to wait

  void offerDelay(const SMIE_Wire& AWire) {
    SMIE_MenuItems items;
    for (const char* name : { "delay1", "delay" }) {
      if (!MDocument->needsDelay(AWire,name)) continue;
      SMIE_MenuItem item;
      std::string module = name;
      item.title = "Loop through " + module;
      item.about = (module == "delay1") ? "one sample late, the shortest there is. for feedback" : "an echo: the time can be chosen";
      item.run = [this,AWire,module]() { MDocument->connectThrough(AWire,module); };
      items.push_back(item);
    }
    MApp->openPopup(MMouse.x,MMouse.y,items);
  }

  //----------

  // a wire was dropped where there is nothing: new modules that fit

  void suggest() {
    int node = MDocument->graph.findNode(MWireNode);
    const SMIE_Module* module = (node >= 0) ? MDocument->findModule(MDocument->graph.nodes[node]) : nullptr;
    if (!module) return;
    bool inside = (MWireNode == MDocument->scope);        // from the box called 'in' or 'out'. then it is the other way around
    const SMIE_Pins& pins = (MWireFromInput != inside) ? module->inputs : module->outputs;
    int index = SMIE_Module::findPin(pins,MWirePin);
    if (index < 0) return;
    SMIE_Pin pin = pins[index];
    bool is_param = (pin.type == SMIE_PIN_PARAM);
    bool has_range = is_param && MWireFromInput && !inside;
    double x = (MMouse.x - getRect().x) / Z() - MOffset.x;
    double y = (MMouse.y - getRect().y) / Z() - MOffset.y;
    SMIE_MenuItems items;
    if (has_range) {
      SMIE_MenuItem item;
      std::string name = MWireNode;
      item.title = "Knob on the plugin";
      item.about = "no wire, the user of the plugin turns it";
      item.run = [this,name,pin]() { MDocument->toggleKnob(name,pin.name); };
      items.push_back(item);
    }
    SMIE_Strings names;
    std::string group = module->group;
    if (has_range && ((pin.face == "switch") || (pin.face == "button"))) names = { "onoff", "button" };
    else if (has_range) names = { "knob", "slider", "number" };
    if (has_range) pin.value = SMIE_Graph::getValue(MDocument->graph.nodes[node],pin);
    bool is_phase = !MWireFromInput && ((pin.name == "phase") || ((module->name.compare(0,6,"phase_") == 0) && (pin.name == "out")));
    if (is_phase) names = { "shape_sine", "shape_triangle", "shape_saw", "shape_file", "phase_bend", "phase_mirror", "phase_formant" };
    for (const auto& other : MDocument->library.getModules()) {       // the ones with a pin that is called the same
      const SMIE_Pins& others = MWireFromInput ? other.second.outputs : other.second.inputs;
      bool special = (pin.name != "in") && (pin.name != "out") && (pin.name != "left") && (pin.name != "right") && (pin.name != "a") && (pin.name != "b");
      if (special && (SMIE_Module::findPin(others,pin.name) >= 0) && (names.size() < 7)) names.push_back(other.first);
    }
    SMIE_Strings more;
    if (is_phase) more = {};
    else if (MWireFromInput) more = is_param ? SMIE_Strings({ "lfo", "scale" }) : SMIE_Strings({ "audio_in", "saw", "noise", "envelope", "lfo", "number" });
    else if (is_param) more = { "scale", "multiply", "smooth", "number" };
    else if ((group == "modulation") || (group == "math")) more = { "multiply", "scale", "amount", "add" };
    else more = { "gain", "filter", "delay", "mix", "multiply", "meter", "audio_out" };
    if (pin.type == SMIE_PIN_SPECTRUM) more = { MWireFromInput ? "to_spectrum" : "from_spectrum" };
    if (pin.type == SMIE_PIN_PICTURE) more = MWireFromInput ? SMIE_Strings({ "picture_plasma", "picture_file", "picture_draw", "picture_tunnel", "picture_voxel", "raytracer", "picture_mix" }) : SMIE_Strings({ "picture_echo", "picture_mix", "picture_blur", "picture_at", "picture_follow" });
    if (pin.type >= SMIE_PIN_VALUES) {
      more.clear();
      for (int same=1; same>=0; same--) {                       // the ones that are made for the same kind first, and then the ones that take anything
        for (const auto& other : MDocument->library.getModules()) for (const SMIE_Pin& candidate : MWireFromInput ? other.second.outputs : other.second.inputs) {
          if ((candidate.type == pin.type) && (more.size() < 14) && (same ? (!pin.like.empty() && (candidate.like == pin.like)) : (candidate.like.empty() || pin.like.empty()))) more.push_back(other.first);
        }
      }
    }
    names.insert(names.end(),more.begin(),more.end());
    for (size_t i=0; i<names.size(); i++) if (std::find(names.begin(),names.begin() + i,names[i]) == names.begin() + i) addSuggestion(&items,names[i],pin,has_range,x,y);
    bool first = true;
    for (const std::string& group : SMIE_GetGroups(MDocument->library)) {
      SMIE_MenuItem item;
      item.title = SMIE_GetGroupTitle(group);
      item.line = first;
      for (const auto& other : MDocument->library.getModules()) {
        if (other.second.group == group) addSuggestion(&item.more,other.first,pin,has_range,x,y);
      }
      if (item.more.empty()) continue;
      items.push_back(item);
      first = false;
    }
    MApp->openPopup(MMouse.x,MMouse.y,items);
  }

  //----------

  // a spectrum can only be connected to a spectrum, and a picture to a picture

  static bool fits(const SMIE_Pin& APin, const SMIE_Pin& AOther) {
    return SMIE_CanConnect(APin.type,AOther.type);
  }

  // APin: where the wire comes from. ASetRange: a knob gets the range of the param, and the value it has now

  void addSuggestion(SMIE_MenuItems* AItems, const std::string& AModule, const SMIE_Pin& APin, bool ASetRange, double AXpos, double AYpos) {
    const SMIE_Module* module = MDocument->library.find(AModule);
    if (!module) return;
    const SMIE_Pins& pins = MWireFromInput ? module->outputs : module->inputs;
    if (pins.empty()) return;
    size_t best = 0;                    // the same name is best, then the same type
    for (size_t i=pins.size(); i-- > 0; ) if (pins[i].type == APin.type) best = i;
    for (size_t i=0; i<pins.size(); i++) if (!MWireFromInput && (APin.type == SMIE_PIN_PARAM) && (pins[i].type == SMIE_PIN_SIGNAL)) { best = i; break; }
    int same = SMIE_Module::findPin(pins,APin.name);
    if ((same >= 0) && fits(pins[same],APin)) best = same;
    if (!fits(pins[best],APin)) return;
    SMIE_Wire wire;
    if (MWireFromInput) wire = { "", pins[best].name, MWireNode, MWirePin };
    else wire = { MWireNode, MWirePin, "", pins[best].name };
    std::vector<SMIE_Value> values;
    if (ASetRange) values = SMIE_Document::getRangeValues(AModule,APin,APin.value);
    double x = round(AXpos - 25.0);
    double y = round(AYpos - (MWireFromInput ? 90.0 : 0.0));
    SMIE_MenuItem item;
    item.title = AModule;
    item.about = module->about;
    item.run = [this,AModule,x,y,wire,values]() { MDocument->addConnected(AModule,x,y,wire,values); };
    AItems->push_back(item);
  }

  //----------

  void openMenu() {
    const NodeBox* node = findMouseNode();
    if (node && node->edge) {
      const PinBox* pin = nullptr;
      if (!findMousePin(&node,&pin)) return;
      std::string container = node->name;
      std::string name = pin->name;
      SMIE_MenuItem item;
      item.title = "Remove " + name;
      item.about = "remove this pin from the container, and the wires to it";
      item.run = [this,container,name]() { MDocument->removePin(container,name); };
      MApp->openPopup(MMouse.x,MMouse.y,{ item });
      return;
    }
    if (node) {
      if (!MDocument->isSelected(node->name)) MDocument->select(node->name);
      SMIE_Strings names = { "edit.cut", "edit.copy", "edit.duplicate", "edit.delete", "module.small", "module.show", "module.show_picture", "container.pack" };
      if (MDocument->isContainer(MDocument->getSelected())) names.insert(names.end(),{ "container.open", "container.unpack", "container.save" });
      else names.insert(names.end(),{ "module.edit", "module.copy", "module.uses", "module.setup" });
      MApp->openPopup(MMouse.x,MMouse.y,MApp->makeItems(names));
      return;
    }
    double x = round((MMouse.x - getRect().x) / Z() - MOffset.x);
    double y = round((MMouse.y - getRect().y) / Z() - MOffset.y);
    SMIE_MenuItems items;
    for (const std::string& group : SMIE_GetGroups(MDocument->library)) {
      SMIE_MenuItem part;
      part.title = SMIE_GetGroupTitle(group);
      for (const auto& module : MDocument->library.getModules()) {
        if (module.second.group != group) continue;
        std::string name = module.first;
        SMIE_MenuItem item;
        item.title = name;
        item.about = module.second.about;
        item.run = [this,name,x,y]() { MDocument->addNode(name,x,y); };
        part.more.push_back(item);
      }
      if (!part.more.empty()) items.push_back(part);
    }
    SMIE_MenuItem part;
    part.title = "containers";
    for (const std::string& name : MDocument->listContainers()) {
      SMIE_MenuItem item;
      item.title = name;
      item.about = MDocument->getGraphInfo("containers/" + name).about;
      item.run = [this,name,x,y]() { MDocument->addContainer(name,x,y); };
      part.more.push_back(item);
    }
    if (!part.more.empty()) items.push_back(part);
    bool first = true;
    for (SMIE_MenuItem item : MApp->makeItems({ "edit.paste", "edit.select_all", "view.show_all", "container.leave" })) {
      item.line = first;
      first = false;
      items.push_back(item);
    }
    MApp->openPopup(MMouse.x,MMouse.y,items);
  }

  //----------

  // from the browser. the mouse holds it by the title

  void drop() override {
    findDrop(true);
    if (MDropPlace.type != SMIE_DROP_NOTHING) { useDrop(); return; }
    double x = (MMouse.x - getRect().x) / Z() - MOffset.x;
    double y = (MMouse.y - getRect().y) / Z() - MOffset.y;
    MApp->drag.drop(round(x - 40.0),round(y - 10.0));
  }

//------------------------------
private: // modules that are dropped on something. see graph/smie_drop.h
//------------------------------

  // the one that is on its way in: from the list, or one in the graph that has no wires yet

  bool getDragged(SMIE_Document::SMIE_DropKind* AKind, std::string* AName) {
    if (!MApp->drag.module.empty()) {
      *AKind = MApp->drag.is_container ? SMIE_Document::DROP_CONTAINER : SMIE_Document::DROP_MODULE;
      *AName = MApp->drag.module;
      return true;
    }
    if ((MAction != MOVE_NODE) || !MHasMoved || (MDocument->selection.size() != 1)) return false;
    *AKind = SMIE_Document::DROP_NODE;
    *AName = MDocument->selection[0];
    for (const SMIE_Wire& wire : MDocument->graph.wires) {
      if (((wire.from_node == *AName) || (wire.to_node == *AName)) && (MDocument->graph.getScope(wire) == MDocument->scope)) return false;
    }
    return true;
  }

  // sets MDropPlace to what is under the mouse, if the module can be used there

  // AIsLast: the button was let go, and the mouse is here

  void findDrop(bool AIsLast=false) {
    MDropPlace = SMIE_DropPlace();
    SMIE_Document::SMIE_DropKind kind;
    std::string name;
    if (!getDragged(&kind,&name)) { MDropWhat = ""; return; }
    bool is_new = (kind != SMIE_Document::DROP_NODE);
    if (is_new && !AIsLast) {                             // the panel with the list has the mouse
      if (MApp->over.panel != this) { MDropWhat = ""; leave(); return; }
      MMouse = SAT_Point(MApp->over.x,MApp->over.y);
    }
    SMIE_DropPlace place;
    const NodeBox* node = nullptr;
    const PinBox* pin = nullptr;
    if (is_new && findMousePin(&node,&pin)) {
      place.type = SMIE_DROP_PIN;
      place.node = node->name;
      place.pin = pin->name;
      place.is_input = pin->is_input;
    }
    else {
      node = nullptr;
      for (const NodeBox& box : MBoxes) if (isHover(box.rect) && (is_new || (box.name != name))) node = &box;
      if (node && is_new && !node->edge) {
        place.type = SMIE_DROP_MODULE;
        place.node = node->name;
      }
      if (!node && findMouseWire(&place.wire)) place.type = SMIE_DROP_WIRE;
    }
    if (place.type == SMIE_DROP_NOTHING) { MDropWhat = ""; return; }

    // it is tried only once for each place

    std::string what = std::to_string((int)kind) + " " + name + " " + std::to_string((int)place.type) + " " + place.node + "." + place.pin + (place.is_input ? " in " : " out ") +
      place.wire.from_node + "." + place.wire.from_pin + " " + place.wire.to_node + "." + place.wire.to_pin;
    if ((what != MDropWhat) || (MDropRevision != MDocument->revision)) {
      MDropResult = MDocument->tryDrop(kind,name,place,&MDropAfter);
      MDropWhat = what;
      MDropRevision = MDocument->revision;
    }
    if (MDropResult.error.empty()) MDropPlace = place;
  }

  // the closest one, if it is close enough

  bool findMouseWire(SMIE_Wire* AWire) {
    double best = fmax(9.0 * Z(),S(7));
    bool found = false;
    for (const SMIE_Wire& wire : MDocument->graph.wires) {
      if (MDocument->graph.getScope(wire) != MDocument->scope) continue;
      SAT_Point p1, p2;
      SMIE_PinType type;
      if (!findWireEnds(wire,&p1,&p2,&type)) continue;
      double bend, side;
      findBend(p1,p2,&bend,&side);
      SAT_Point a = p1;
      for (int i=1; i<=48; i++) {
        SAT_Point b = getCurvePoint(p1,p2,bend,side,i / 48.0);
        double dx = b.x - a.x, dy = b.y - a.y;
        double length = dx * dx + dy * dy;
        double t = (length > 0.0) ? fmin(fmax(((MMouse.x - a.x) * dx + (MMouse.y - a.y) * dy) / length,0.0),1.0) : 0.0;
        double distance = hypot(MMouse.x - a.x - dx * t,MMouse.y - a.y - dy * t);
        if (distance < best) { best = distance; *AWire = wire; found = true; }
        a = b;
      }
    }
    return found;
  }

  //----------

  // what will be changed is lit up, and the line at the bottom says how

  void drawDrop() {
    if (MDropWhat.empty()) return;
    if (MDropPlace.type == SMIE_DROP_NOTHING) { MApp->hint = MDropResult.error; return; }
    double z = Z();
    std::string lost = MDropResult.lost.empty() ? "" : ". no place for " + SMIE_Document::listNames(MDropResult.lost);
    if (MDropPlace.type == SMIE_DROP_MODULE) {
      const NodeBox* box = findBox(MDropPlace.node);
      if (!box) return;
      SAT_Color color = SMIE_ColorSignal;
      frame(box->rect,color,3.0 * z,4.0 * z);
      color.a = 0.2;
      fill(box->rect,color,4.0 * z);
      MApp->hint = "Takes the place of " + MDropPlace.node + lost;
      return;
    }

    // wires that would go to the module, as far as they are here now

    for (const SMIE_Wire& wire : MDocument->graph.wires) {
      if (MDocument->graph.getScope(wire) != MDocument->scope) continue;
      const SMIE_Wire* after = MDropAfter.findInputWire(wire.to_node,wire.to_pin);
      if (after && (after->from_node == wire.from_node) && (after->from_pin == wire.from_pin)) continue;
      SAT_Point p1, p2;
      SMIE_PinType type;
      if (!findWireEnds(wire,&p1,&p2,&type)) continue;
      double bend, side;
      findBend(p1,p2,&bend,&side);
      MPainter->setDrawColor(SMIE_ColorText);
      MPainter->setLineWidth(4.0 * z);
      MPainter->drawCurveBezier(p1.x,p1.y,p2.x,p2.y,p1.x + side,p1.y + bend,p2.x + side,p2.y - bend);
    }
    std::string ends;
    for (const SMIE_Wire& wire : MDropAfter.wires) {        // and the pins it is connected to
      bool from = (wire.from_node == MDropResult.name);
      if ((from == (wire.to_node == MDropResult.name)) || (MDropAfter.getScope(wire) != MDocument->scope)) continue;
      const PinBox* pin = from ? findPin(wire.to_node,wire.to_pin,true) : findPin(wire.from_node,wire.from_pin,false);
      if (!pin) continue;
      MPainter->setFillColor(SMIE_ColorText);
      MPainter->fillCircle(pin->point.x,pin->point.y,6.0 * z);
      ends += (ends.empty() ? "" : ", ") + (from ? wire.from_pin + " to " + wire.to_node + "." + wire.to_pin : wire.from_node + "." + wire.from_pin + " to " + wire.to_pin);
    }
    MApp->hint = (MDropResult.between ? "Goes in between: " : "Is connected: ") + ends;
  }

  //----------

  // it is done when the graph is drawn the next time, because only then is it known how large the module is

  void useDrop() {
    if (!getDragged(&MDropKind,&MDropName)) return;
    MDropNext = MDropPlace;
    MDropMouse = MMouse;
    MDropPlace = SMIE_DropPlace();
    MDropWhat = "";
  }

  void finishDrop() {
    if (MDropNext.type == SMIE_DROP_NOTHING) return;
    SMIE_DropPlace place = MDropNext;
    MDropNext = SMIE_DropPlace();
    const NodeBox* box = (place.type == SMIE_DROP_MODULE) ? findBox(place.node) : nullptr;
    SAT_Rect old = box ? box->rect : SAT_Rect(0,0,0,0);
    MDocument->drop(MDropKind,MDropName,place,[this,place,old](const std::string& ANode) { arrange(ANode,place,old); });
    layout();
  }

  //----------

  // a module that was in the graph already. false: it was just moved

  bool dropMoved() {
    MAction = MOVE_NODE;
    findDrop();
    bool found = (MDropPlace.type == SMIE_DROP_WIRE);
    if (found) useDrop();
    MAction = NOTHING;
    return found;
  }

  //----------

  // finds a place for a module that was just put in, and makes room for it

  void arrange(const std::string& ANode, const SMIE_DropPlace& APlace, SAT_Rect AOld) {
    double z = Z();
    double gap = 30.0 * z;
    layout();
    const NodeBox* box = findBox(ANode);
    SMIE_Node* node = &MDocument->graph.nodes[MDocument->graph.findNode(ANode)];
    if (!box) return;
    SAT_Rect rect = box->rect;

    if (APlace.type == SMIE_DROP_MODULE) {                // what is below or beside the old one stays as far from it
      pushAway(ANode,rect,AOld.x2(),AOld.y2());
      return;
    }

    const PinBox* pin = (APlace.type == SMIE_DROP_PIN) ? findPin(APlace.node,APlace.pin,APlace.is_input) : nullptr;
    if (MDropKind != SMIE_Document::DROP_NODE) {
      rect.x = MDropMouse.x - rect.w * 0.5;
      rect.y = MDropMouse.y - rect.h * 0.5;
    }
    if (pin) rect.y = APlace.is_input ? pin->point.y - gap - rect.h : pin->point.y + gap;

    // below what it gets its sound from. if there is too little room, the rest is moved down

    double above = -1e9, below = 1e9;
    for (const SMIE_Wire& wire : MDocument->graph.wires) {
      if (MDocument->graph.getScope(wire) != MDocument->scope) continue;
      const PinBox* from = (wire.to_node == ANode) ? findPin(wire.from_node,wire.from_pin,false) : nullptr;
      const PinBox* to = (wire.from_node == ANode) ? findPin(wire.to_node,wire.to_pin,true) : nullptr;
      if (from) above = fmax(above,from->point.y);
      if (to) below = fmin(below,to->point.y);
    }
    if ((above > -1e9) && (below < 1e9) && (above < below)) {
      if (rect.y + rect.h + gap > below) rect.y = below - gap - rect.h;
      if (rect.y < above + gap) rect.y = above + gap;
      double lack = rect.y + rect.h + gap - below;
      if (lack > 0.0) {
        moveBelow(ANode,below - 1.0,lack);
        layout();
      }
    }

    // beside the others

    double step = 10.0 * z;
    for (int i=0; i<200; i++) {
      SAT_Rect test = rect;
      test.x += step * ((i & 1) ? (i + 1) / 2 : -(i / 2));
      if (isFree(ANode,test,10.0 * z)) { rect = test; break; }
    }
    node = &MDocument->graph.nodes[MDocument->graph.findNode(ANode)];
    box = findBox(ANode);                                 // an icon isn't at the corner
    node->xpos = round(node->xpos + (rect.x - box->rect.x) / z);
    node->ypos = round(node->ypos + (rect.y - box->rect.y) / z);
  }

  bool isFree(const std::string& ANode, SAT_Rect ARect, double AMargin) const {
    for (const NodeBox& box : MBoxes) {
      if (box.edge || (box.name == ANode)) continue;
      SAT_Rect r = box.rect;
      if ((r.x < ARect.x2() + AMargin) && (r.x2() + AMargin > ARect.x) && (r.y < ARect.y2() + AMargin) && (r.y2() + AMargin > ARect.y)) return false;
    }
    return true;
  }

  void moveBelow(const std::string& ANode, double AFrom, double ALength) {
    for (const NodeBox& box : MBoxes) {
      if (box.edge || (box.name == ANode) || (box.rect.y < AFrom)) continue;
      MDocument->graph.nodes[MDocument->graph.findNode(box.name)].ypos += (float)ceil(ALength / Z());
    }
  }

  // it is larger than the one that was there. ARight, ABottom: how far the old one went

  void pushAway(const std::string& ANode, SAT_Rect ARect, double ARight, double ABottom) {
    double margin = 10.0 * Z();
    double lack = 0.0, from = 1e9;
    for (NodeBox& box : MBoxes) {
      if (box.edge || (box.name == ANode) || (box.rect.y < ABottom) || (box.rect.x > ARect.x2() + margin) || (box.rect.x2() + margin < ARect.x)) continue;
      double room = fmin(box.rect.y - ABottom,30.0 * Z());
      if (ARect.y2() + room > box.rect.y) { lack = fmax(lack,ARect.y2() + room - box.rect.y); from = fmin(from,box.rect.y); }
    }
    if (lack > 0.0) { moveBelow(ANode,from,lack); layout(); }
    lack = 0.0;
    from = 1e9;
    for (NodeBox& box : MBoxes) {
      if (box.edge || (box.name == ANode) || (box.rect.x < ARight) || (box.rect.y > ARect.y2()) || (box.rect.y2() < ARect.y)) continue;
      double room = fmin(box.rect.x - ARight,margin);
      if (ARect.x2() + room > box.rect.x) { lack = fmax(lack,ARect.x2() + room - box.rect.x); from = fmin(from,box.rect.x); }
    }
    if (lack <= 0.0) return;
    for (NodeBox& box : MBoxes) {
      if (box.edge || (box.name == ANode) || (box.rect.x < from)) continue;
      MDocument->graph.nodes[MDocument->graph.findNode(box.name)].xpos += (float)ceil(lack / Z());
    }
  }

  //----------

  // what is under the mouse stays there

  void mouseWheel(double ASteps) override {
    if (!MPictureNode.empty()) return;
    if (MAction == NOTHING) for (const NodeBox& box : MBoxes) for (const FaceBox& face : box.faces) {       // or a picture that wants it
      if (!face.is_view || !isHover(face.rect) || !MDocument->hasMouse(box.name,"mouse_wheel")) continue;
      MPictureNode = box.name;
      MPictureRect = face.rect;
      MPicture.turn(getPictureX(),getPictureY(),(float)ASteps,false,false);
      sendPicture();
      MPictureNode = "";
      MDocument->endEdit();
      return;
    }
    double factor = pow(1.1,ASteps);
    SAT_Rect rect = getRect();
    double before = Z();
    MZoom *= factor;
    if (MZoom < SMIE_MIN_ZOOM) MZoom = SMIE_MIN_ZOOM;
    if (MZoom > SMIE_MAX_ZOOM) MZoom = SMIE_MAX_ZOOM;
    double after = Z();
    MOffset.x += (MMouse.x - rect.x) * (1.0 / after - 1.0 / before);
    MOffset.y += (MMouse.y - rect.y) * (1.0 / after - 1.0 / before);
    MStart.x = MMouse.x + (MStart.x - MMouse.x) * after / before;      // when a box is being dragged, it begins at the same modules
    MStart.y = MMouse.y + (MStart.y - MMouse.y) * after / before;
  }

};

//----------------------------------------------------------------------
//
// modules that can be added
//
//----------------------------------------------------------------------

class SMIE_ModulesPanel
: public SMIE_BrowserPanel {

public:

  SMIE_ModulesPanel(SMIE_App* AApp)
  : SMIE_BrowserPanel(AApp) {
  }

  std::set<std::string>* getOpened() override { return &MApp->open_groups; }

  bool getGroupColor(const std::string& AGroup, SAT_Color* AColor) override {
    *AColor = SMIE_FrontTheme::hex(MDocument->getTheme(MApp->theme).getGroupColor(AGroup));
    return true;
  }

  //----------

  // a folder in modules/ is shown as a group of its own, after the others. unless it has the name of one: then it is that one

  void readItems(SMIE_BrowserItems* AItems) override {
    std::map<std::string,SMIE_BrowserItems> folders;
    const std::map<std::string,SMIE_Module>& modules = MDocument->library.getModules();
    for (const std::string& group : SMIE_GetGroups(MDocument->library)) {
      for (const auto& module : modules) {
        if (module.second.group != group) continue;
        std::string name = module.first;
        SMIE_BrowserItem item;
        item.title = name;
        item.group = SMIE_GetGroupTitle(group);
        item.words = item.group;
        if (!module.second.folder.empty()) item.group = module.second.folder;
        item.text  = module.second.about;
        item.file  = module.second.file;
        if (isYours("modules",item.file)) { item.own = item.file; item.place = "modules"; }
        item.use   = [this,name]() { MDocument->addNode(name,round(MDocument->center_x),round(MDocument->center_y)); };
        item.drop  = [this,name](float AXpos, float AYpos) { MDocument->addNode(name,AXpos,AYpos); };
        item.module = name;
        if (item.group == item.words) AItems->push_back(item);
        else folders[item.group].push_back(item);
      }
    }
    for (auto& folder : folders) {
      std::sort(folder.second.begin(),folder.second.end(),[](const SMIE_BrowserItem& AOne, const SMIE_BrowserItem& ATwo) { return AOne.title < ATwo.title; });
      AItems->insert(AItems->end(),folder.second.begin(),folder.second.end());
    }
    for (const std::string& name : MDocument->listContainers()) {
      SMIE_BrowserItem item;
      item.title = name;
      item.group = "containers";
      std::string file = MDocument->getFolders().find("containers",name + ".graph");
      if (isYours("containers",file)) item.own = file;
      item.text  = MDocument->getGraphInfo("containers/" + name).about;
      item.use   = [this,name]() { MDocument->addContainer(name,round(MDocument->center_x),round(MDocument->center_y)); };
      item.drop  = [this,name](float AXpos, float AYpos) { MDocument->addContainer(name,AXpos,AYpos); };
      item.module = name;
      item.is_container = true;
      AItems->push_back(item);
    }
  }

};

//----------------------------------------------------------------------
//
// inspector: the selected module, or the plugin itself
//
//----------------------------------------------------------------------

class SMIE_InspectorPanel
: public SMIE_ValuePanel {

private:

  double MYpos = 0.0;     // while drawing: where the next line goes

public:

  SMIE_InspectorPanel(SMIE_App* AApp)
  : SMIE_ValuePanel(AApp) {
  }

  //----------

  void draw() override {
    MWatched.clear();
    double top = beginScroll();
    MYpos = top + S(8);
    int node = MDocument->graph.findNode(MDocument->getSelected());
    if (MDocument->selection.size() > 1) drawSeveral();
    else if (node >= 0) drawNode(MDocument->graph.nodes[node]);
    else if (!MDocument->scope.empty()) drawContainer();
    else drawPlugin();
    MContentHeight = MYpos - top + S(16);
  }

//------------------------------
private:
//------------------------------

  SAT_Rect nextLine(double AHeight, double ASpace=4.0) {
    SAT_Rect rect = getRect();
    SAT_Rect line = SAT_Rect(rect.x + S(10),MYpos,rect.w - S(26),S(AHeight));      // the scroll bar is at the right
    MYpos += S(AHeight + ASpace);
    return line;
  }

  //----------

  // with a line above it, except at the top

  void drawHeading(const std::string& AText) {
    if (MYpos > getRect().y - MScroll + S(10)) {
      SAT_Rect line = nextLine(10,0);
      fill(SAT_Rect(line.x,line.y + S(4),line.w,S(1)),SMIE_ColorButton);
    }
    drawText(nextLine(20,4),AText,SMIE_ColorText,-1,S(14));
  }

  //----------

  void drawSeveral() {
    drawText(nextLine(14,10),std::to_string(MDocument->selection.size()) + " modules are selected",SMIE_ColorDim);
    for (const SMIE_MenuItem& item : MApp->makeItems({ "container.pack", "module.small", "module.show", "module.show_picture", "edit.duplicate", "edit.copy", "edit.delete" })) {
      drawButton(nextLine(22),item.title,item.run);
    }
  }

  //----------

  void drawNode(const SMIE_Node& ANode) {
    std::string name = ANode.name;
    drawText(nextLine(14),ANode.isContainer() ? "Container" : "Module: " + ANode.module,SMIE_ColorDim);
    drawEdit(nextLine(24,10),"node",name,[this,name](const std::string& AText) { MDocument->renameNode(name,AText); });
    const SMIE_Module* module = MDocument->findModule(ANode);
    if (!module) {
      drawText(nextLine(20,10),"this module is not installed",SMIE_ColorError);
    }
    else {
      for (const SMIE_Pin& pin : module->inputs) {
        if (pin.type == SMIE_PIN_PARAM) drawParam(ANode,pin,pin.name,true);
      }
      drawSignals(ANode,*module);
      for (const std::string& file : module->files) drawFile(ANode,*module,file);
      for (const SMIE_ModulePicture& picture : module->pictures) drawPictureFile(ANode,picture);
      if (!module->latencies.empty()) drawLatency(ANode,*module);
    }
    SMIE_Strings names = { "module.small", "module.show", "module.edit" };
    if (MDocument->hasPicture(ANode)) names.insert(names.begin() + 2,"module.show_picture");
    if (ANode.isContainer()) drawFast(ANode);
    if (ANode.isContainer()) names = { "module.small", "module.show", "container.open", "container.unpack", "container.save" };
    for (const SMIE_MenuItem& item : MApp->makeItems(names)) drawButton(nextLine(22),item.title,item.run,false,0,item.enabled);
    drawButton(nextLine(22),"Delete",[this]() { MDocument->removeSelected(); });
  }

  //----------

  // the signals that nothing is connected to. a number there is like a wire from something that never changes

  void drawSignals(const SMIE_Node& ANode, const SMIE_Module& AModule) {
    std::string node = ANode.name;
    bool is_first = true;
    for (const SMIE_Pin& pin : AModule.inputs) {
      std::string name = pin.name;
      if ((pin.type != SMIE_PIN_SIGNAL) || MDocument->graph.findInputWire(node,name)) continue;
      if (is_first) drawText(nextLine(14,2),"Signals without a wire",SMIE_ColorDim,-1,S(11));
      is_first = false;
      SAT_Rect line = nextLine(18,2);
      bool is_set = SMIE_Graph::hasValue(ANode,name);
      SAT_Rect box = SAT_Rect(line.x + line.w * 0.4,line.y,line.w * 0.6,line.h);
      drawText(SAT_Rect(line.x,line.y,line.w * 0.4 - S(4),line.h),name,is_set ? SMIE_ColorText : SMIE_ColorDim);
      drawEdit(box,"signal " + node + "." + name,formatSignal(ANode,pin),[this,node,name](const std::string& AText) { typeSignal(node,name,AText); });
      hint(line,describePin(node,pin,true) + "  (click to type a number. empty is as the module has it)");
    }
    if (!is_first) nextLine(4);
  }

  void typeSignal(const std::string& ANode, const std::string& APin, const std::string& AText) {
    std::string text = SMIE_Config::trim(AText);
    for (char& c : text) if (c == ',') c = '.';
    float value = 0.0f;
    int node = MDocument->graph.findNode(ANode);
    const SMIE_Pin* pin = findInput(ANode,APin);
    if ((node < 0) || !pin || (text == formatSignal(MDocument->graph.nodes[node],*pin))) return;
    if (text.empty()) MDocument->clearSignal(ANode,APin);
    else if (SMIE_ParseFloat(text,&value)) MDocument->setSignal(ANode,APin,value);
    else MDocument->fail("'" + AText + "' is not a number");
  }

  //----------

  // how late it is, for modules where it can be chosen

  void drawLatency(const SMIE_Node& ANode, const SMIE_Module& AModule) {
    auto format = [&AModule](float ASeconds) { return SMIE_FloatToText(ASeconds * 1000.0f) + " ms" + ((ASeconds == AModule.latency) ? ", as usual" : ""); };
    std::string name = ANode.name;
    float now = SMIE_Graph::getLatency(ANode,AModule);
    SMIE_MenuItems items;
    for (float seconds : AModule.latencies) {
      SMIE_MenuItem item;
      item.title = format(seconds);
      if (AModule.usesFile("fft")) item.about = "an fft of " + std::to_string(getFftSize(seconds)) + " samples at 48000 Hz";
      item.run = [this,name,seconds]() { MDocument->setLatency(name,seconds); };
      items.push_back(item);
    }
    SAT_Rect line = nextLine(22);
    hint(line,AModule.usesFile("fft") ? "how late the sound comes. longer: finer frequencies, better for deep and steady tones. shorter: better for drums and speech" : "how late the sound comes");
    drawButton(line,"Latency: " + format(now),[this,items]() { MApp->openPopup(MMouse.x,MMouse.y,items); });
  }

  static int getFftSize(float ASeconds) {
    int size = 16;
    while ((float)size * 2.0f <= ASeconds * 48000.0f) size *= 2;
    return size;
  }

  //----------

  // a sound file: which one it is, and a menu with the others

  void drawFile(const SMIE_Node& ANode, const SMIE_Module& AModule, const std::string& AFile) {
    std::string name = ANode.name, path = ANode.getFile(AFile);
    SAT_Rect line = nextLine(22);
    const bool is_image = AModule.isImageFile(AFile);
    if (path.empty()) hint(line,is_image ? "choose a .png or .jpg file. the ones in the folder pictures are in the menu" : "choose a .wav, .flac or .aiff file. the ones in the folder sounds are in the menu");
    else hint(line,path);
    drawButton(line,AFile + ": " + (path.empty() ? "none" : std::filesystem::path(path).filename().string()),[this,name,AFile]() {
      int node = MDocument->graph.findNode(name);
      const SMIE_Module* module = (node >= 0) ? MDocument->findModule(MDocument->graph.nodes[node]) : nullptr;
      if (module) MApp->openPopup(MMouse.x,MMouse.y,SMIE_MakeFileMenu(MApp,name,*module,AFile));
    });
  }

  //----------

  void drawPictureFile(const SMIE_Node& ANode, const SMIE_ModulePicture& APicture) {
    std::string name = ANode.name, path = ANode.getFile(APicture.name);
    if (path.empty()) path = APicture.path;
    SAT_Rect line = nextLine(22);
    hint(line,path.empty() ? "choose a .png or .jpg file. the ones in the folder pictures are in the menu" : path);
    drawButton(line,APicture.name + ": " + (path.empty() ? "none" : std::filesystem::path(path).filename().string()),[this,name,APicture]() {
      MApp->openPopup(MMouse.x,MMouse.y,SMIE_MakeModulePictureMenu(MApp,name,APicture));
    });
  }

  //----------

  // how many times it runs for each sample, and if it can be turned off

  void drawFast(const SMIE_Node& ANode) {
    std::string name = ANode.name;
    std::string title = (ANode.fast > 1) ? "Oversampling: " + std::to_string(ANode.fast) + "x" : "Oversampling: off";
    SAT_Rect line = nextLine(22);
    hint(line,"runs what is inside 2, 4 or 8 times as fast, so distortion sounds cleaner. it uses more of the processor");
    drawButton(line,title,[this,name]() { MDocument->changeFast(name); });
    line = nextLine(22);
    title = (ANode.can_switch == SMIE_SWITCH_NONE) ? "On and off: always on" : (ANode.can_switch == SMIE_SWITCH_PASS) ? "On and off: sound passes by" : "On and off: silent when off";
    hint(line,"gives it a param called on. when that is 0, what is inside isn't calculated, and the sound stops or goes past it");
    drawButton(line,title,[this,name]() { MDocument->changeSwitch(name); });
  }

  //----------

  // the one we are inside

  void drawContainer() {
    std::string name = MDocument->scope;
    const SMIE_Module box = MDocument->graph.nodes[MDocument->graph.findNode(name)].box;
    drawText(nextLine(14),"Inside the container",SMIE_ColorDim);
    drawEdit(nextLine(24,10),"container",name,[this,name](const std::string& AText) { MDocument->renameNode(name,AText); });
    drawFast(MDocument->graph.nodes[MDocument->graph.findNode(name)]);
    for (int side=0; side<2; side++) {
      const SMIE_Pins& pins = (side == 0) ? box.inputs : box.outputs;
      drawHeading((side == 0) ? "Pins in" : "Pins out");
      for (const SMIE_Pin& pin : pins) {
        std::string old = pin.name;
        SAT_Rect line = nextLine(20,4);
        SAT_Rect button = SAT_Rect(line.x2() - S(20),line.y,S(20),line.h);
        line.w -= S(24);
        hint(line,describePin(name,pin,side == 0));
        if (pins.size() > 1) {
          drawArrow(SAT_Rect(line.x,line.y,S(15),line.h),true,[this,name,old]() { MDocument->movePin(name,old,-1); });
          drawArrow(SAT_Rect(line.x + S(17),line.y,S(15),line.h),false,[this,name,old]() { MDocument->movePin(name,old,1); });
          line.x += S(35);
          line.w -= S(35);
        }
        if ((side == 0) && (pin.type == SMIE_PIN_PARAM)) {
          SAT_Rect face = SAT_Rect(line.x2() - S(48),line.y,S(48),line.h);
          line.w -= S(52);
          drawButton(face,pin.face,[this,name,old]() { MDocument->changeFace(name,old); });
        }
        drawEdit(line,"pin " + old,old,[this,name,old](const std::string& AText) { MDocument->renamePin(name,old,AText); });
        drawButton(button,"x",[this,name,old]() { MDocument->removePin(name,old); });
      }
      drawText(nextLine(14,2),(side == 0) ? "drag from an input to the" : "drag from an output to the",SMIE_ColorDim);
      drawText(nextLine(14,14),(side == 0) ? "box called 'in' to make one" : "box called 'out' to make one",SMIE_ColorDim);
    }
    for (const SMIE_MenuItem& item : MApp->makeItems({ "container.leave" })) drawButton(nextLine(22),item.title,item.run);
  }

  //----------

  void drawPlugin() {
    SMIE_PluginInfo* info = &MDocument->graph.info;
    drawText(nextLine(14),"Plugin name",SMIE_ColorDim);
    drawEdit(nextLine(24,10),"name",info->name,[this](const std::string& AText) {
      MDocument->renamePlugin(AText);
    });
    drawText(nextLine(14),"Made by",SMIE_ColorDim);
    drawEdit(nextLine(24,10),"vendor",info->vendor,[this,info](const std::string& AText) {
      info->vendor = AText;
      MDocument->changed("",false);
    });
    if (MDocument->graph.isNoteEffect(MDocument->library)) {
      drawText(nextLine(22,4),"Type: only notes, no sound",SMIE_ColorDim);
      if (MDocument->graph.hasMidiIn(MDocument->library)) {
        SAT_Rect line = nextLine(22,10);
        hint(line,"pitch bend, pressure and controllers that nothing in the graph uses. they can go to the instrument after it, or stop here");
        drawButton(line,info->pass ? "Other midi: goes through" : "Other midi: stops here",[this,info]() {
          info->pass = !info->pass;
          MDocument->changed();
        });
      }
    }
    else if (MDocument->graph.isSynth(MDocument->library)) drawText(nextLine(22,4),"Type: instrument, it plays notes",SMIE_ColorDim);
    else drawButton(nextLine(22,12),(info->type == "generator") ? "Type: generator" : "Type: effect",[this,info]() {
      info->type = (info->type == "generator") ? "effect" : "generator";
      MDocument->changed("",false);
    });
    drawButton(nextLine(22,10),"Colors: " + (info->theme.empty() ? "dark" : info->theme),[this,info]() {
      MApp->openThemes(info->theme.empty() ? "dark" : info->theme,[this](const std::string& AName) { MDocument->setFrontTheme(AName); });
    });
    if (MDocument->graph.hasNotes(MDocument->library)) {
      std::string mode = info->mode;
      std::string title = (mode == "poly") ? "Plays: several notes" : (mode == "mono") ? "Plays: one note" : "Plays: one note, legato";
      drawButton(nextLine(22,10),title,[this,info,mode]() {
        info->mode = (mode == "poly") ? "mono" : (mode == "mono") ? "legato" : "poly";
        MDocument->changed();
      });
      if (mode == "poly") drawText(nextLine(14),"Voices (notes at the same time)",SMIE_ColorDim);
      if (mode == "poly") drawEdit(nextLine(24,10),"voices",std::to_string(info->voices),[this,info](const std::string& AText) {
        float value = 0.0f;
        if (!SMIE_ParseFloat(AText,&value) || (value < 1.0f) || (value > SMIE_MAX_VOICES)) {
          MDocument->fail("voices is a number from 1 to " + std::to_string(SMIE_MAX_VOICES));
          return;
        }
        info->voices = (int)value;
        MDocument->changed();
      });
    }
    drawHeading("Export");
    std::string automatic = "smie." + SMIE_CodeGenerator::makePrefix(info->name);
    std::string id = info->id.empty() ? automatic : info->id;
    drawInfo("Id, different for every plugin","id",id,[info,automatic](const std::string& AText) { info->id = (AText == automatic) ? "" : AText; });
    drawInfo("Version","version",info->version,[info](const std::string& AText) { info->version = AText; });
    drawInfo("Web page","url",info->url,[info](const std::string& AText) { info->url = AText; });
    drawInfo("Description","description",info->description,[info](const std::string& AText) { info->description = AText; });
    drawHeading("Knobs");
    if (MDocument->graph.knobs.empty()) {
      drawText(nextLine(14,2),"select a module, and click",SMIE_ColorDim);
      drawText(nextLine(14,2),"'knob' to put one here",SMIE_ColorDim);
    }
    for (size_t i=0; i<MDocument->graph.knobs.size(); i++) {
      const SMIE_Knob& knob = MDocument->graph.knobs[i];
      const SMIE_Pin* pin = MDocument->getKnobPin(i);
      if (!pin) continue;
      drawEdit(nextLine(20,2),"knob" + std::to_string(i),knob.title,[this,i](const std::string& AText) {
        if (AText.empty() || (i >= MDocument->graph.knobs.size())) return;
        MDocument->graph.knobs[i].title = AText;
        MDocument->changeKnobs();
      });
      drawParam(MDocument->graph.nodes[MDocument->graph.findNode(knob.node)],*pin,knob.node,false);
    }
  }

  //----------

  void drawInfo(const std::string& ATitle, const std::string& AName, const std::string& AText, std::function<void(const std::string&)> ASet) {
    drawText(nextLine(14),ATitle,SMIE_ColorDim);
    drawEdit(nextLine(24,10),AName,AText,[this,ASet](const std::string& ANew) {
      ASet(ANew);
      MDocument->changed("",false);
    });
  }

  //----------

  void drawParam(const SMIE_Node& ANode, const SMIE_Pin& AModulePin, const std::string& ALabel, bool AKnobButton) {
    const SMIE_Pin& APin = MDocument->getShownPin(ANode.name,AModulePin);
    std::string node = ANode.name;
    std::string name = APin.name;
    SAT_Rect label = nextLine(15,1);
    const SMIE_Wire* wire = MDocument->graph.findInputWire(node,name);
    if (wire) {
      float value = 0.0f;
      std::string text = getWatched(node,name,&value) ? formatPin(APin,value) + (APin.unit.empty() ? "" : " " + APin.unit) : "-";
      drawText(SAT_Rect(label.x,label.y,label.w * 0.6,label.h),ALabel,SMIE_ColorDim);
      drawText(SAT_Rect(label.x + label.w * 0.6,label.y,label.w * 0.4,label.h),text,SMIE_ColorDim,1,S(11));
      drawText(nextLine(14,8),"from " + wire->from_node + "." + wire->from_pin,SMIE_ColorDim,-1,S(11));
      hint(SAT_Rect(label.x,label.y,label.w,S(32)),describePin(node,APin,true));
      return;
    }
    if (AKnobButton) {
      SAT_Rect button = SAT_Rect(label.x2() - S(36),label.y,S(36),S(15));
      bool is_knob = (MDocument->findKnob(node,name) >= 0);
      fill(button,is_knob ? SMIE_ColorParam : (isHover(button) ? SMIE_ColorHover : SMIE_ColorButton),S(3));
      drawText(button,"knob",is_knob ? SMIE_ColorBack : SMIE_ColorDim,0,S(10));
      addArea(button,[this,node,name]() { MDocument->toggleKnob(node,name); });
      label.w -= S(42);
    }
    float value = SMIE_Graph::getValue(ANode,APin);
    hint(label,describePin(node,APin,true));
    if (AKnobButton) drawText(label,ALabel,SMIE_ColorText);
    else {                                                // in the list of knobs it is the module
      SAT_Rect where = SAT_Rect(label.x,label.y,fmin(textWidth(ALabel,S(12)) + S(2),label.w * 0.4),label.h);
      drawText(where,ALabel,isHover(where) ? SMIE_ColorSignal : SMIE_ColorDim);
      hint(where,ALabel + ": click to see this module in the graph");
      addArea(where,[this,node]() { MApp->showPanel("graph"); MDocument->showNode(node); });
    }
    drawValue(SAT_Rect(label.x + label.w * 0.4,label.y,label.w * 0.6,label.h),node,APin,value,1);
    SAT_Rect bar = nextLine(10,12);
    bool active = (MDragNode == node) && (MDragPin == name);
    fill(bar,SMIE_ColorBack,S(3));
    SAT_Rect done = bar;
    done.w *= SMIE_ValueToKnob(APin,value);
    if (done.w > S(2)) fill(done,(active || isHover(bar)) ? SMIE_ColorSignal : SMIE_ColorLine,S(3));
    SMIE_Pin pin = APin;
    addArea(bar,[this,node,pin,value,bar]() { startDrag(node,pin,value,bar.w,false); });
  }

};

//----------------------------------------------------------------------

// writing modules. only when there is a text editor

class SMIE_ModuleActions {

public:

  static void add(SMIE_App* AApp) {
    std::function<bool()> one = [AApp]() { return findFile(AApp) != ""; };
    AApp->actions.add({ "module.new",  "New module",     "Module", "Ctrl+M", [AApp]() { newModule(AApp); } });
    AApp->actions.add({ "module.edit", "Edit module",    "Module", "Enter",  [AApp]() { AApp->open_text(findFile(AApp),0); }, one });
    AApp->actions.add({ "module.copy", "Make a variant", "Module", "",       [AApp]() { copyModule(AApp); }, one });
    AApp->actions.add({ "module.uses", "Edit the units it uses", "Module", "",    [AApp]() {
      for (const std::string& file : findShared(AApp)) AApp->open_text(file,0);
    }, [AApp]() { return AApp->open_text && !findShared(AApp).empty(); } });
    AApp->actions.add({ "module.setup", "Open its setup", "Module", "",      [AApp]() { AApp->document.open(findSetup(AApp)); }, [AApp]() { return findSetup(AApp) != ""; } });
  }

private:

  // the small graph in the manual, with the selected module

  static std::string findSetup(SMIE_App* AApp) {
    int node = AApp->document.graph.findNode(AApp->document.getSelected());
    return (node >= 0) ? AApp->document.findSetup(AApp->document.graph.nodes[node].module) : "";
  }

  // the .mod file of the selected module, or empty

  static std::string findFile(SMIE_App* AApp) {
    int node = AApp->document.graph.findNode(AApp->document.getSelected());
    const SMIE_Module* module = (node >= 0) ? AApp->document.findModule(AApp->document.graph.nodes[node]) : nullptr;
    return module ? module->file : "";
  }

  //----------

  // the files with functions it shares with other modules

  static SMIE_Strings findShared(SMIE_App* AApp) {
    SMIE_Strings files;
    int node = AApp->document.graph.findNode(AApp->document.getSelected());
    const SMIE_Module* module = (node >= 0) ? AApp->document.findModule(AApp->document.graph.nodes[node]) : nullptr;
    if (!module) return files;
    for (const std::string& name : AApp->document.library.getUnits(*module)) {
      const SMIE_Shared* shared = AApp->document.library.findShared(name);
      if (shared) files.push_back(shared->file);
    }
    return files;
  }

  //----------

  static void newModule(SMIE_App* AApp) {
    AApp->new_text("new module",
      "# what it does\n"
      "\n"
      "module my_module\n"
      "in signal in\n"
      "in param amount = 1 min 0 max 2\n"
      "out signal out\n"
      "state:\n"
      "    float last;\n"
      "sample:\n"
      "    s.last = in * amount;\n"
      "    out = s.last;\n",
      AApp->document.getFolders().get("modules"),"my_module");
  }

  //----------

  // the same text with another name

  static void copyModule(SMIE_App* AApp) {
    std::string file = findFile(AApp);
    std::string old = AApp->document.graph.nodes[AApp->document.graph.findNode(AApp->document.getSelected())].module;
    std::string text;
    if (!SMIE_ReadFile(file,&text)) { AApp->document.fail(file + ": can't read file"); return; }
    std::string name;
    for (int i=2; name.empty() || AApp->document.library.find(name); i++) name = old + "_" + std::to_string(i);
    std::stringstream stream(text);
    std::string line, result;
    bool found = false;
    while (std::getline(stream,line)) {
      SMIE_Strings words = SMIE_Config::splitWords(line);
      if (!found && (words.size() >= 2) && (words[0] == "module")) {
        line = "module " + name;
        found = true;
      }
      result += line + "\n";
    }
    AApp->new_text("variant of " + old,result,AApp->document.getFolders().get("modules"),name);
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupGraph(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;

  AApp->addPanel("graph","Graph",new SMIE_GraphPanel(AApp));
  SMIE_ModulesPanel* modules = new SMIE_ModulesPanel(AApp);
  AApp->addPanel("modules","Modules",modules);
  SMIE_InspectorPanel* inspector = new SMIE_InspectorPanel(AApp);
  AApp->addPanel("inspector","Inspector",inspector);

  std::function<bool()> any = [document]() { return !document->selection.empty(); };
  std::function<void()> copy = [AApp,document]() { AApp->clipboard->setText(document->copySelected()); };
  AApp->actions.add({ "edit.cut",        "Cut",        "Edit", "Ctrl+X", [document,copy]() { copy(); document->removeSelected(); }, any, nullptr, true });
  AApp->actions.add({ "edit.copy",       "Copy",       "Edit", "Ctrl+C", copy, any });
  AApp->actions.add({ "edit.paste",      "Paste",      "Edit", "Ctrl+V", [AApp,document]() {
    std::string text = AApp->clipboard->getText();
    if (text.compare(0,10,"smie-graph") == 0) document->paste(text,30.0f);
    else document->fail("there is no module to paste");
  } });
  AApp->actions.add({ "edit.duplicate",  "Duplicate",  "Edit", "Ctrl+D", [document]() { document->paste(document->copySelected(),30.0f); }, any });
  AApp->actions.add({ "edit.delete",     "Delete",     "Edit", "Delete", [document]() { document->removeSelected(); }, any });
  AApp->actions.add({ "edit.select_all", "Select all", "Edit", "Ctrl+A", [document]() { document->selectAll(); } });
  AApp->actions.add({ "view.show_all",   "Show the whole graph", "View", "F", [document]() { document->show_all = true; } });
  AApp->actions.add({ "module.find", "Find a module", "Edit", "Ctrl+B", [AApp,modules]() { AApp->showPanel("modules"); modules->startSearch(); } });
  AApp->actions.add({ "module.show", "Show all, main or no knobs", "View", "K", [document]() { document->toggleShown(); }, any });
  AApp->actions.add({ "module.show_picture", "Show or hide pictures", "View", "Shift+K", [document]() { document->togglePicture(); }, [document]() { return document->canTogglePicture(); } });
  AApp->actions.add({ "module.small", "Small or large", "View", "L", [document]() { document->toggle_small = true; document->revision++; }, any });
  AApp->actions.bind("Backspace","edit.delete");

  std::function<bool()> container = [document]() { return document->isContainer(document->getSelected()); };
  AApp->actions.add({ "container.pack",   "Put in a container",  "Container", "Ctrl+G",       [document]() { document->packSelected(); }, any });
  AApp->actions.add({ "container.unpack", "Take out of it",      "Container", "Ctrl+Shift+G", [document]() { document->unpackSelected(); }, container });
  AApp->actions.add({ "container.open",   "Open container",      "Container", "Ctrl+Enter",   [document]() { document->openContainer(document->getSelected()); }, container });
  AApp->actions.add({ "container.leave",  "Leave container",     "Container", "Escape",       [document]() { document->leaveContainer(); }, [document]() { return !document->scope.empty(); } });
  AApp->actions.add({ "container.save",   "Save for other graphs", "Container", "",           [document]() { document->saveContainer(); }, container });
  AApp->after_setup.push_back([AApp]() { if (AApp->open_text) SMIE_ModuleActions::add(AApp); });
}

//----------------------------------------------------------------------
#endif
