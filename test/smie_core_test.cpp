/*
  configs, actions and layouts, without a window
*/

#include <cstdio>
#include <fstream>
#include <unistd.h>
#include "core/smie_actions.h"
#include "core/smie_file_list.h"
#include "core/smie_layout.h"
#include "core/smie_text_edit.h"
#include "core/smie_text_buffer.h"
#include "core/smie_highlight.h"
#include "core/smie_hardware_knobs.h"
#include "standalone/smie_mpe.h"
#include "standalone/smie_daw_mode.h"

static int failed = 0;
static int passed = 0;

static void check(bool AOk, const char* AText, int ALine) {
  if (AOk) { passed++; return; }
  failed++;
  printf("FAILED: line %i: %s\n",ALine,AText);
}

#define CHECK(x) check((x),#x,__LINE__)

//----------

static void testConfig() {
  SMIE_Config config;
  CHECK(config.parse("a.cfg","# hi\n[app]\nname = \"A # b\"  # c\nid=x.y   # z\nyes = yes\nsize = 1.5\n[keys]\nCtrl+E = \nCtrl+A = a.b\n").empty());
  CHECK(config.get("app","name") == "A # b");
  CHECK(config.get("app","id") == "x.y");
  CHECK(config.getBool("app","yes",false) && config.getBool("app","no",true));
  CHECK(config.getFloat("app","size",0.0f) == 1.5f);
  CHECK(config.getSection("keys").size() == 2);
  CHECK(config.get("keys","Ctrl+E","x") == "");
  CHECK(config.error(*config.find("app","id"),"no") == "a.cfg:4: no");
  CHECK(config.parse("a.cfg","[app]\nname\n") == "a.cfg:2: this should be: name = value");
  CHECK(!config.parse("a.cfg","[app\n").empty());
  CHECK(!config.parse("a.cfg","a = \"b\n").empty());
}

//----------

static void testActions() {
  SMIE_Actions actions;
  int count = 0;
  bool enabled = true;
  actions.add({ "edit.undo", "Undo", "Edit", "Ctrl+Z", [&]() { count++; }, [&]() { return enabled; } });
  actions.add({ "file.save", "Save", "File", "", [&]() { count += 10; } });
  CHECK(actions.run("edit.undo") && (count == 1));
  enabled = false;
  CHECK(!actions.run("edit.undo") && !actions.run("nothing") && (count == 1));
  CHECK(actions.getMenus() == SMIE_Strings({ "Edit", "File" }));
  CHECK(actions.findShortcut("ctrl + z") == "edit.undo");
  CHECK(SMIE_Actions::normalize("shift+ctrl+f5") == "Ctrl+Shift+F5");
  CHECK(SMIE_Actions::normalize("ctrl+") == "" && SMIE_Actions::normalize("a+b") == "");
  SMIE_Config config;
  config.parse("a.cfg","[keys]\nCtrl+Z =\nF5 = file.save\nF6 = nothing\n");
  CHECK(actions.setShortcuts(config).size() == 1);
  CHECK(actions.getShortcut("edit.undo") == "" && actions.getShortcut("file.save") == "F5");

  // changed by the user, saved, and read again

  actions.keepOriginal();
  CHECK(actions.changesToText() == "[keys]\n");
  actions.removeShortcuts("file.save");
  actions.bind("ctrl+u","edit.undo");
  actions.bind("F5","edit.undo");
  CHECK(actions.isChanged("file.save") && (actions.getShortcuts("edit.undo") == SMIE_Strings({ "Ctrl+U", "F5" })));
  std::string text = actions.changesToText();
  actions.resetShortcuts();
  CHECK((actions.getShortcut("file.save") == "F5") && !actions.isChanged("edit.undo"));
  SMIE_Config state;
  CHECK(state.parse("state",text).empty() && actions.setShortcuts(state).empty());
  CHECK((actions.changesToText() == text) && (actions.findShortcut("F5") == "edit.undo"));
  actions.resetShortcuts("file.save");
  CHECK((actions.findShortcut("F5") == "file.save") && (actions.getShortcuts("edit.undo") == SMIE_Strings({ "Ctrl+U" })));
}

//----------

static const SMIE_Strings PANELS = { "a", "b", "c", "d", "e" };

static SMIE_Strings load(SMIE_Layout* ALayout, const std::string& AText) {
  SMIE_Config config;
  std::string error = config.parse("t.cfg","[layout]\n" + AText);
  if (!error.empty()) return { error };
  return ALayout->load(config,PANELS);
}

// everything that must be true for any layout

static bool isGood(SMIE_Layout* ALayout) {
  SMIE_Box box = { 0, 0, 1000, 600 };
  ALayout->arrange(box,1.0);
  double area = 0.0;
  SMIE_Strings seen;
  for (SMIE_LayoutNode* tabs : ALayout->getTabs()) {
    area += tabs->box.w * tabs->box.h;
    if ((tabs != ALayout->getRoot()) && (tabs->panels.empty() != tabs->is_kept)) return false;
    if (!tabs->panels.empty() && (tabs->active >= tabs->panels.size())) return false;
    if ((tabs->box.w < 0.0) || (tabs->box.h < 0.0) || (tabs->box.x + tabs->box.w > 1000.01) || (tabs->box.y + tabs->box.h > 600.01)) return false;
    for (const std::string& panel : tabs->panels) {
      if (std::find(seen.begin(),seen.end(),panel) != seen.end()) return false;
      seen.push_back(panel);
    }
  }
  for (SMIE_LayoutNode* split : ALayout->getSplits()) {
    if (split->children.size() < 2) return false;
    for (SMIE_LayoutPtr& child : split->children) if (child->parent != split) return false;
  }
  SMIE_Layout copy;
  std::string text = ALayout->toText();
  if (!load(&copy,text.substr(9)).empty()) return false;
  return (area > 1000.0 * 600.0 * 0.9) && (copy.toText() == text);
}

//----------

