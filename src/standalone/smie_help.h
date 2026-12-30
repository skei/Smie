#ifndef smie_help_included
#define smie_help_included
//----------------------------------------------------------------------

/*
  what is written by smie --help, and smie --help config
*/

#include <stdio.h>
#include <string>

//----------------------------------------------------------------------

static const char* SMIE_HELP = R"(smie: makes plugins from graphs

  smie                    continues where you were
  smie file.graph         opens a graph, or another file if the config is for text
  smie --config <name>    starts as another program: smie, smie_synth, smie_notes, player, player_synth, text_editor, or one of your own
  smie --help config      how to make a config
  smie --help settings    where files are saved, and options for the export
  smie --help files       which files there are, and where
  smie --version          the version
  smie --info             the version, and what opengl there is. info.sh has more, for bug reports

sound and midi, through jack or pipewire. the same can be in the settings, and most of it is in the menu Sound:

  --out <ports>           where the sound goes: auto (the first sound card), none, or a part of the names, like Scarlett
  --in <ports>            where to get sound from. the same, and --side-in
  --midi-in <ports>       auto is all keyboards. --midi-out is the same, for notes from the graph
  --no-connect            connect nothing, when a session manager does it
  --name <name>           what smie is called in jack
  --tempo <bpm>           when there is no daw
  --transport jack        play and stop together with the others in jack
  --mpe on                each finger has its own channel, on keyboards like push 3. auto finds it out
  --ports                 which ports there are now
  --session <file>        where to remember what is open, so there can be several. it is saved every ten seconds,
                          when smie gets SIGUSR1, and when it is closed or gets SIGTERM

to export without a window, see build/smie-cli. modules are described in docs/modules.md
)";

static const char* SMIE_HELP_CONFIG = R"(a config is a program, or a plugin, made of the parts you choose. copy one from configs/ to
~/.config/smie/name.cfg, change it, and start it with: smie --config name

  [app]
  name       = My tool
  id         = com.yourname.mytool      never change it, the daw uses it to find the plugin
  plugin     = yes                      show it as a plugin in the daw
  extensions = files export edit graph knobs front code text keys log shortcuts
  toolbar    = file.new file.save | edit.undo edit.redo
  menu       = yes                      or the names of the menus to show, like: Patch Sound View
  tabs       = yes                      no: the panels stay where they are
  start      = examples/effects/echo    the graph in a new window
  graphs     = all                      matching: list only the graphs that are the same as type
  type       = effect                   or instrument, or notes
  sound      = yes                      no: only for editing text
  status     = yes                      no: without the line at the bottom
  scale      = 1                        the size of everything, 0.5 to 3
  width      = 1100
  height     = 720

  [layout]
  root       = split-h modules:150 middle:* right:230
  middle     = split-v main:* log:100
  main       = tabs graph* editor code
  right      = tabs inspector knobs

  [keys]
  F5         = file.export_clap

split-h is side by side, split-v is on top of each other, and tabs shows one at a time. each name is a panel, or
another line in [layout]. a size is a number, or * for the rest.

panels:   graph modules inspector knobs front files editor code keys log shortcuts
more:     the extension player has the next and the previous patch. without graph, the front can't be changed
actions:  the panel shortcuts shows all of them, in the View menu

extensions of your own are used in the same way, see extensions/hello
)";

static const char* SMIE_HELP_SETTINGS = R"(settings for all of smie are in ~/.config/smie/settings.cfg. configs/settings.cfg is read first, copy that one.

  [folders]
  modules    = ~/smie/modules           your own modules, and the ones you have changed
  containers = ~/smie/containers
  sounds     = ~/smie/sounds
  graphs     = ~/smie/graphs
  export     = ~/smie/export            the source code of exported plugins
  clap       = ~/.clap                  and the plugins
  vst3       = ~/.vst3

  [libraries]
  folder     = ~/libs/something         for modules that use libraries in unusual places

  [sound]                               when smie is a program of its own
  out        = Scarlett                 auto, none, or a part of the names of the ports. several with , between
  in         = none
  midi_in    = auto                     also side_in and midi_out
  name       = Smie                     in jack
  tempo      = 120
  transport  = own                      or jack, to play and stop with the others
  mpe        = auto                     on or off. each finger has its own channel, on keyboards like push 3

  [export]
  optimize   = -O2                      for gcc
  vendor     = Your name                for new graphs
  url        = https://yourname.com

what the knobs on midi keyboards send is in keyboards.cfg, in the same two places. the one in configs/ says how to write it.
the easy way is in the menu Sound: Knobs on the keyboard

SMIE_HOME says where modules/, configs/ and the others are, if they are not where smie was built.
SA_TOOLKIT says where SA_Toolkit2 is. it is needed for the export
)";

static const char* SMIE_HELP_FILES = R"(  name.mod       a module: its pins, and the c code. see docs/modules.md
  name.h         c functions that several modules can use, beside them. "uses name" in the module
                 "link sndfile" in a module, or "// link: sndfile" here, is a library on this machine.
                 "package cairo" is the same with a name that pkg-config knows
  name.graph     a graph: modules, wires, values, knobs and the front of the plugin
  name.cfg       a config or settings, see smie --help config

  ~/.config/smie/               your configs, settings and extensions
  ~/.local/state/smie/          where panels and windows were, the last session, and text that wasn't saved
  ~/.local/state/smie/deleted/  what you have deleted in the lists. nothing is removed from here by itself
)";

//----------

// returns false if there is no such topic

static bool SMIE_PrintHelp(const std::string& ATopic="") {
  const char* text = nullptr;
  if (ATopic.empty())                                       text = SMIE_HELP;
  if ((ATopic == "config") || (ATopic == "configs"))        text = SMIE_HELP_CONFIG;
  if ((ATopic == "settings") || (ATopic == "export"))       text = SMIE_HELP_SETTINGS;
  if ((ATopic == "files") || (ATopic == "folders"))         text = SMIE_HELP_FILES;
  if (text) printf("%s",text);
  else printf("there is no help about '%s'. there is: config, settings, files\n",ATopic.c_str());
  return (text != nullptr);
}

//----------------------------------------------------------------------
#endif
