#ifndef smie_ext_code_included
#define smie_ext_code_included
//----------------------------------------------------------------------

// extension "code": the c code for the graph, as it is exported. only for reading

#include "app/smie_text_panel.h"

//----------------------------------------------------------------------

class SMIE_CodePanel
: public SMIE_TextPanel {

private:

  std::string     MGraph  = "-";      // what the code was made from
  SMIE_TextBuffer MCode   = {};

public:

  SMIE_CodePanel(SMIE_App* AApp)
  : SMIE_TextPanel(AApp) {
    MBuffer = &MCode;
    MIsReadOnly = true;
    MLanguage = SMIE_Highlighter::C;
  }

  //----------

  void draw() override {
    std::string graph = MDocument->getState() + std::to_string(MDocument->num_loads);
    if (graph != MGraph) {
      MGraph = graph;
      MCode.replaceAll(MDocument->getCode());
      MCode.forgetUndo();
    }
    drawBuffer(getRect());
  }

};

//----------------------------------------------------------------------

inline void SMIE_SetupCode(SMIE_App* AApp) {
  AApp->addPanel("code","C code",new SMIE_CodePanel(AApp));
}

//----------------------------------------------------------------------
#endif