static void testLayout() {
  SMIE_Layout layout;
  CHECK(load(&layout,"root = split-h a:200 mid:* c:100\nmid = split-v b:* d:*2\n").empty());
  CHECK(isGood(&layout));
  CHECK(layout.findPanel("a")->box.w == 200.0);
  CHECK(layout.findPanel("c")->box.x == 900.0);
  double b = layout.findPanel("b")->box.h, d = layout.findPanel("d")->box.h;
  CHECK((fabs(d - b * 2.0) < 0.01) && (fabs(b + d + 4.0 - 600.0) < 0.01));

  // dividers

  SMIE_LayoutNode* split = nullptr;
  size_t index = 9;
  CHECK(layout.findDivider(202,300,&split,&index) && (index == 0));
  CHECK(!layout.findDivider(100,300,&split,&index));
  layout.moveDivider(split,0,50.0);
  layout.arrange({ 0, 0, 1000, 600 },1.0);
  CHECK((layout.findPanel("a")->box.w == 250.0) && (layout.findPanel("c")->box.w == 100.0));
  layout.moveDivider(split,0,-5000.0);
  layout.arrange({ 0, 0, 1000, 600 },1.0);
  CHECK(layout.findPanel("a")->box.w == 40.0);

  // small windows: nothing outside, nothing negative

  for (double size : { 0.0, 10.0, 60.0, 150.0, 300.0 }) {
    layout.arrange({ 0, 0, size, size },1.0);
    bool ok = true;
    for (SMIE_LayoutNode* tabs : layout.getTabs()) if ((tabs->box.w < 0.0) || (tabs->box.x + tabs->box.w > size + 9.0)) ok = false;
    CHECK(ok);
  }

  // docking

  layout.dock("a",layout.findPanel("b"),SMIE_DOCK_TAB);
  CHECK(isGood(&layout) && (layout.findPanel("a") == layout.findPanel("b")) && (layout.findPanel("a")->active == 1));
  layout.dock("e",layout.findPanel("c"),SMIE_DOCK_TOP);
  CHECK(isGood(&layout) && (layout.findPanel("e")->box.y == 0.0) && (layout.findPanel("c")->box.y > 200.0));
  CHECK(layout.findPanel("e")->box.w == 100.0);
  for (const std::string& panel : PANELS) { layout.removePanel(panel); CHECK(isGood(&layout)); }
  layout.dock("a",layout.getRoot(),SMIE_DOCK_TAB);
  CHECK(isGood(&layout) && layout.findPanel("a"));

  // a whole side of the window

  load(&layout,"root = split-h a:200 mid:* c:100\nmid = split-v b:* low:120\nlow = tabs d e\n");
  CHECK(isGood(&layout));
  layout.dock("d",layout.getRoot(),SMIE_DOCK_BOTTOM);
  CHECK(isGood(&layout));
  SMIE_Box whole = layout.getRoot()->box;
  CHECK(isGood(&layout) && (layout.findPanel("d")->box.w == whole.w) && (fabs(layout.findPanel("d")->box.h - 120.0) < 1.0));
  CHECK((layout.findPanel("d")->box.y > layout.findPanel("e")->box.y) && (layout.getRoot()->children.size() == 2));
  layout.dock("c",layout.getRoot(),SMIE_DOCK_LEFT);
  CHECK(isGood(&layout) && (layout.findPanel("c")->box.x == 0.0) && (layout.findPanel("c")->box.h == whole.h) && (fabs(layout.findPanel("c")->box.w - 100.0) < 1.0));
  layout.dock("a",layout.getRoot(),SMIE_DOCK_RIGHT);
  CHECK(isGood(&layout) && (layout.getRoot()->children.size() == 3) && (layout.findPanel("a")->box.x > layout.findPanel("b")->box.x));
  layout.dock("a",layout.getRoot(),SMIE_DOCK_TOP);
  CHECK(isGood(&layout) && (layout.findPanel("a")->box.y == 0.0) && (layout.findPanel("a")->box.w == whole.w));

  // the order of tabs

  load(&layout,"root = tabs a b c\n");
  auto order = [&]() { std::string text; for (const std::string& panel : layout.findPanel("a")->panels) text += panel; return text; };
  layout.dock("c",layout.getRoot(),SMIE_DOCK_TAB,0);
  CHECK((order() == "cab") && (layout.getRoot()->active == 0));
  layout.dock("c",layout.getRoot(),SMIE_DOCK_TAB,2);
  CHECK((order() == "acb") && (layout.getRoot()->active == 1));
  layout.dock("a",layout.getRoot(),SMIE_DOCK_TAB,3);
  CHECK(order() == "cba");
  layout.dock("b",layout.getRoot(),SMIE_DOCK_TAB,1);
  CHECK(order() == "cba");
  layout.dock("c",layout.getRoot(),SMIE_DOCK_TAB);
  CHECK(order() == "cba");

  // panels that are closed come back where they were

  for (const char* text : { "root = split-h a:200 mid:* c:100\nmid = split-v b:* low:120\nlow = tabs d e\n", "root = split-h left:150 b:* c:230\nleft = tabs a d e\n",
    "root = split-v b:*2 mid:*\nmid = split-h a:100 c:* d:*2\n", "root = tabs a b c d e\n", "root = split-h a:100 rest:*\nrest = split-v b:100 more:*\nmore = split-h c:100 last:*\nlast = split-v d:100 e:*\n" }) {
    for (const std::string& panel : PANELS) {
      load(&layout,text);
      if (!layout.findPanel(panel)) continue;
      layout.showPanel(panel);
      std::string before = layout.toText();
      layout.removePanel(panel);
      CHECK(!layout.findPanel(panel) && layout.openPanel(panel));
      if (layout.toText() != before) printf("%s was:\n%sis:\n%s",panel.c_str(),before.c_str(),layout.toText().c_str());
      CHECK(isGood(&layout) && (layout.toText() == before));
    }
  }
  load(&layout,"root = split-v b:* low:120\nlow = tabs d e\n");
  std::string before = layout.toText();
  layout.removePanel("e");
  layout.removePanel("d");
  SMIE_Config state;                                            // also the next time the program starts
  CHECK(state.parse("state",layout.toText() + layout.placesToText()).empty());
  CHECK(layout.load(state,PANELS).empty());
  CHECK(layout.openPanel("e") && (layout.findPanel("e")->box.y >= 0.0) && layout.openPanel("d"));
  layout.showPanel("d");
  CHECK(layout.toText() == before);
  CHECK(!layout.openPanel("a"));                                // it has never been there
  layout.dock("d",layout.findPanel("b"),SMIE_DOCK_LEFT);        // they aren't together any more
  before = layout.toText();
  layout.removePanel("d");
  CHECK(layout.openPanel("d") && (layout.toText() == before));

  // an empty place instead of large panels

  load(&layout,"root = split-h a:200 mid:* c:100\nmid = split-v main:* low:120\nmain = tabs b d\nlow = tabs e\n");
  before = layout.toText();
  layout.removePanel("d");
  CHECK(layout.getTabs().size() == 4);
  layout.removePanel("b");
  CHECK(isGood(&layout) && (layout.getTabs().size() == 4) && (layout.findPanel("e")->box.h == 120.0) && (layout.findPanel("c")->box.w == 100.0));
  CHECK(state.parse("state",layout.toText() + layout.placesToText()).empty() && layout.load(state,PANELS).empty() && isGood(&layout));
  layout.openPanel("d");
  layout.openPanel("b");
  layout.showPanel("b");
  CHECK(isGood(&layout) && (layout.toText() == before));
  layout.removePanel("b");
  layout.removePanel("d");
  layout.dock("a",layout.findTabsAt(500,100),SMIE_DOCK_TAB);
  CHECK(isGood(&layout) && (layout.findPanel("a")->box.h > 400.0) && (layout.getTabs().size() == 3));
  layout.removePanel("a");
  layout.removeEmpty(layout.findTabsAt(500,100));
  CHECK(isGood(&layout) && (layout.findPanel("e")->box.h == 600.0) && (layout.getTabs().size() == 2));
  layout.removePanel("e");
  layout.removePanel("c");
  CHECK(isGood(&layout) && (layout.getTabs().size() == 1) && layout.getPanels().empty());

  // mistakes

  CHECK(load(&layout,"root = split-h a:200 x:*\n").size() == 1);
  CHECK(isGood(&layout) && layout.findPanel("a"));
  CHECK(load(&layout,"root = split-h a:200 root:*\n").size() == 1);
  CHECK(load(&layout,"root = split-h a:200 b:* a:*\n").size() == 1);
  CHECK(load(&layout,"root = split-h a:-1 b:*\n").size() == 1);
  CHECK(load(&layout,"root = sideways a b\n").size() == 1);
  CHECK(load(&layout,"root = split-h a:100 b:100\n").empty() && isGood(&layout));

  // a lot of random moves

  srand(1);
  bool ok = true;
  load(&layout,"root = split-h a:200 mid:* c:100\nmid = split-v b:* d:120\n");
  for (int i=0; ok && (i<20000); i++) {
    std::vector<SMIE_LayoutNode*> tabs = layout.getTabs();
    std::string panel = PANELS[rand() % 5];
    if (rand() % 4 == 0) layout.removePanel(panel);
    else if (rand() % 3 == 0) layout.openPanel(panel);
    else layout.dock(panel,tabs[rand() % tabs.size()],(SMIE_DockSide)(rand() % 5),(rand() % 6) - 1);
    std::vector<SMIE_LayoutNode*> splits = layout.getSplits();
    ok = isGood(&layout);
    if (!splits.empty()) {
      SMIE_LayoutNode* s = splits[rand() % splits.size()];
      layout.moveDivider(s,rand() % (s->children.size() - 1),(rand() % 400) - 200);
      ok = ok && isGood(&layout);
    }
    if (!ok) printf("after %i moves:\n%s",i,layout.toText().c_str());
  }
  CHECK(ok);
}

