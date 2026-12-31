#ifndef smie_closer_included
#define smie_closer_included
//----------------------------------------------------------------------

/*
  when modules become small, what is below them comes closer, and when they are large again it makes room.
  the one is exactly the opposite of the other, so nothing has to be remembered.

  think of a ruler along the graph, from the top to the bottom. where there are only modules that change, it is
  made shorter, but not more than there is room for the icon and a wire. where a module stays as it is, the ruler does too.
  the order from top to bottom never changes
*/

#include <algorithm>
#include <cmath>
#include <vector>

#define SMIE_ICON_SIZE 36.0f
#define SMIE_ICON_GAP  24.0f        // below, for the wires

//----------------------------------------------------------------------

class SMIE_Closer {

private:

  struct Part {
    double start  = 0.0;
    double length = 0.0;            // when it is large
    double scale  = 1.0;            // when it is small
  };

  std::vector<Part> MParts = {};

public:

  // all the modules. AHeight: when it is large, or as it is if it doesn't change

  void add(float AStart, float AHeight, bool AChanges) {
    Part part;
    part.start = AStart;
    part.length = AHeight + SMIE_ICON_GAP;
    if (AChanges) part.scale = std::min(1.0,(double)(SMIE_ICON_SIZE + SMIE_ICON_GAP) / part.length);
    MParts.push_back(part);
  }

  //----------

  // where a place is afterwards. ACloser: true when they become small

  float move(float APlace, bool ACloser) const {
    std::vector<Part> waiting = MParts, active;
    std::sort(waiting.begin(),waiting.end(),[](const Part& a, const Part& b) { return a.start < b.start; });
    if (waiting.empty() || (APlace <= waiting[0].start)) return APlace;
    double here = waiting[0].start, there = here;           // before and after
    size_t next = 0;
    while (true) {
      while ((next < waiting.size()) && (waiting[next].start <= here + 1e-6)) active.push_back(waiting[next++]);
      double scale = active.empty() ? 1.0 : 0.0;
      for (const Part& part : active) scale = std::max(scale,part.scale);
      double step = APlace - here;                          // to the first thing that happens
      if (next < waiting.size()) step = std::min(step,waiting[next].start - here);
      for (const Part& part : active) step = std::min(step,ACloser ? part.length : part.length * scale);
      step = std::max(step,0.0);
      here += step;
      there += ACloser ? step * scale : step / scale;
      if (here >= APlace - 1e-6) return (float)there;
      for (size_t i=active.size(); i-- > 0; ) {
        active[i].length -= ACloser ? step : step / scale;
        if (active[i].length <= 1e-6) active.erase(active.begin() + i);
      }
    }
  }

};

//----------------------------------------------------------------------
#endif
