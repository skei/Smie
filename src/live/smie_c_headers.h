#ifndef smie_c_headers_included
#define smie_c_headers_included
//----------------------------------------------------------------------

/*
  many people have gcc, but not the package with math.h and the other files for programming in C (libc6-dev, or
  build-essential, in Debian, Ubuntu and Mint). the libraries themselves are always there, since everything uses them.

  so when the ordinary way doesn't work, a graph is compiled with the small headers below, and linked directly with
  libm.so.6 and libc.so.6. exporting a plugin still needs the real ones
*/

#include <atomic>
#include <filesystem>
#include <string>

#include "graph/smie_shell.h"
#include "graph/smie_text.h"

//----------------------------------------------------------------------

struct SMIE_CHeader {
  const char* name;
  const char* text;
};

// gcc has its own stddef.h, stdarg.h, stdbool.h and float.h. M_PI isn't in the real math.h either, with -std=c99

static const SMIE_CHeader SMIE_C_HEADERS[] = {

  { "stdint.h", "#include <stdint-gcc.h>\n" },

  { "limits.h",
    "#define CHAR_BIT 8\n"
    "#define SCHAR_MAX 127\n#define SCHAR_MIN (-128)\n#define UCHAR_MAX 255\n"
    "#define CHAR_MAX __SCHAR_MAX__\n#define CHAR_MIN (-__SCHAR_MAX__ - 1)\n"
    "#define SHRT_MAX __SHRT_MAX__\n#define SHRT_MIN (-__SHRT_MAX__ - 1)\n#define USHRT_MAX (__SHRT_MAX__ * 2 + 1)\n"
    "#define INT_MAX __INT_MAX__\n#define INT_MIN (-__INT_MAX__ - 1)\n#define UINT_MAX (__INT_MAX__ * 2U + 1U)\n"
    "#define LONG_MAX __LONG_MAX__\n#define LONG_MIN (-__LONG_MAX__ - 1L)\n#define ULONG_MAX (__LONG_MAX__ * 2UL + 1UL)\n"
    "#define LLONG_MAX __LONG_LONG_MAX__\n#define LLONG_MIN (-__LONG_LONG_MAX__ - 1LL)\n#define ULLONG_MAX (__LONG_LONG_MAX__ * 2ULL + 1ULL)\n" },

  { "math.h",
    "typedef float float_t;\ntypedef double double_t;\n"
    "#define HUGE_VAL __builtin_huge_val()\n#define HUGE_VALF __builtin_huge_valf()\n"
    "#define INFINITY __builtin_inff()\n#define NAN __builtin_nanf(\"\")\n"
    "#define FP_NAN 0\n#define FP_INFINITE 1\n#define FP_ZERO 2\n#define FP_SUBNORMAL 3\n#define FP_NORMAL 4\n"
    "#define fpclassify(x) __builtin_fpclassify(FP_NAN,FP_INFINITE,FP_NORMAL,FP_SUBNORMAL,FP_ZERO,x)\n"
    "#define isnan(x) __builtin_isnan(x)\n#define isinf(x) __builtin_isinf_sign(x)\n#define isfinite(x) __builtin_isfinite(x)\n"
    "#define isnormal(x) __builtin_isnormal(x)\n#define signbit(x) __builtin_signbit(x)\n"
    "#define isgreater(x,y) __builtin_isgreater(x,y)\n#define isgreaterequal(x,y) __builtin_isgreaterequal(x,y)\n"
    "#define isless(x,y) __builtin_isless(x,y)\n#define islessequal(x,y) __builtin_islessequal(x,y)\n"
    "#define islessgreater(x,y) __builtin_islessgreater(x,y)\n#define isunordered(x,y) __builtin_isunordered(x,y)\n"
    "#define F1(name) double name(double); float name##f(float);\n"
    "#define F2(name) double name(double,double); float name##f(float,float);\n"
    "F1(acos) F1(asin) F1(atan) F1(cos) F1(sin) F1(tan) F1(acosh) F1(asinh) F1(atanh) F1(cosh) F1(sinh) F1(tanh)\n"
    "F1(exp) F1(exp2) F1(expm1) F1(log) F1(log10) F1(log1p) F1(log2) F1(logb) F1(cbrt) F1(fabs) F1(sqrt)\n"
    "F1(erf) F1(erfc) F1(lgamma) F1(tgamma) F1(ceil) F1(floor) F1(nearbyint) F1(rint) F1(round) F1(trunc)\n"
    "F2(atan2) F2(hypot) F2(pow) F2(fmod) F2(remainder) F2(copysign) F2(nextafter) F2(fdim) F2(fmax) F2(fmin)\n"
    "#undef F1\n#undef F2\n"
    "double fma(double,double,double);\nfloat fmaf(float,float,float);\n"
    "double frexp(double,int*);\nfloat frexpf(float,int*);\ndouble ldexp(double,int);\nfloat ldexpf(float,int);\n"
    "double scalbn(double,int);\nfloat scalbnf(float,int);\ndouble modf(double,double*);\nfloat modff(float,float*);\n"
    "double remquo(double,double,int*);\nfloat remquof(float,float,int*);\nint ilogb(double);\nint ilogbf(float);\n"
    "long lrint(double);\nlong lrintf(float);\nlong lround(double);\nlong lroundf(float);\n"
    "long long llrint(double);\nlong long llrintf(float);\nlong long llround(double);\nlong long llroundf(float);\n" },

  { "string.h",
    "#include <stddef.h>\n"
    "void* memcpy(void*,const void*,size_t);\nvoid* memmove(void*,const void*,size_t);\nvoid* memset(void*,int,size_t);\n"
    "int memcmp(const void*,const void*,size_t);\nvoid* memchr(const void*,int,size_t);\nsize_t strlen(const char*);\n"
    "int strcmp(const char*,const char*);\nint strncmp(const char*,const char*,size_t);\nchar* strcpy(char*,const char*);\n"
    "char* strncpy(char*,const char*,size_t);\nchar* strcat(char*,const char*);\nchar* strncat(char*,const char*,size_t);\n"
    "char* strchr(const char*,int);\nchar* strrchr(const char*,int);\nchar* strstr(const char*,const char*);\n" },

  { "stdlib.h",
    "#include <stddef.h>\n#define RAND_MAX 2147483647\n"
    "void* malloc(size_t);\nvoid* calloc(size_t,size_t);\nvoid* realloc(void*,size_t);\nvoid free(void*);\n"
    "int abs(int);\nlong labs(long);\nlong long llabs(long long);\nint rand(void);\nvoid srand(unsigned int);\n"
    "int atoi(const char*);\ndouble atof(const char*);\nfloat strtof(const char*,char**);\ndouble strtod(const char*,char**);\n"
    "long strtol(const char*,char**,int);\nunsigned long strtoul(const char*,char**,int);\n"
    "void qsort(void*,size_t,size_t,int (*)(const void*,const void*));\nchar* getenv(const char*);\n" },

  { "stdio.h",
    "#include <stddef.h>\n#include <stdarg.h>\n#define EOF (-1)\n#define SEEK_SET 0\n#define SEEK_CUR 1\n#define SEEK_END 2\n"
    "typedef struct _IO_FILE FILE;\nextern FILE* stdin;\nextern FILE* stdout;\nextern FILE* stderr;\n"
    "int printf(const char*,...);\nint fprintf(FILE*,const char*,...);\nint snprintf(char*,size_t,const char*,...);\nint sprintf(char*,const char*,...);\n"
    "int vsnprintf(char*,size_t,const char*,va_list);\nint sscanf(const char*,const char*,...);\nint puts(const char*);\nint fflush(FILE*);\n"
    "FILE* fopen(const char*,const char*);\nint fclose(FILE*);\nsize_t fread(void*,size_t,size_t,FILE*);\nsize_t fwrite(const void*,size_t,size_t,FILE*);\n"
    "int fseek(FILE*,long,int);\nlong ftell(FILE*);\nchar* fgets(char*,int,FILE*);\n" },

  { "assert.h",
    "#undef assert\n#define assert(x) ((void)0)\n" }

};