//----------

static void testTextEdit() {
  SMIE_Clipboard clipboard;
  SMIE_TextEdit edit;
  edit.start("old");
  edit.insert("bl\u00e5 b\u00e6r");                 // replaces, because everything was marked
  CHECK(edit.getText() == "bl\u00e5 b\u00e6r");
  edit.keyPress("Left",false,false,&clipboard);
  edit.keyPress("Left",false,false,&clipboard);
  edit.insert("X");
  CHECK(edit.getText() == "bl\u00e5 bX\u00e6r");
  edit.keyPress("Delete",false,false,&clipboard);
  CHECK(edit.getText() == "bl\u00e5 bXr");
  edit.keyPress("Home",false,false,&clipboard);
  edit.keyPress("Right",false,false,&clipboard);
  edit.keyPress("Right",false,false,&clipboard);
  edit.keyPress("Right",false,false,&clipboard);
  edit.keyPress("Backspace",false,false,&clipboard);
  CHECK(edit.getText() == "bl bXr");
  edit.keyPress("End",false,true,&clipboard);
  CHECK(edit.hasSelection() && (edit.getBegin() == 2) && (edit.getEnd() == 6));
  edit.keyPress("X",true,false,&clipboard);
  CHECK(edit.getText() == "bl");
  edit.keyPress("V",true,false,&clipboard);
  edit.keyPress("V",true,false,&clipboard);
  CHECK(edit.getText() == "bl bXr bXr");
  edit.keyPress("Left",true,false,&clipboard);
  edit.keyPress("Backspace",true,false,&clipboard);
  CHECK(edit.getText() == "bl bXr");
  edit.keyPress("Home",false,false,&clipboard);
  edit.keyPress("Left",false,false,&clipboard);
  edit.keyPress("Backspace",false,false,&clipboard);
  CHECK(edit.getText() == "bl bXr");
  CHECK(!edit.keyPress("F5",false,false,&clipboard) && !edit.keyPress("A",false,false,&clipboard));
}

//----------

static void type(SMIE_TextBuffer* ABuffer, const char* AText) {
  for (const char* c=AText; *c; c++) {
    if (*c == '\n') ABuffer->editKey("Enter",false,false);
    else ABuffer->type(std::string(1,*c));
  }
}

