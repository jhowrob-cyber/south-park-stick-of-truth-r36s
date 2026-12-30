// stickoftruth - ReXGlue Recompiled Project

#include <rex/app/title_app.h>

#include "generated/default/stickoftruth_init.h"

class StickoftruthApp : public rex::app::TitleApp {
 public:
  StickoftruthApp() : TitleApp("stickoftruth", GetRecompiledModule()) {}
};

REX_TITLE_APP(StickoftruthApp)
