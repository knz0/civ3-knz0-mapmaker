/* The map as a picture. */
#pragma once
#include "imgui.h"
#include "map.h"

/* what the preview calls a resource: L and R are common and rare luxuries */
struct Mark { ImU32 back; const char* letter; ImU32 ink; const char* name; };
extern const Mark MARKS[8];                         /* the strategic resources */

struct Sheet { double s, x, y; };                   /* tiles are s wide each way from their middle; the map's top left corner is at (x,y) */
void draw_ground(ImDrawList* d, const World& w, Sheet at, ImVec2 a, ImVec2 b);
void draw_marks(ImDrawList* d, const World& w, Sheet at, ImVec2 a, ImVec2 b, bool starts, bool resources, const bool marked[8]);
/* a small picture of a whole map */
void picture(const World& w, uint32_t* out, int width, int height, int stride);
