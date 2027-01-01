#ifndef smie_action_help_included
#define smie_action_help_included
//----------------------------------------------------------------------

/*
  what the actions do, in one line. shown at the bottom of the window when the mouse is over
  a line in a menu, or a button in the toolbar
*/

#include <string>

//----------------------------------------------------------------------

// empty if there is nothing about it

inline std::string SMIE_GetActionHelp(const std::string& AId) {
  static const char* const help[][2] = {
    { "file.new",             "begin with an empty graph, an effect, an instrument, or a template" },
    { "file.open",            "show the graphs that can be opened" },
    { "file.open_from",       "open a graph in any folder" },
    { "file.save",            "save the graph with the name of the plugin, or the text you are writing" },
    { "file.save_as",         "save a copy of the graph with another name, here or in another folder, and go on with that one" },
    { "file.export_clap",     "make a CLAP plugin of the graph, and put it where the DAW finds it" },
    { "file.export_vst3",     "make a VST3 plugin of the graph, and put it where the DAW finds it" },
    { "file.export_c",        "write only the C code for the graph, for your own projects" },
    { "patch.next",           "open the next one in the list" },
    { "patch.previous",       "open the one before in the list" },
    { "patch.presets",        "the settings that are saved in this one" },
    { "edit.undo",            "take back the last change" },
    { "edit.redo",            "do again what was taken back" },
    { "edit.cut",             "remove what is selected, and keep it for Paste" },
    { "edit.copy",            "keep a copy of what is selected, for Paste" },
    { "edit.paste",           "put in what was cut or copied last" },
    { "edit.duplicate",       "make a copy of the selected modules, beside them" },
    { "edit.delete",          "remove what is selected" },
    { "edit.select_all",      "select everything" },
    { "view.show_all",        "zoom and move, so the whole graph can be seen" },
    { "view.front",           "show or hide the front, what the user of the finished plugin sees" },
    { "view.larger",          "make text and buttons larger, in all of Smie" },
    { "view.smaller",         "make text and buttons smaller, in all of Smie" },
    { "view.theme",           "choose the colors of Smie, from the files in themes/" },
    { "view.reset",           "put all panels back where the config says" },
    { "song.play",            "start the song from the beginning, or stop it. sequencers and drums can follow it" },
    { "song.tempo",           "how fast the song is" },
    { "song.follow",          "play and stop together with the other programs in JACK, and use their tempo if they have one" },
    { "sound.out",            "which sound card, or other program, to send the sound to" },
    { "sound.in",             "where to get sound from. nothing to begin with, because a microphone and speakers can howl" },
    { "sound.midi_in",        "which keyboards to play with" },
    { "sound.midi_out",       "what the notes and controllers from the graph are sent to" },
    { "sound.knobs",          "the knobs on your midi keyboard: which 8 they turn, and learning a new keyboard" },
    { "view.window",          "move the panel you used last to a window of its own, or back again" },
    { "module.find",          "search in the list of modules" },
    { "module.show",          "knobs on the selected modules: all, then only the main ones if the module has said which, then none" },
    { "module.show_picture",  "what the selected modules draw with gfx: in the graph" },
    { "module.small",         "the selected modules as small as icons, or large again. rest the mouse on an icon to open it for a moment" },
    { "module.new",           "write a new module, from a small example" },
    { "module.edit",          "open the code of the selected module" },
    { "module.setup",         "open a small graph with the selected module, the one in the manual" },
    { "module.uses",          "open the c functions that the selected module shares with others, like fft.h" },
    { "module.copy",          "a new module that begins with the code of the selected one" },
    { "container.pack",       "put the selected modules in one box, with its own pins" },
    { "container.choose",     "put the selected modules in a container that has one of them on at a time, and a list to choose from" },
    { "container.copies",     "put the selected modules in a container that runs several copies of them at the same time, each a little different" },
    { "container.order",      "put the selected effects in a container where they can come in any order. drag the blocks on it, also while it plays" },
    { "container.unpack",     "remove the box, and keep what is inside" },
    { "container.open",       "see and change what is inside the selected container" },
    { "container.leave",      "go back to the graph the container is in" },
    { "container.save",       "put the container in the list of modules, for use in other graphs" },
    { "text.new",             "an empty text" },
    { "text.open",            "find a text file on the disk" },
    { "text.save_as",         "save the text with another name, or in another place" },
    { "text.close",           "close the text in front" },
    { "text.forget",          "throw away changes from before that were not saved. not in text that is open" },
    { "text.find",            "search in the text" },
    { "text.find_next",       "go to the next place with the same words" },
    { "text.find_previous",   "go to the previous place with the same words" }
  };
  for (const auto& line : help) if (AId == line[0]) return line[1];
  return "";
}

//----------------------------------------------------------------------
#endif
