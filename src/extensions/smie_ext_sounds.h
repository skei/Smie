#ifndef smie_ext_sounds_included
#define smie_ext_sounds_included
//----------------------------------------------------------------------

/*
  choosing a sound file for a module: a menu with the ones in the folder sounds, and a box for all the others.
  used by the inspector, and by the front
*/

#include "app/smie_app.h"

//----------------------------------------------------------------------

inline void SMIE_AskSound(SMIE_App* AApp, const std::string& ANode, const std::string& AFile) {
  SMIE_Document* document = &AApp->document;
  int node = document->graph.findNode(ANode);
  if (node < 0) return;
  std::string path = document->graph.nodes[node].getFile(AFile);
  SMIE_App::Ask ask;
  ask.title  = "Choose a sound file";
  ask.text   = ((path.empty() || (path[0] != '/')) && (path[0] != '~')) ? AApp->sound_folder : SMIE_Folders::shorten(path);
  ask.files  = std::make_shared<SMIE_FileList>(SMIE_SOUND_ENDINGS,document->getFolders().get("sounds"));
  ask.folder = &AApp->sound_folder;
  ask.can_listen = true;
  auto exists = [document](const std::string& AText) { std::error_code ec; return std::filesystem::is_regular_file(document->findSound(AText),ec); };
  ask.about  = [AApp,document,exists](const std::string& AText) -> std::string {
    if (exists(AText)) return SMIE_Folders::shorten(document->findSound(AText));
    int files = AApp->ask.files->countFiles();
    return (files == 0) ? "no .wav, .flac or .aiff files here" : std::to_string(files) + ((files == 1) ? " sound file here" : " sound files here");
  };
  ask.button = [exists](const std::string& AText) -> std::string { return exists(AText) ? "Use it" : ""; };
  ask.done   = [document,ANode,AFile](const std::string& AText) {
    std::string path = SMIE_Config::trim(AText);
    bool in_folder = (path[0] != '/') && (path[0] != '~');
    document->setFile(ANode,AFile,in_folder ? path : document->findSound(path));
  };
  AApp->askText(ask);
  AApp->typing.edit.setCursor(ask.text.size(),false);
}

//----------

inline SMIE_MenuItems SMIE_MakeSoundMenu(SMIE_App* AApp, const std::string& ANode, const std::string& AFile) {
  SMIE_Document* document = &AApp->document;
  SMIE_MenuItems items;
  int node = document->graph.findNode(ANode);
  if (node < 0) return items;
  std::string path = document->graph.nodes[node].getFile(AFile);
  for (const std::string& sound : document->listSounds()) {
    SMIE_MenuItem item;
    item.title = sound;
    item.checked = (sound == path);
    item.run = [document,ANode,AFile,sound]() { document->setFile(ANode,AFile,sound); };
    items.push_back(item);
  }
  SMIE_MenuItem other;
  other.title = "Another file...";
  other.about = "look in your folders, or type where it is";
  other.line = !items.empty();
  other.run = [AApp,ANode,AFile]() { SMIE_AskSound(AApp,ANode,AFile); };
  items.push_back(other);
  SMIE_MenuItem none;
  none.title = "None";
  none.enabled = !path.empty();
  none.run = [document,ANode,AFile]() { document->setFile(ANode,AFile,""); };
  items.push_back(none);
  return items;
}

inline void SMIE_OpenSoundMenu(SMIE_App* AApp, const std::string& ANode, const std::string& AFile, double AXpos, double AYpos) {
  AApp->openPopup(AXpos,AYpos,SMIE_MakeSoundMenu(AApp,ANode,AFile));
}

//----------------------------------------------------------------------
#endif