static void testTextBuffer() {
  SMIE_TextBuffer text;
  text.setText("");
  CHECK((text.getNumLines() == 1) && !text.isModified() && !text.canUndo());
  type(&text,"one two\n  a {\nb");
  CHECK(text.getText() == "one two\n  a {\n    b");       // the same indent, and more after {
  CHECK(text.isModified());
  text.undo();
  text.undo();
  CHECK(text.getText() == "one two\n  a {");
  text.undo();
  CHECK(text.getText() == "one two\n  a ");                // one word at a time
  text.setSaved();
  text.redo();
  CHECK(text.isModified());
  text.undo();
  CHECK(!text.isModified());

  // up and down remember the column, and tabs and letters with several bytes are counted right

  text.setText("0123456789\n\tb\u00e5\nab\n0123456789");
  text.setCursor(text.findPos(0,6),false);
  text.moveKey("Down",false,false,10);
  CHECK((text.getCursor() == text.getLineEnd(1)) && (text.getColumn(text.getCursor()) == 6));
  text.moveKey("Down",false,false,10);
  CHECK(text.getColumn(text.getCursor()) == 2);
  text.moveKey("Down",false,true,10);
  CHECK((text.getColumn(text.getCursor()) == 6) && (text.getSelected() == "\n012345"));
  text.moveKey("Page_Up",false,false,10);
  CHECK(text.getCursor() == 0);
  CHECK(text.findPos(1,1.9) == text.getLineStart(1));
  CHECK(text.findPos(1,2.1) == text.getLineStart(1) + 1);
  CHECK(text.findPos(99,99) == text.getText().size());

  // home goes to the text first

  text.setText("    abc def");
  text.setCursor(11,false);
  text.moveKey("Home",false,false,10);
  CHECK(text.getCursor() == 4);
  text.moveKey("Home",false,false,10);
  CHECK(text.getCursor() == 0);
  text.setCursor(9,false);
  text.selectWord();
  CHECK(text.getSelected() == "def");
  text.editKey("Backspace",true,false);
  text.editKey("Backspace",true,false);
  CHECK(text.getText() == "    ");

  // tab

  text.setText("a\n\n  b\nc");
  text.select(0,6);
  text.editKey("Tab",false,false);
  CHECK(text.getText() == "    a\n\n      b\nc");
  text.editKey("Tab",false,true);
  text.editKey("Tab",false,true);
  CHECK(text.getText() == "a\n\nb\nc");
  text.setCursor(1,false);
  text.editKey("Tab",false,false);
  CHECK(text.getText() == "a   \n\nb\nc");
  text.selectLines(2,2);
  CHECK(text.getSelected() == "b\n");

  // looking for something

  text.setText("Gain gain x GAIN");
  CHECK(text.find("gain") && (text.getBegin() == 0));
  CHECK(text.find("gain") && (text.getBegin() == 5));
  CHECK(text.find("gain") && text.find("gain") && (text.getBegin() == 0));
  CHECK(text.find("gain",true) && (text.getBegin() == 12));
  CHECK(!text.find("nothing") && !text.find("") && (text.getBegin() == 12));

  // marks follow their lines

  text.setText("a\nb\nc");
  text.marks = {{ 1, "wrong" }};
  text.setCursor(0,false);
  type(&text,"\nx\n");
  CHECK(text.marks[0].line == 3);
  text.undo();
  text.undo();
  text.undo();
  CHECK((text.getText() == "a\nb\nc") && (text.marks[0].line == 1));

  // a new version of the file

  text.setText("one\ntwo\nthree");
  text.setCursor(5,false);
  text.replaceAll("zero\none\ntwo\nthree");
  CHECK((text.getText() == "zero\none\ntwo\nthree") && text.canUndo());
  text.undo();
  CHECK(text.getText() == "one\ntwo\nthree");
  text.replaceAll("");
  text.replaceAll("aaa");
  text.replaceAll("aa");
  CHECK(text.getText() == "aa");
}

//----------

// a lot of random editing: undo must always lead back, and everything must point inside the text

static void testRandomText() {
  srand(1);
  const char* keys[] = { "Left", "Right", "Up", "Down", "Home", "End", "Page_Up", "Page_Down" };
  const char* edits[] = { "Enter", "Tab", "Backspace", "Delete" };
  const char* texts[] = { "a", " ", "\t", "\u00e5", "{", "x = 1;\n  y\n", "\u20ac" };
  bool ok = true;
  for (int round=0; round<200; round++) {
    SMIE_TextBuffer text;
    std::string start = (round & 1) ? "" : "void f() {\n\treturn \u00e6;\n}\n";
    text.setText(start);
    text.marks = {{ 0, "" }, { 2, "" }};
    std::string saved = start;
    for (int i=0; i<200; i++) {
      bool ctrl = (rand() % 4) == 0;
      bool shift = (rand() % 3) == 0;
      switch (rand() % 8) {
        case 0: case 1: text.moveKey(keys[rand() % 8],ctrl,shift,3); break;
        case 2: text.editKey(edits[rand() % 4],ctrl,shift); break;
        case 3: text.type(texts[rand() % 5]); break;
        case 4: text.insert(texts[rand() % 7]); break;
        case 5: if (rand() % 2) text.undo(); else text.redo(); break;
        case 6: text.setCursor(rand() % (text.getText().size() + 2),shift); if (ctrl) text.selectWord(); break;
        case 7: if (ctrl) { text.setSaved(); saved = text.getText(); } break;
      }
      const std::string& t = text.getText();
      ok = ok && (text.getEnd() <= t.size()) && ((text.getCursor() == t.size()) || ((t[text.getCursor()] & 0xc0) != 0x80));
      ok = ok && (text.isModified() || (t == saved));
      size_t lines = 1;
      for (char c : t) if (c == '\n') lines++;
      ok = ok && (text.getNumLines() == lines);
      ok = ok && (text.findPos(text.findLine(text.getCursor()),text.getColumn(text.getCursor())) == text.getCursor());
    }
    while (text.canRedo()) text.redo();
    std::string last = text.getText();
    while (text.canUndo()) text.undo();
    ok = ok && (text.getText() == start);
    while (text.canRedo()) text.redo();
    ok = ok && (text.getText() == last);
  }
  CHECK(ok);
}

//----------

static std::string colors(SMIE_Highlighter* AHighlighter, const std::string& ALine) {
  std::string result(ALine.size(),'.');
  for (const SMIE_TextSpan& span : AHighlighter->nextLine(ALine)) {
    for (size_t i=span.begin; i<span.end; i++) result[i] = ".cwns#"[span.color];
  }
  return result;
}

static void testHighlight() {
  SMIE_Highlighter mod(SMIE_Highlighter::findLanguage("/x/filter.mod"));
  CHECK(colors(&mod,"in param c = -1.5e3 #") == "ww.wwwww......nnnnn.c");
  CHECK(colors(&mod,"group a") == "wwwww..");
  CHECK(colors(&mod,"sample:") == "#######");
  CHECK(colors(&mod,"gfx:") == "####");
  CHECK(colors(&mod,"  float x = 1.0f; // a") == "..wwwww.....nnnn..cccc");
  CHECK(colors(&mod,"a /* b") == "..cccc");
  CHECK(colors(&mod,"b */ if") == "cccc.ww");
  CHECK(colors(&mod,"\"a\\\"b\" x2") == "ssssss...");
  CHECK(colors(&mod,"#define A") == "#######..");
  SMIE_Highlighter cfg(SMIE_Highlighter::findLanguage("smie.cfg"));
  CHECK(colors(&cfg,"[app] # x") == "#########");
  CHECK(colors(&cfg,"a = 1 # x") == "....n.ccc");
  SMIE_Highlighter plain(SMIE_Highlighter::findLanguage("notes"));
  CHECK(colors(&plain,"if 1") == "....");
}

