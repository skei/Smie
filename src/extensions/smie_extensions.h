#ifndef smie_extensions_included
#define smie_extensions_included
//----------------------------------------------------------------------

/*
  all the extensions. to make a new one: write a function that adds panels and actions,
  and put it in this list. or make one that is loaded, see src/api/smie_api.h. a config chooses which ones to use.
  the order here is the order of the menus, when the config doesn't choose
*/

#include "extensions/smie_ext_basic.h"
#include "extensions/smie_ext_graph.h"
#include "extensions/smie_ext_knobs.h"
#include "extensions/smie_ext_front.h"
#include "extensions/smie_ext_code.h"
#include "extensions/smie_ext_keys.h"
#include "extensions/smie_ext_text.h"
#include "extensions/smie_ext_shortcuts.h"
#include "extensions/smie_ext_loaded.h"
#include "extensions/smie_ext_player.h"

//----------------------------------------------------------------------

const SMIE_Extension SMIE_EXTENSIONS[] = {
  { "files",  SMIE_SetupFiles },
  { "export", SMIE_SetupExport },
  { "edit",   SMIE_SetupEdit },
  { "graph",  SMIE_SetupGraph },
  { "knobs",  SMIE_SetupKnobs },
  { "front",  SMIE_SetupFront },
  { "code",   SMIE_SetupCode },
  { "text",   SMIE_SetupText },
  { "keys",   SMIE_SetupKeys },
  { "log",    SMIE_SetupLog },
  { "player", SMIE_SetupPlayer },
  { "shortcuts", SMIE_SetupShortcuts }
};

//----------

inline const SMIE_Extension* SMIE_FindExtension(const std::string& AName) {
  for (const SMIE_Extension& extension : SMIE_EXTENSIONS) if (AName == extension.name) return &extension;
  return nullptr;
}

inline SMIE_Strings SMIE_GetExtensions() {
  SMIE_Strings result;
  for (const SMIE_Extension& extension : SMIE_EXTENSIONS) result.push_back(extension.name);
  return result;
}

//----------------------------------------------------------------------
#endif
