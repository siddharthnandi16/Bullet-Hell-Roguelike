#include "render/stage_select_render.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "raylib.h"

namespace {

// Stage pictures live here. Stage files give the name relative to this folder.
// Assumes the game runs with "Data" as a folder in the working directory, as main does.
constexpr const char* kTextureDir = "Data/textures/";

// Geometry in logic units. The playfield is kPlayW by kPlayH.
constexpr float kStatusH = 56.0f;
constexpr float kFrameAreaH = kPlayH - kStatusH;   // 392
constexpr float kMidSize = 104.0f;                 // hard and easy frames
constexpr float kLargeSize = 184.0f;               // start and final frames
constexpr float kPairGap = 24.0f;                  // between hard and easy in one column
constexpr float kColumnGap = 48.0f;                // between columns; the line runs through it
constexpr float kImageInset = 8.0f;
constexpr float kNameStripH = 24.0f;
constexpr float kCursorPad = 4.0f;
constexpr float kStatusPad = 8.0f;

// Screen pixels
constexpr float kBorderPx = 1.5f;
constexpr float kLinePx = 2.0f;
constexpr float kCursorPx = 2.0f;

// A box in logic units, before scrolling.
struct Box {
    float x, y, w, h;
};

// Left edge of each column, and the total width of the row.
struct Row {
    std::vector<float> column_x;
    float total_w = 0.0f;
};

// Textures loaded so far, by image name. std::map keeps each entry at a fixed address.
std::map<std::string, Texture2D>& texture_cache() {
    static std::map<std::string, Texture2D> cache;
    return cache;
}

// Names that failed to load. Remembered so the warning is printed once, not every frame.
std::set<std::string>& failed_textures() {
    static std::set<std::string> failed;
    return failed;
}

// Returns the picture for an image name, loading it on first use.
// Returns nullptr for an empty name, or for a file that is missing or unreadable.
const Texture2D* stage_texture(const std::string& name) {
    if (name.empty()) return nullptr;

    auto& cache = texture_cache();
    auto found = cache.find(name);
    if (found != cache.end()) return &found->second;

    if (failed_textures().count(name)) return nullptr;

    const std::string path = std::string(kTextureDir) + name;
    if (!FileExists(path.c_str())) {
        std::fprintf(stderr, "warning: stage picture not found: %s\n", path.c_str());
        failed_textures().insert(name);
        return nullptr;
    }

    Texture2D tex = LoadTexture(path.c_str());
    if (tex.id == 0) {
        std::fprintf(stderr, "warning: stage picture could not be loaded: %s\n", path.c_str());
        failed_textures().insert(name);
        return nullptr;
    }

    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return &cache.emplace(name, tex).first->second;
}

float column_width(const StageSelectState& s, std::size_t column) {
    for (const StageFrame& f : s.frames) {
        if (f.column == column && f.is_large()) return kLargeSize;
    }
    return kMidSize;
}

// Columns are spaced by their own width plus a fixed gap, so the gap between
// neighbours is always kColumnGap, even next to a large frame.
Row build_row(const StageSelectState& s) {
    Row row;
    float x = 0.0f;
    for (std::size_t c = 0; c < s.column_count; ++c) {
        row.column_x.push_back(x);
        x += column_width(s, c) + kColumnGap;
    }
    row.total_w = (s.column_count == 0) ? 0.0f : x - kColumnGap;
    return row;
}

Box frame_box(const StageSelectState& s, const Row& row, std::size_t index) {
    const StageFrame& f = s.frames[index];
    const float col_x = row.column_x[f.column];

    if (f.is_large()) {
        return { col_x, (kFrameAreaH - kLargeSize) / 2.0f, kLargeSize, kLargeSize };
    }

    const float pair_h = 2.0f * kMidSize + kPairGap;
    const float top = (kFrameAreaH - pair_h) / 2.0f;
    const float y = (f.difficulty == Difficulty::Hard) ? top : top + kMidSize + kPairGap;
    return { col_x, y, kMidSize, kMidSize };
}

// Scroll so the cursor frame sits at the centre of the playfield, clamped at both ends.
// A row narrower than the playfield is centred instead; the result is then negative.
float scroll_offset(const StageSelectState& s, const Row& row) {
    if (row.total_w <= kPlayW) return (row.total_w - kPlayW) / 2.0f;

    const Box cur = frame_box(s, row, s.cursor);
    const float centre = cur.x + cur.w / 2.0f;
    return std::clamp(centre - kPlayW / 2.0f, 0.0f, row.total_w - kPlayW);
}

// ASSUMPTION: Rgba has r, g, b members. This is the only place that reads them.
Color role(const ContentDatabase& db, const std::string& name) {
    const Rgba& c = db.palette.at(name);   // throws std::out_of_range for an unknown role
    return Color{ c.r, c.g, c.b, 255 };
}

Rectangle to_rect(const Layout& l, float offset, const Box& b) {
    const Vector2 p = ToScreen(l, b.x - offset, b.y);
    return { p.x, p.y, b.w * l.scale, b.h * l.scale };
}

Vector2 to_point(const Layout& l, float offset, float x, float y) {
    return ToScreen(l, x - offset, y);
}

// Largest font size up to wanted_px that fits max_px, never below min_px.
int fit_font(const std::string& text, int max_px, int wanted_px, int min_px) {
    int px = wanted_px;
    while (px > min_px && MeasureText(text.c_str(), px) > max_px) --px;
    return px;
}

void draw_name(const std::string& text, const Rectangle& strip, float scale, Color colour) {
    const int wanted = std::max(8, static_cast<int>(12.0f * scale));
    const int px = fit_font(text, static_cast<int>(strip.width) - 6, wanted, 8);
    const int w = MeasureText(text.c_str(), px);
    const int x = static_cast<int>(strip.x + (strip.width - w) / 2.0f);
    const int y = static_cast<int>(strip.y + (strip.height - px) / 2.0f);
    DrawText(text.c_str(), x, y, px, colour);
}

// Fits the picture inside the slot, keeping its aspect ratio, and centres it.
void draw_picture(const Texture2D& tex, const Rectangle& slot, Color tint) {
    const float tw = static_cast<float>(tex.width);
    const float th = static_cast<float>(tex.height);
    if (tw <= 0.0f || th <= 0.0f) return;

    const float s = std::min(slot.width / tw, slot.height / th);
    const float dw = tw * s;
    const float dh = th * s;
    const Rectangle dest = { slot.x + (slot.width - dw) / 2.0f,
                             slot.y + (slot.height - dh) / 2.0f,
                             dw, dh };
    DrawTexturePro(tex, { 0.0f, 0.0f, tw, th }, dest, { 0.0f, 0.0f }, 0.0f, tint);
}

void draw_frame(const StageFrame& f, const std::string& name, const std::string& image,
                const Box& b, const Layout& l, float offset, const ContentDatabase& db) {
    const bool open = f.enterable();

    const Rectangle r = to_rect(l, offset, b);
    DrawRectangleRec(r, role(db, open ? "stage_frame_fill" : "stage_frame_locked_fill"));
    DrawRectangleLinesEx(r, kBorderPx, role(db, open ? "stage_frame" : "stage_frame_locked"));

    // Image slot. A flat fill if the stage has no picture, or it failed to load.
    const Box slot = { b.x + kImageInset, b.y + kImageInset,
                       b.w - 2.0f * kImageInset,
                       b.h - kImageInset - kNameStripH };
    const Rectangle slot_rect = to_rect(l, offset, slot);
    DrawRectangleRec(slot_rect,
                     role(db, open ? "stage_image_slot" : "stage_frame_locked_fill"));

    if (const Texture2D* tex = stage_texture(image)) {
        // Greyed-out frames show the picture dimmed.
        const Color tint = open ? WHITE : Color{ 110, 110, 110, 255 };
        draw_picture(*tex, slot_rect, tint);
    }

    const Box strip = { b.x, b.y + b.h - kNameStripH, b.w, kNameStripH };
    draw_name(name, to_rect(l, offset, strip), l.scale,
              role(db, open ? "stage_text" : "stage_text_locked"));
}

// One line only: from the cleared frame to the cursor frame. Drawn before the frames,
// so the frames cover the parts of the line that lie over them.
void draw_line(const StageSelectState& s, const Row& row, const Layout& l,
               float offset, const ContentDatabase& db) {
    const std::optional<Difficulty> d = line_difficulty(s);
    if (!d || !s.from) return;

    const Box a = frame_box(s, row, *s.from);
    const Box b = frame_box(s, row, s.cursor);
    const Vector2 p1 = to_point(l, offset, a.x + a.w / 2.0f, a.y + a.h / 2.0f);
    const Vector2 p2 = to_point(l, offset, b.x + b.w / 2.0f, b.y + b.h / 2.0f);

    const char* role_name = (*d == Difficulty::Hard) ? "stage_line_hard" : "stage_line_easy";
    DrawLineEx(p1, p2, kLinePx, role(db, role_name));
}

void draw_cursor(const Box& b, const Layout& l, float offset, Color colour) {
    const Box outline = { b.x - kCursorPad, b.y - kCursorPad,
                          b.w + 2.0f * kCursorPad, b.h + 2.0f * kCursorPad };
    DrawRectangleLinesEx(to_rect(l, offset, outline), kCursorPx, colour);
}

void draw_status(const std::string& text, const Layout& l, const ContentDatabase& db) {
    const Rectangle r = to_rect(l, 0.0f, Box{ 0.0f, kFrameAreaH, kPlayW, kStatusH });
    DrawRectangleRec(r, role(db, "stage_status_fill"));
    DrawRectangleLinesEx(r, kBorderPx, role(db, "stage_frame"));

    const int pad = static_cast<int>(kStatusPad * l.scale);
    const int wanted = std::max(10, static_cast<int>(14.0f * l.scale));
    const int px = fit_font(text, static_cast<int>(r.width) - 2 * pad, wanted, 8);
    const int x = static_cast<int>(r.x) + pad;
    const int y = static_cast<int>(r.y + (r.height - px) / 2.0f);
    DrawText(text.c_str(), x, y, px, role(db, "stage_status_text"));
}

}  // namespace

void draw_stage_select(const StageSelectState& s, const ContentDatabase& db, const Layout& l) {
    DrawRectangleRec(l.play, role(db, "stage_select_bg"));
    if (s.frames.empty()) return;

    const Row row = build_row(s);
    const float offset = scroll_offset(s, row);

    // Clip the frame area so frames scrolled out of view, and long names, stay inside it.
    BeginScissorMode(static_cast<int>(l.play.x), static_cast<int>(l.play.y),
                     static_cast<int>(l.play.width),
                     static_cast<int>(kFrameAreaH * l.scale));

    draw_line(s, row, l, offset, db);

    for (std::size_t i = 0; i < s.frames.size(); ++i) {
        const StageFrame& f = s.frames[i];
        const StageDef& stage = db.stages.at(f.stage_id);
        draw_frame(f, stage.name, stage.image, frame_box(s, row, i), l, offset, db);
    }

    draw_cursor(frame_box(s, row, s.cursor), l, offset, role(db, "stage_cursor"));

    EndScissorMode();

    draw_status(status_text(s), l, db);
}

void unload_stage_select_textures() {
    for (auto& entry : texture_cache()) {
        UnloadTexture(entry.second);
    }
    texture_cache().clear();
    failed_textures().clear();
}