//----------

// the list to choose a file from

static void testFileList() {
  namespace fs = std::filesystem;
  std::string home = (fs::temp_directory_path() / ("smie_list" + std::to_string(getpid()))).string();
  for (const char* folder : { "/sounds", "/music/Drums", "/music/bass", "/music/.hidden" }) fs::create_directories(home + folder);
  for (const char* file : { "/sounds/bell.wav", "/music/Kick.WAV", "/music/kick2.wav", "/music/a.txt", "/music/a.flac.txt", "/music/.wav", "/music/Drums/one.wav" }) std::ofstream(home + file) << "x";
  fs::create_symlink(home + "/nowhere",home + "/music/broken.wav");
  std::string old = getenv("HOME") ? getenv("HOME") : "";
  setenv("HOME",home.c_str(),1);
  SMIE_FileList list(".wav .flac",home + "/sounds");
  auto show = [&](const std::string& AText) {
    list.update(AText);
    std::string result;
    for (const SMIE_FileList::Item& item : list.getItems()) result += (result.empty() ? "" : " ") + item.title;
    return result;
  };
  CHECK(show("~/music/") == ".. bass Drums broken.wav Kick.WAV kick2.wav");
  CHECK((list.countFiles() == 3) && (list.getItems()[0].text == "~/") && (list.getItems()[2].text == "~/music/Drums/"));
  CHECK(show("~/music/KI") == "Kick.WAV kick2.wav");
  CHECK((list.pick("~/music/KI",-1) == "~/music/KI") && (list.pick("~/music/KI",1) == "~/music/kick2.wav"));
  CHECK(show("~/music/dr") == "Drums");
  CHECK(list.pick("~/music/dr",-1) == "~/music/Drums/");
  CHECK((show("~/music/kick2.wav").size() > 30) && (list.find("~/music/kick2.wav") == 5) && (list.pick("~/music/kick2.wav",-1) == "~/music/kick2.wav"));
  CHECK((show("~/music") == "music") && (list.pick("~/music",-1) == "~/music/"));
  CHECK(show("~/music/.h") == ".hidden");
  CHECK((show("bell.wav") == ".. bell.wav") && (list.getItems()[0].text == "~/") && (list.getItems()[1].text == "bell.wav"));
  CHECK((show("/nowhere/at/all/") == "..") && !list.canRead() && (list.countFiles() == 0));
  CHECK((show("/").compare(0,2,"..") != 0) && list.canRead());
  SMIE_FileList fresh(".wav",home + "/sounds",true);          // for a new file
  fresh.update("no such thing");
  CHECK(!fresh.getItems().empty() && fresh.isNew() && (fresh.pick("ki",-1) == "ki"));
  fresh.update("~/music/My name");
  int folder = -1;
  for (size_t i=0; i<fresh.getItems().size(); i++) if (fresh.isFolder((int)i) && (fresh.getItems()[i].title != "..")) folder = (int)i;
  CHECK((folder >= 0) && (fresh.pick("My name",folder) == fresh.getItems()[folder].text + "My name") && (fresh.pick("a/b.WAV",folder) == fresh.getItems()[folder].text));
  CHECK(SMIE_FileList::hasEnding("a/b.FLAC",".wav .flac .aif") && SMIE_FileList::hasEnding("b.aif",".wav .flac .aif") && !SMIE_FileList::hasEnding("b.ai",".wav .flac .aif") && !SMIE_FileList::hasEnding("a/.wav",".wav .flac") && !SMIE_FileList::hasEnding("a.wav/b",".wav"));
  CHECK(fresh.isFile("a.wav") && !fresh.isFile(".wav") && !fresh.isFile("a.graph") && !fresh.isFolder(-1));
  CHECK((SMIE_FileList::clean("~/~/music/a.wav") == "~/music/a.wav") && (SMIE_FileList::clean("~//tmp/a") == "/tmp/a") && (SMIE_FileList::clean("~/a") == "~/a"));
  setenv("HOME",old.c_str(),1);
  fs::remove_all(home);
}

//----------

// the screen on a keyboard: only what is new is sent

static void testScreen() {
  auto show = [](const std::vector<SMIE_KnobScreen::Message>& AMessages) {
    std::string text;
    for (const SMIE_KnobScreen::Message& message : AMessages) {
      for (size_t i=1; i<message.size(); i++) {
        char part[8];
        bool is_letter = (message[1] == 6) && (i >= 4) && (message[i] != 0xf7);
        snprintf(part,sizeof(part),is_letter ? "%c" : "%02x ",message[i]);
        if (message[i] != 0xf7) text += part;
      }
      text += "|";
    }
    return text;
  };
  const SMIE_KnobScreen::Message begin = { 0xf0 };
  SMIE_KnobScreen screen;
  SMIE_ScreenText shared;
  SMIE_ScreenText::Text text;
  uint32_t revision = 0;
  CHECK(!shared.get(&revision,&text));
  shared.set({ "Pad", "Filter", { { "Cutoff", "440 Hz" }, { "", "" }, { "Spr\u00f8tt \u00b5", "\u65e5" } } });
  CHECK(shared.get(&revision,&text) && (text.knobs.size() == 3) && !shared.get(&revision,&text));
  std::string first = show(screen.update(begin,text));
  CHECK(first.compare(0,first.find("|04 18"),"04 15 62 |06 15 00 Filter|06 15 01 Cutoff|06 15 02 440 Hz|04 16 02 |04 17 62 |06 17 00 Filter|06 17 01 Sprott u|06 17 02 ?") == 0);
  CHECK(first.substr(first.find("04 20")) == "04 20 01 |06 20 00 Pad|06 20 01 Filter|04 20 7f |");
  CHECK(screen.update(begin,text).empty());
  text.knobs[0].value = "441 Hz";
  shared.set(text);
  CHECK(shared.get(&revision,&text) && (show(screen.update(begin,text)) == "06 15 02 441 Hz|"));
  text.knobs[0] = {};
  CHECK(show(screen.update(begin,text)) == "04 15 02 |");
  screen.forget();
  CHECK(screen.update(begin,text).size() > 10);
  std::vector<SMIE_KnobScreen::Message> lights = screen.updateLights(0xb3,{ 52, 51, -1, 106, 115 },{ true, false, true, true });
  CHECK((lights.size() == 3) && (lights[0] == SMIE_KnobScreen::Message { 0xb3, 52, 0x7f }) && (lights[1] == SMIE_KnobScreen::Message { 0xb3, 51, 0 }) && (lights[2][1] == 106));
  lights = screen.updateLights(0xb3,{ 52, 51, -1, 106, 115 },{ true, true, true, true });
  CHECK((lights.size() == 1) && (lights[0] == SMIE_KnobScreen::Message { 0xb3, 51, 0x7f }));
  CHECK(show({ SMIE_KnobScreen::clear(begin) }) == "04 20 00 |");
  CHECK(SMIE_KnobScreen::toPlain(std::string(100,'x')).size() == 24);
}

