/*
  smie on the command line. run it without arguments for help
*/

#include <cstdio>
#include <cstdlib>
#include "app/smie_folders.h"
#include "core/smie_version.h"
#include "cli/smie_module_list.h"
#include "export/smie_export.h"

//----------------------------------------------------------------------

static int printHelp() {
  printf(
    "smie: makes plugins from graphs\n\n"
    "  smie-cli export <file.graph> [options]   write the source code, and build a .clap and a .vst3\n"
    "  smie-cli check  <file.graph> [options]   only look for mistakes\n"
    "  smie-cli modules [options]               list all modules\n"
    "  smie-cli module-list [options]           the same, with what they are for, as markdown\n"
    "  smie-cli --version\n\n"
    "options:\n\n"
    "  --target clap|c   clap = a plugin, both .clap and .vst3 (default)\n"
    "                    c = only the c code, to use in your own project\n"
    "  --out <dir>       where to write (default export/<name>)\n"
    "  --no-build        write the files, but don't build\n"
    "  --toolkit <dir>   where SA_Toolkit2 is (default $SA_TOOLKIT, or beside this project)\n"
    "  --modules <dir>   more modules. can be used several times\n\n"
  );
  return 1;
}

//----------

static bool printErrors(const SMIE_Strings& AErrors) {
  for (const std::string& error : AErrors) fprintf(stderr,"%s\n",error.c_str());
  return !AErrors.empty();
}

//----------

static void printModules(const SMIE_Library& ALibrary) {
  for (const auto& item : ALibrary.getModules()) {
    const SMIE_Module& module = item.second;
    printf("%s\n",module.name.c_str());
    for (const SMIE_Pin& pin : module.inputs) {
      std::string text = pin.same_as.empty() ? SMIE_FloatToText(pin.value) : pin.same_as + (pin.or_same_as.empty() ? "" : " or " + pin.or_same_as);
      if (pin.type == SMIE_PIN_SPECTRUM) { printf("  in  spectrum %s\n",pin.name.c_str()); continue; }
      printf("  in  %-6s %s = %s",SMIE_GetPinTypeName(pin.type),pin.name.c_str(),text.c_str());
      if (SMIE_HasNames(pin)) printf(" (%s)",SMIE_GetShow(pin));
      else if (pin.type == SMIE_PIN_PARAM) printf(" (%s to %s%s%s)",SMIE_FloatToText(pin.min_value).c_str(),SMIE_FloatToText(pin.max_value).c_str(),pin.unit.empty() ? "" : " ",pin.unit.c_str());
      printf("\n");
    }
    for (const SMIE_Pin& pin : module.outputs) printf("  out %-6s %s\n",SMIE_GetPinTypeName(pin.type),pin.name.c_str());
  }
}

//----------------------------------------------------------------------

int main(int argc, char** argv) {
  if (argc < 2) return printHelp();
  std::string command = argv[1];
  if ((command == "--help") || (command == "-h") || (command == "-?") || (command == "help")) { printHelp(); return 0; }
  if (command == "--version") { printf("smie %s\n",SMIE_VERSION); return 0; }
  std::string file;
  std::string target = "clap";
  std::string out;
  std::string home = SMIE_FindHome("");
  std::string toolkit = SMIE_FindToolkit(home,"");
  SMIE_Strings module_dirs;
  bool build = true;

  for (int i=2; i<argc; i++) {
    std::string arg = argv[i];
    if (arg == "--no-build") { build = false; continue; }
    if (arg.compare(0,2,"--") != 0) {
      if (!file.empty()) return printHelp();
      file = arg;
      continue;
    }
    if (i + 1 >= argc) return printHelp();
    std::string value = argv[++i];
    if      (arg == "--target")   target = value;
    else if (arg == "--out")      out = value;
    else if (arg == "--toolkit")  toolkit = value;
    else if (arg == "--modules")  module_dirs.push_back(value);
    else return printHelp();
  }
  if ((target != "clap") && (target != "c")) return printHelp();

  // a broken module only matters if the graph uses it, and then check() says so

  SMIE_Library library;
  SMIE_Folders folders(home);
  printErrors(folders.readSettings());
  SMIE_Strings all = folders.getAll("modules");
  for (size_t i=all.size(); i-- > 0; ) {                    // yours replace the ones with the same names
    std::error_code ec;
    if ((i + 1 < all.size()) && !std::filesystem::exists(all[i],ec)) continue;
    SMIE_Library part;
    printErrors(part.loadDirectory(all[i]));
    library.replaceWith(part);
  }
  for (const std::string& dir : module_dirs) printErrors(library.loadDirectory(dir));

  library.sound_folders = folders.getAll("sounds");
  library.picture_folders = folders.getAll("pictures");
  library.link_folders = folders.getLibraries();
  if (command == "modules") { printModules(library); return 0; }
  if (command == "module-list") { SMIE_PrintModuleList(library,folders); return 0; }
  if (file.empty() || ((command != "export") && (command != "check"))) return printHelp();

  std::string text;
  if (!SMIE_ReadFile(file,&text)) return printErrors({ file + ": can't read file" });
  SMIE_Graph graph;
  std::string error = graph.parse(file,text);
  if (!error.empty()) return printErrors({ error });

  std::string prefix = SMIE_CodeGenerator::makePrefix(graph.info.name);
  if (command == "check") {
    SMIE_CodeOptions options;
    options.prefix = prefix;
    SMIE_CodeGenerator generator(graph,library,options);
    if (printErrors(generator.generate()) || printErrors(SMIE_Exporter::checkPictures(graph,library,generator))) return 1;
    printf("%s: ok\n",file.c_str());
    return 0;
  }

  SMIE_ExportOptions options;
  std::error_code ec;
  options.directory = out.empty() ? "export/" + prefix : out;
  options.toolkit = std::filesystem::absolute(toolkit,ec).lexically_normal().string();
  options.optimize = folders.getExport("optimize");
  if (!graph.info.theme.empty()) printErrors(options.theme.load(folders.find("themes",graph.info.theme + ".cfg")));
  for (const std::string& name : graph.getBoxThemes()) printErrors(options.box_themes[name].load(folders.find("themes",name + ".cfg")));
  if (target == "clap") options.templates = home + "/templates/clap";
  std::string needs;
  if (printErrors(SMIE_Exporter::write(graph,library,prefix,options,&needs))) return 1;
  printf("wrote %s\n",options.directory.c_str());
  if (!needs.empty()) printf("it only works where this is installed: %s\n",needs.c_str());
  if ((target != "clap") || !build) return 0;

  std::string script = std::filesystem::absolute(options.directory + "/build.sh",ec).string();
  if (system(("bash " + SMIE_ShellQuote(script)).c_str()) != 0) return printErrors({ "the build failed" });
  printf("built %s/%s.clap and .vst3\n",options.directory.c_str(),prefix.c_str());
  return 0;
}
