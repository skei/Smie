#ifndef smie_ext_player_included
#define smie_ext_player_included
//----------------------------------------------------------------------

/*
  extension "player": the next and the previous patch, for playing. a patch is a graph in the list "files".
  buttons on a midi keyboard can do it too, see configs/keyboards.cfg
*/

#include "app/smie_app.h"

//----------------------------------------------------------------------

// around at the end. if the one that is open isn't in the list, the first or the last one

inline void SMIE_StepPatch(SMIE_App* AApp, int AStep) {
  SMIE_Strings graphs = AApp->listGraphs();
  int count = graphs.size();
  if (count == 0) { AApp->document.fail("there is nothing to open"); return; }
  int now = AApp->document.findOpen(graphs);
  AApp->document.open(graphs[(now < 0) ? ((AStep > 0) ? 0 : count - 1) : (now + AStep + count) % count]);
}

//----------

inline void SMIE_OpenPresets(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  SMIE_MenuItems items;
  for (size_t i=0; i<document->graph.presets.size(); i++) {
    SMIE_MenuItem item;
    item.title = document->graph.presets[i];
    item.checked = ((int)i == document->getPreset());
    item.run = [document,i]() { document->choosePreset(i); };
    items.push_back(item);
  }
  AApp->openPopup(AApp->mouse_x,AApp->mouse_y,items);
}

//----------------------------------------------------------------------

inline void SMIE_SetupPlayer(SMIE_App* AApp) {
  SMIE_Document* document = &AApp->document;
  AApp->actions.add({ "patch.previous", "Previous", "Patch", "Page_Up",   [AApp]() { SMIE_StepPatch(AApp,-1); } });
  AApp->actions.add({ "patch.next",     "Next",     "Patch", "Page_Down", [AApp]() { SMIE_StepPatch(AApp,1); } });
  AApp->actions.add({ "patch.presets",  "Presets",  "Patch", "", [AApp]() { SMIE_OpenPresets(AApp); }, [document]() { return !document->graph.presets.empty(); } });
}

//----------------------------------------------------------------------
#endif