//----------

static void testKeyboards() {
  SMIE_Config config;
  config.parse("a.cfg","[Box]\nknobs = 1 2 3\nturn = relative\nnext_page = note 67 1\nprevious_page = control 5\n[Box 2]\nknobs = 9\n");
  SMIE_Keyboards keyboards;
  CHECK(keyboards.read(config).empty() && (keyboards.getSets().size() == 2));
  const SMIE_KeyboardSet* set = keyboards.find({ "a2j:BOX [20]: box MIDI 1" });
  CHECK(set && (set->name == "Box") && (set->turn == SMIE_TURN_RELATIVE) && (set->findKnob(3) == 2) && (set->findKnob(4) == -1));
  CHECK(set && set->buttons[SMIE_NEXT_PAGE].is_note && (set->buttons[SMIE_NEXT_PAGE].channel == 0) && (set->buttons[SMIE_PREVIOUS_PAGE].channel == -1) && (set->buttons[SMIE_NEXT_PATCH].number == -1));
  CHECK(keyboards.find({ "x", "Box 2" }) && (keyboards.find({ "x", "Box 2" })->name == "Box 2"));
  CHECK(!keyboards.find({ "bo x" }) && !keyboards.find({}));
  CHECK(set && (set->toText() == "[Box]\nknobs = 1 2 3\nturn = relative\nnext_page = note 67 1\nprevious_page = control 5\n"));
  for (const char* wrong : { "knobs = 1 200", "knobs = a", "turn = left", "next_page = 5", "next_page = note 5 17", "next_page = note 128", "color = 1" }) {
    SMIE_Config bad;
    bad.parse("a.cfg",std::string("[x]\n") + wrong + "\n");
    CHECK(SMIE_Keyboards().read(bad).size() == 1);
  }
  config.parse("b.cfg","knobs = 1\n");
  CHECK(SMIE_Keyboards().read(config).size() == 1);
  config.parse("b.cfg","[box]\nknobs = 7\n");                 // the user's own
  keyboards.read(config);
  CHECK((keyboards.getSets().size() == 2) && (keyboards.find({ "Box" })->knobs[0] == 7) && (keyboards.find({ "Box" })->turn == SMIE_TURN_NORMAL));
  SMIE_KeyboardSet other;
  other.name = "Box";
  other.knobs = { 8 };
  std::string text = "# mine\n[BOX]\n# old\nknobs = 1\n\n[Other]\nknobs = 2\n";
  CHECK(SMIE_Keyboards::replace(text,other) == "# mine\n[Other]\nknobs = 2\n\n[Box]\nknobs = 8\nturn = normal\n");
  CHECK(SMIE_Keyboards::replace("",other) == other.toText());
  CHECK(SMIE_Keyboards::guessName("Midi-Bridge:MPK mini 3 4:(capture_0) MPK mini 3 MIDI 1") == "MPK mini 3");
  CHECK(SMIE_Keyboards::guessName("Midi-Bridge:MPK mini 3:(capture_0) MPK mini 3 MIDI 1") == "MPK mini 3");
  CHECK(SMIE_Keyboards::guessName("a2j:nanoKONTROL2 [20] (capture): nanoKONTROL2 MIDI 1") == "nanoKONTROL2");
  CHECK(SMIE_Keyboards::guessName("alsa_pcm:nanoKONTROL2/midi_capture_1") == "nanoKONTROL2");
  CHECK(SMIE_Keyboards::guessName("") == "keyboard");

  // the ones with a port for daws

  config.parse("c.cfg","[Launch]\nknobs = 1\nplay = control 115\ndaw_on = 9f 0c 7f, b6 1d 0f\ndaw_off = 9F 0C 0\n");
  SMIE_Keyboards daws;
  CHECK(daws.read(config).empty());
  set = daws.find({ "Launch" });
  CHECK(set && (set->daw_on.size() == 2) && (set->daw_on[1][1] == 0x1d) && (set->daw_off.size() == 1) && (set->buttons[SMIE_PLAY_BUTTON].number == 115));
  CHECK(set && (set->toText() == "[Launch]\nknobs = 1\nturn = normal\nplay = control 115\ndaw_on = 9f 0c 7f, b6 1d 0f\ndaw_off = 9f 0c 00\n"));
  config.parse("c.cfg","[Launch]\nknobs = 1\nlights = B3\nscreen = F0 0 20 29 2 13\n");
  SMIE_Keyboards screens;
  CHECK(screens.read(config).empty() && (screens.find({ "Launch" })->toText() == "[Launch]\nknobs = 1\nturn = normal\nlights = b3\nscreen = f0 00 20 29 02 13\n"));
  for (const char* wrong : { "lights = 1", "lights = c0", "lights = b3 7f", "screen = 00 20", "screen = f0 80", "screen = f0 xx", "daw_on = 9f 0c", "daw_on = 1f 0c 7f", "daw_on = 9f 0c 80", "daw_on = 9f 0c 7f,", "daw_on = 9f xx 7f", "daw_on = f0 01 02", "daw_on = 9f 0c 0x7" }) {
    SMIE_Config bad;
    bad.parse("a.cfg",std::string("[x]\n") + wrong + "\n");
    CHECK(SMIE_Keyboards().read(bad).size() == 1);
  }
  for (const char* name : { "Midi-Bridge:Launchkey Mini MK4 37 1:(playback_1) Launchkey Mini MK4 37 DAW In", "a2j:Launchkey Mini MK3 [20] (capture): Launchkey Mini MK3 MIDI 2", "alsa_pcm:Launchkey/midi_playback_2", "Launchkey MK3 88 LKMK3 DAW Out" }) CHECK(SMIE_Keyboards::isDawPort({ "x", name }));
  for (const char* name : { "Midi-Bridge:Launchkey Mini MK4 37 1:(playback_0) Launchkey Mini MK4 37 MIDI In", "a2j:Launchkey Mini MK3 [20] (capture): Launchkey Mini MK3 MIDI 1", "alsa_pcm:Launchkey/midi_playback_1", "dawn", "" }) CHECK(!SMIE_Keyboards::isDawPort({ name }));

  // who has it now? a folder that looks like /proc

  char proc[] = "/tmp/smie_proc_XXXXXX";
  if (!mkdtemp(proc)) return;
  const std::string root = proc;
  auto write = [&](const std::string& AFile, const std::string& AText) { std::filesystem::create_directories(std::filesystem::path(root + AFile).parent_path()); SMIE_WriteFile(root + AFile,AText); };
  auto find = [&]() { return SMIE_DawPortOwner::find("Launchkey Mini MK4",root); };
  const std::string client = "Client  24 : \"Launchkey Mini MK4 37\" [Kernel]\n  Port   0 : \"Launchkey Mini MK4 37 MIDI In\" (RWeX)\n    Connecting To: 131:0[real:0]\n"
    "  Port   1 : \"Launchkey Mini MK4 37 DAW In\" (RWeX)\n    Connecting To: 130:1[r:0]";
  const std::string rest = "\nClient 130 : \"PipeWire-System\" [User Legacy]\n  Port   0 : \"input\" (-We-)\nClient 131 : \"Bitwig Studio\" [User Legacy]\n";
  CHECK(find() == "");
  write("/asound/seq/clients","Client info\n  cur  clients : 3\n" + client + rest);
  CHECK(find() == "");                                      // only the port with the keys
  write("/asound/seq/clients",client + ", 131:0" + rest);
  CHECK(find() == "Bitwig Studio");
  write("/asound/seq/clients",client + "\n    Connected From: 131:2" + rest);
  CHECK(find() == "Bitwig Studio");
  write("/asound/seq/clients",client + rest);
  write("/77/comm","BitwigAudioEngi\n");
  write("/78/comm","pipewire\n");
  write("/asound/card1/midi0","Launchkey Mini MK4 37\n\nOutput 0\n  Tx bytes     : 0\n  Owner PID    : 77\nOutput 1\n  Tx bytes     : 3\n  Owner PID    : 78\n");
  CHECK(find() == "");
  write("/asound/card1/midi0","Launchkey Mini MK4 37\n\nOutput 0\n  Tx bytes     : 0\nOutput 1\n  Tx bytes     : 3\n  Owner PID    : 77\n");
  CHECK(find() == "BitwigAudioEngi");
  std::filesystem::remove_all(root);
}