//----------------------------------------------------------------------

class SMIE_Gcc {

private:

  // when it has been needed once, it is needed each time

  static std::atomic<bool>& isWithoutHeaders() {
    static std::atomic<bool> without(false);
    return without;
  }

  static void run(const std::string& ABefore, const std::string& AFlags, const std::string& ALibraries, const std::string& ADirectory) {
    SMIE_RunCommand(ABefore + "gcc " + AFlags + " -o " + SMIE_ShellQuote(ADirectory + "/patch.so") + " " + SMIE_ShellQuote(ADirectory + "/patch.c") + " " + ALibraries,ADirectory + "/errors.txt");
  }

  static void runWithoutHeaders(const std::string& ABefore, const std::string& AFlags, const std::string& ALibraries, const std::string& ADirectory) {
    std::error_code ec;
    std::string headers = ADirectory + "/headers";
    std::filesystem::create_directories(headers,ec);
    for (const SMIE_CHeader& header : SMIE_C_HEADERS) SMIE_WriteFile(headers + "/" + header.name,"#pragma once\n" + std::string(header.text));
    run(ABefore,AFlags + " -nostdlib -I" + SMIE_ShellQuote(headers),ALibraries + " -l:libm.so.6 -l:libc.so.6 -lgcc",ADirectory);
  }

public:

  // is it the package with the headers that is missing? then it is one of these, or the files that are linked with everything

  static bool isMissingHeaders(const std::string& AErrors) {
    for (const SMIE_CHeader& header : SMIE_C_HEADERS) {
      if (AErrors.find(std::string("fatal error: ") + header.name + ": No such file") != std::string::npos) return true;
    }
    return (AErrors.find("crti.o: No such file") != std::string::npos) || (AErrors.find("cannot find crti.o") != std::string::npos)
        || (AErrors.find("cannot find -lm\n") != std::string::npos) || (AErrors.find("cannot find -lm:") != std::string::npos)
        || (AErrors.find("cannot find -lc\n") != std::string::npos) || (AErrors.find("cannot find -lc:") != std::string::npos);
  }

  // makes patch.so from patch.c, in the same directory. what gcc says is in errors.txt.
  // ABefore: shell commands that come first, and end with &&, or nothing

  static void compile(const std::string& ABefore, const std::string& AFlags, const std::string& ALibraries, const std::string& ADirectory) {
    if (!isWithoutHeaders()) {
      run(ABefore,AFlags,ALibraries + " -lm",ADirectory);
      std::string errors;
      std::error_code ec;
      if (std::filesystem::exists(ADirectory + "/patch.so",ec)) return;
      if (!SMIE_ReadFile(ADirectory + "/errors.txt",&errors) || !isMissingHeaders(errors)) return;
      isWithoutHeaders() = true;
    }
    runWithoutHeaders(ABefore,AFlags,ALibraries,ADirectory);
  }

  // more about what gcc says, for people who don't know it. empty if there is nothing to add

  static std::string explain(const std::string& AErrors) {
    const std::string install = "in Debian, Ubuntu and Mint: sudo apt install build-essential. install.sh has the names for others";
    if (AErrors.find("gcc: not found") != std::string::npos || (AErrors.find("gcc: command not found") != std::string::npos)) return "gcc isn't installed, and Smie needs it for all sound. " + install;
    if ((AErrors.find("cannot execute") != std::string::npos) || (AErrors.find("error trying to exec") != std::string::npos)) return "a part of gcc is missing. " + install;
    if (isMissingHeaders(AErrors)) return "gcc is there, but not the files for programming in C. " + install;
    return "";
  }

};

//----------------------------------------------------------------------
#endif
