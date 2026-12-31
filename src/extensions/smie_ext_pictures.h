#ifndef smie_ext_pictures_included
#define smie_ext_pictures_included
//----------------------------------------------------------------------

/*
  choosing a picture: a menu with the ones in the folder pictures, and a box for all the others.
  used by the front, and for the modules that draw pictures
*/

#include "app/smie_app.h"
#include "extensions/smie_ext_sounds.h"

//----------------------------------------------------------------------

typedef std::function<void(const std::string&)> SMIE_UsePicture;    // with the file, or empty for none

inline void SMIE_AskPicture(SMIE_App* AApp, const std::string& ANow, SMIE_UsePicture AThen) {
  SMIE_Document* document = &AApp->document;
  SMIE_App::Ask ask;
  ask.title  = "Choose a picture";
  ask.text   = (ANow.empty() || (ANow[0] != '/')) ? AApp->picture_folder : SMIE_Folders::shorten(ANow);
  ask.files  = std::make_shared<SMIE_FileList>(SMIE_PICTURE_ENDINGS,document->getFolders().get("pictures"));
  ask.folder = &AApp->picture_folder;
  auto exists = [document](const std::string& AText) { std::error_code ec; return std::filesystem::is_regular_file(document->findPicture(AText),ec); };
  ask.about  = [AApp,document,exists](const std::string& AText) -> std::string {
    if (exists(AText)) return SMIE_Folders::shorten(document->findPicture(AText));
    int files = AApp->ask.files->countFiles();
    return (files == 0) ? "no .png or .jpg files here" : std::to_string(files) + ((files == 1) ? " picture here" : " pictures here");
  };
  ask.button = [exists](const std::string& AText) -> std::string { return exists(AText) ? "Use it" : ""; };
  ask.done   = [document,AThen](const std::string& AText) {
    std::string path = SMIE_Config::trim(AText);
    AThen(((path[0] != '/') && (path[0] != '~')) ? path : document->findPicture(path));
  };
  AApp->askText(ask);
  AApp->typing.edit.setCursor(ask.text.size(),false);
}

//----------

// ANone: what it is called to have none of them, or empty if there must be one

inline SMIE_MenuItems SMIE_MakePictureMenu(SMIE_App* AApp, const std::string& ANow, const std::string& ANone, SMIE_UsePicture AThen) {
  SMIE_MenuItems items;
  for (const std::string& file : AApp->document.listPictures()) {
    SMIE_MenuItem item;
    item.title = file;
    item.checked = (file == ANow);
    item.run = [AThen,file]() { AThen(file); };
    items.push_back(item);
  }
  SMIE_MenuItem other;
  other.title = "Another file...";
  other.about = "look in your folders, or type where it is";
  other.line = !items.empty();
  other.run = [AApp,ANow,AThen]() { SMIE_AskPicture(AApp,ANow,AThen); };
  items.push_back(other);
  if (ANone.empty()) return items;
  SMIE_MenuItem none;
  none.title = ANone;
  none.enabled = !ANow.empty();
  none.run = [AThen]() { AThen(""); };
  items.push_back(none);
  return items;
}

//----------

inline SMIE_MenuItems SMIE_MakeModulePictureMenu(SMIE_App* AApp, const std::string& ANode, const SMIE_ModulePicture& APicture) {
  SMIE_Document* document = &AApp->document;
  int node = document->graph.findNode(ANode);
  if (node < 0) return {};
  std::string name = APicture.name;
  return SMIE_MakePictureMenu(AApp,document->graph.nodes[node].getFile(name),APicture.path.empty() ? "None" : "The module's own",[document,ANode,name](const std::string& AFile) {
    document->setFile(ANode,name,AFile);
  });
}

//----------

// what is in "file" in a module: a sound, or a picture that sound is made of

inline SMIE_MenuItems SMIE_MakeFileMenu(SMIE_App* AApp, const std::string& ANode, const SMIE_Module& AModule, const std::string& AFile) {
  if (!AModule.isImageFile(AFile)) return SMIE_MakeSoundMenu(AApp,ANode,AFile);
  SMIE_Document* document = &AApp->document;
  int node = document->graph.findNode(ANode);
  if (node < 0) return {};
  return SMIE_MakePictureMenu(AApp,document->graph.nodes[node].getFile(AFile),"None",[document,ANode,AFile](const std::string& APath) { document->setFile(ANode,AFile,APath); });
}

//----------------------------------------------------------------------
#endif