//----------

// turns a knob, and returns what the one in the program is after it

struct Knobs {
  SMIE_HardwareKnobs hardware;
  double values[20] = {0};
  bool send(int AStatus, int ANumber, int AValue, int APort=0) {
    uint8_t data[3] = { (uint8_t)AStatus, (uint8_t)ANumber, (uint8_t)AValue };
    int knob = -1;
    double value = 0.0;
    bool used = hardware.use(APort,data,[this](int AKnob) { return values[AKnob]; },&knob,&value);
    if (knob >= 0) values[knob] = value;
    return used;
  }
};

static void testHardwareKnobs() {
  Knobs k;
  SMIE_KeyboardSet set;
  set.name = "Box";
  for (int i=0; i<8; i++) set.knobs.push_back(20 + i);
  set.buttons[SMIE_NEXT_PAGE].number = 50;
  set.buttons[SMIE_NEXT_PATCH].number = 60;
  set.buttons[SMIE_NEXT_PATCH].is_note = true;
  set.buttons[SMIE_NEXT_PATCH].channel = 2;
  SMIE_KeyboardSet daw = set;                                 // from the port for daws only the drum pads come through
  daw.is_daw = true;
  k.hardware.setKeyboards({ "a:Box" },{ daw });
  CHECK(k.send(0x90,96,100) && k.send(0xb6,63,127) && k.send(0xe0,0,64) && !k.send(0x99,36,100) && !k.send(0x99,36,0) && k.send(0xb9,99,1));
  k.hardware.setKeyboards({ "a:Box", "b:?" },{ set, {} });
  std::vector<SMIE_HardwarePage> pages(2);
  for (int i=0; i<8; i++) { pages[0].knobs[i] = i; if (i < 4) pages[1].knobs[i] = 10 + i; }
  k.hardware.setPages(pages);

  // no jumps

  k.values[0] = 0.5;
  CHECK(k.send(0xb0,20,10) && (k.values[0] == 0.5));            // nobody knows where it was
  double last = 0.5;
  bool ok = true;
  for (int i=11; i<=127; i++) { k.send(0xb0,20,i); ok &= (k.values[0] >= last) && (k.values[0] - last < 0.02); last = k.values[0]; }
  CHECK(ok && (k.values[0] == 1.0));
  k.send(0xb0,20,100);
  CHECK(fabs(k.values[0] - 100.0 / 127.0) < 1e-9);              // now they are together
  k.values[0] = 0.2;                                            // somebody else moved it
  for (int i=99; i>=0; i--) k.send(0xb0,20,i);
  CHECK(k.values[0] == 0.0);
  k.values[0] = 0.5;
  k.send(0xb0,20,0);                                            // one that turns forever
  CHECK(fabs(k.values[0] - (0.5 - 1.0 / 127.0)) < 1e-9);

  // pages and buttons

  CHECK(k.send(0xbf,50,127) && k.send(0xbf,50,0) && (k.hardware.getPage() == 1));
  k.values[10] = 20.0 / 127.0;
  k.send(0xb0,20,1);
  CHECK(k.values[10] > 20.0 / 127.0);
  CHECK(k.send(0xb0,27,1) && k.send(0xb0,27,9));                // there is no knob for it on this page
  k.hardware.stepPage(1);
  CHECK(k.hardware.getPage() == 0);
  k.hardware.stepPage(-1);
  CHECK(k.hardware.getPage() == 1);
  CHECK(!k.send(0x90,60,100) && k.send(0x92,60,100) && !k.send(0x82,60,0) && (k.hardware.takePatchSteps() == 1) && (k.hardware.takePatchSteps() == 0));
  k.hardware.setPages({ pages[0] });
  CHECK(k.hardware.getPage() == 0);

  // what isn't ours goes to the graph

  CHECK(!k.send(0xb0,1,64) && !k.send(0x90,20,64) && !k.send(0xe0,20,64) && !k.send(0xb0,20,64,1) && !k.send(0xb0,20,64,-1) && !k.send(0xb0,20,64,99));
  k.hardware.setTaken({ 20 });
  CHECK(!k.send(0xb0,20,64) && k.send(0xb0,21,64));
  k.hardware.setTaken({});
  CHECK(k.hardware.findUnknown() == -1);
  for (int i=0; i<20; i++) k.send(0xb0,33,i,1);
  CHECK((k.hardware.findUnknown() == 1) && (k.hardware.findUnknown() == -1));

  // relative, and more than one page

  set.turn = SMIE_TURN_RELATIVE;
  for (int i=0; i<8; i++) set.knobs.push_back(30 + i);
  k.hardware.setPages(pages);
  k.hardware.setKeyboards({ "a:Box" },{ set });
  k.values[0] = k.values[10] = 0.5;
  k.send(0xb0,20,2);
  k.send(0xb0,30,127);
  CHECK((fabs(k.values[0] - (0.5 + 2.0 / 127.0)) < 1e-9) && (fabs(k.values[10] - (0.5 - 1.0 / 127.0)) < 1e-9));
  CHECK((SMIE_HardwareKnobs::getSteps(SMIE_TURN_RELATIVE_64,61) == -3) && (SMIE_HardwareKnobs::getSteps(SMIE_TURN_RELATIVE_SIGN,67) == -3) && (SMIE_HardwareKnobs::getSteps(SMIE_TURN_RELATIVE_SIGN,3) == 3));
  int num_pages = 0;
  CHECK((k.hardware.getKnown(&num_pages) == SMIE_Strings({ "Box" })) && (num_pages == 2));
}

