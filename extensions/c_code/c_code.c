/* File > Export C code: only the c code for the graph, for your own projects. to export/<name>/ */

#include <stdio.h>
#include <sys/stat.h>
#include "smie_api.h"

static int write_file(const char* path, const char* text) {
  FILE* file = fopen(path,"w");
  int ok;
  if (!file) return 0;
  ok = (fputs(text,file) >= 0);
  return (fclose(file) == 0) && ok;
}

static void run(void* self) {
  const smie_host* host = (const smie_host*)self;
  const char* code = host->get_code(host);
  const char* header = host->get_code_header(host);
  const char* name = host->get_code_name(host);
  char directory[2000];
  char path[2300];
  char text[2400];
  int ok;
  if (!code || !header) { host->fail(host,"there is a mistake in the graph, so there is no code to export"); return; }
  snprintf(directory,sizeof(directory),"%s/%s",host->get_folder(host,"export"),name);
  mkdir(directory,0777);
  snprintf(path,sizeof(path),"%s/%s.h",directory,name);
  ok = write_file(path,header);
  snprintf(path,sizeof(path),"%s/%s.c",directory,name);
  ok = ok && write_file(path,code);
  snprintf(text,sizeof(text),ok ? "wrote %s" : "%s: can't write file",path);
  if (ok) host->say(host,text);
  else host->fail(host,text);
}

static void* start(const smie_host* host) {
  smie_action action = { "file.export_c", "Export C code", "File", NULL, (void*)host, run, NULL, NULL };
  host->add_action(host,&action);
  return (void*)host;
}

SMIE_EXTENSION("C code",start,NULL)