//----------

static void testLearning() {
  auto turn = [](SMIE_KnobLearner* ALearner, int ANumber, std::vector<int> AValues) { for (int value : AValues) ALearner->hear({ 0, { 0xb0, (uint8_t)ANumber, (uint8_t)value } }); };
  SMIE_KnobLearner absolute;
  CHECK(!absolute.isUseful() && (absolute.getPort() == -1));
  for (int i=0; i<8; i++) {
    turn(&absolute,99,{ 127 });                                 // it was only touched
    turn(&absolute,20 + i,{ 1, 2, 3, 4, 6, 9, 12 });
    CHECK(absolute.getStep() == i + 1);
  }
  absolute.hear({ 1, { 0x90, 36, 100 } });                      // another keyboard
  absolute.hear({ 0, { 0x99, 36, 100 } });
  absolute.hear({ 0, { 0x89, 36, 0 } });
  absolute.hear({ 0, { 0x99, 36, 100 } });                      // twice
  CHECK(absolute.getStep() == 9);
  absolute.skip();
  turn(&absolute,70,{ 127, 0 });
  absolute.skip();
  CHECK(absolute.isDone());
  SMIE_KeyboardSet set = absolute.getSet("x");
  CHECK((set.knobs == std::vector<int>({ 20, 21, 22, 23, 24, 25, 26, 27 })) && (set.turn == SMIE_TURN_NORMAL));
  CHECK(set.buttons[SMIE_NEXT_PAGE].is_note && (set.buttons[SMIE_NEXT_PAGE].channel == 9) && (set.buttons[SMIE_PREVIOUS_PAGE].number == -1) && (set.buttons[SMIE_NEXT_PATCH].number == 70));

  SMIE_KnobLearner relative(false), middle(false), sign(false), forever(false);
  turn(&relative,1,{ 1, 1, 2, 1, 1, 127, 1 });
  turn(&middle,1,{ 65, 65, 66, 65, 63, 65, 65 });
  turn(&sign,1,{ 1, 1, 1, 2, 65, 65, 1, 1 });
  turn(&forever,1,{ 125, 126, 127, 127, 127, 127, 127 });
  CHECK((relative.getSet("").turn == SMIE_TURN_RELATIVE) && (middle.getSet("").turn == SMIE_TURN_RELATIVE_64) && (sign.getSet("").turn == SMIE_TURN_RELATIVE_SIGN) && (forever.getSet("").turn == SMIE_TURN_NORMAL));
  for (int i=0; i<3; i++) relative.skip();
  CHECK(!relative.isDone() && (relative.getText() == "press a button for the next preset"));
  relative.skip();
  relative.skip();
  CHECK(relative.isDone() && relative.isUseful() && (relative.getSet("").knobs.size() == 1));
}

//----------

// which keyboards have a channel for each finger

static void testMpe() {
  auto found = [](std::vector<std::vector<uint8_t>> AList) {              // which one it is found at, or -1
    SMIE_MpeListener listener;
    for (size_t i=0; i<AList.size(); i++) if (listener.isFound(AList[i].data())) return (int)i;
    return -1;
  };
  CHECK(found({{0x90,60,100},{0xe0,0,70},{0xb0,74,64},{0x90,64,100},{0x99,36,100},{0x99,38,100}}) == -1);        // keys, wheels and pads
  CHECK(found({{0xe1,0,64},{0xb1,74,64},{0xd1,0,0},{0x91,60,100},{0x92,60,100}}) == 3);                         // as the rules for mpe say
  CHECK(found({{0x91,60,100},{0x92,64,100}}) == 1);                       // two fingers
  CHECK(found({{0x91,60,100},{0x81,60,0},{0x92,64,100},{0x92,64,0},{0x91,60,100}}) == -1);                      // one at a time can be anything
  CHECK(found({{0xb0,100,6},{0xb0,6,15},{0x91,60,100},{0x92,64,100}}) == -1);                                   // it has said it itself
}

int main() {
  testMpe();
  testFileList();
  testKeyboards();
  testScreen();
  testHardwareKnobs();
  testLearning();
  testConfig();
  testActions();
  testLayout();
  testTextEdit();
  testTextBuffer();
  testRandomText();
  testHighlight();
  printf("shell core: %i passed, %i failed\n",passed,failed);
  return failed ? 1 : 0;
}
