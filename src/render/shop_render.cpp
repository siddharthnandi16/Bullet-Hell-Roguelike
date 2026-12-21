#include "render/shop_render.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "raylib.h"

namespace {

// Positions and sizes in logic units. The shop uses the whole playfield.
constexpr float kPortraitX = 328, kPortraitY = 8, kPortraitW = 48, kPortraitH = 56;

constexpr float kDescX = 8, kDescY = 8, kDescW = 312, kDescH = 112;

constexpr float kCurrencyX = 8, kCurrencyY = 300, kCurrencyW = 152, kCurrencyH = 24;

constexpr float kTableX = 168, kTableY = 128, kTableW = 208, kTableH = 226;
constexpr float kTableHeaderH = 18;
constexpr float kRowMaxH = 26;

constexpr float kMenuX = 8, kMenuW = 152;
constexpr float kBuyY = 344, kLeaveY = 378, kButtonH = 28;

constexpr float kStatusY = 408;
constexpr float kLineH = 11;

constexpr float kDialogW = 260, kDialogH = 96;
constexpr float kDialogX = (kPlayW - kDialogW) / 2.0f;
constexpr float kDialogY = (kPlayH - kDialogH) / 2.0f;

// Font sizes in logic units. Scaled to pixels with the layout scale.
constexpr float kFontTitle = 12;
constexpr float kFontRow = 10;
constexpr float kFontBody = 9;
constexpr float kFontLabel = 8;

// Converts logic units to screen pixels.
struct Frame {
    const Layout& l;

    Rectangle rect(float x, float y, float w, float h) const {
        const Vector2 o = ToScreen(l, x, y);
        return Rectangle{o.x, o.y, w * l.scale, h * l.scale};
    }

    int px(float units) const {
        return std::max(1, static_cast<int>(std::lround(units * l.scale)));
    }

    float width_px(float units) const {
        return units * l.scale;
    }
};

struct Colors {
    Color background;
    Color frame;
    Color text;
    Color dim;
    Color accent;
    Color panel;
    Color row;
    Color row_cursor;
    Color warning;
};

Color from_rgba(const Rgba& c) {
    return Color{c.r, c.g, c.b, c.a};
}

Color role(const std::map<std::string, Rgba>& pal, const char* name, Color fallback) {
    const auto it = pal.find(name);
    return it == pal.end() ? fallback : from_rgba(it->second);
}

Colors load_colors(const std::map<std::string, Rgba>& pal) {
    Colors c{};
    c.background = role(pal, "shop_background", BLACK);
    c.frame      = role(pal, "shop_frame", GRAY);
    c.text       = role(pal, "shop_text", RAYWHITE);
    c.dim        = role(pal, "shop_text_dim", GRAY);
    c.accent     = role(pal, "shop_accent", GOLD);
    c.panel      = role(pal, "shop_panel", Color{20, 20, 20, 255});
    c.row        = role(pal, "shop_row", Color{40, 40, 40, 255});
    c.row_cursor = role(pal, "shop_row_cursor", Color{85, 85, 85, 255});
    c.warning    = role(pal, "shop_warning", ORANGE);
    return c;
}

enum class Align { Left, Center, Right };

// Draws one line of text inside a box, vertically centred.
void draw_text_line(const std::string& text, const Rectangle& box, int px,
                    Color color, Align align) {
    if (text.empty()) return;
    const int w = MeasureText(text.c_str(), px);
    float x = box.x;
    if (align == Align::Center) x = box.x + (box.width - w) / 2.0f;
    if (align == Align::Right)  x = box.x + box.width - w;
    const float y = box.y + (box.height - px) / 2.0f;
    DrawText(text.c_str(), static_cast<int>(x), static_cast<int>(y), px, color);
}

// Shortens text with "..." so it fits in max_w pixels.
std::string fit_text(const std::string& text, float max_w, int px) {
    if (MeasureText(text.c_str(), px) <= max_w) return text;
    std::string out = text;
    while (!out.empty() && MeasureText((out + "...").c_str(), px) > max_w) {
        out.pop_back();
    }
    return out + "...";
}

// Greedy word wrap. A single word wider than max_w is placed on its own line
// and is not broken.
std::vector<std::string> wrap_text(const std::string& text, float max_w, int px) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t end = text.find(' ', start);
        if (end == std::string::npos) end = text.size();
        const std::string word = text.substr(start, end - start);
        if (!word.empty()) {
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && MeasureText(candidate.c_str(), px) > max_w) {
                lines.push_back(line);
                line = word;
            } else {
                line = candidate;
            }
        }
        start = end + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::string kind_label(UpgradeKind kind) {
    switch (kind) {
        case UpgradeKind::Stat:    return "STAT";
        case UpgradeKind::Special: return "SPECIAL";
        case UpgradeKind::Weapon:  return "WEAPON";
        case UpgradeKind::Life:    return "LIFE";
    }
    return "?";
}

std::string cooldown_text(int frames) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "Cooldown %.1f s", frames / 60.0);
    return buf;
}

bool owned(const Run& run, const UpgradeDef& u) {
    return run.bought.count(u.id) > 0;
}

bool affordable(const Run& run, const UpgradeDef& u) {
    return run.currency() >= u.price;
}

void draw_portrait(const Frame& f, const Colors& c) {
    const Rectangle r = f.rect(kPortraitX, kPortraitY, kPortraitW, kPortraitH);
    DrawRectangleRec(r, c.panel);
    DrawRectangleLinesEx(r, 1, c.frame);
    draw_text_line("SHOP", r, f.px(kFontLabel), c.dim, Align::Center);
}

void draw_description(const Frame& f, const Colors& c, const Shop& shop,
                      const Run& run, std::size_t cursor) {
    const Rectangle box = f.rect(kDescX, kDescY, kDescW, kDescH);
    DrawRectangleRec(box, c.panel);
    DrawRectangleLinesEx(box, 1, c.frame);

    const auto& items = shop.items();
    if (cursor >= items.size()) {
        draw_text_line("No upgrades on offer.", box, f.px(kFontBody), c.dim, Align::Center);
        return;
    }

    const UpgradeDef& u = items[cursor];
    const float pad = 8;
    const float inner_u = kDescW - 2 * pad;
    const float inner_px = f.width_px(inner_u);

    float y = kDescY + 6;

    // Name
    const Rectangle name_r = f.rect(kDescX + pad, y, inner_u, 16);
    const int title_px = f.px(kFontTitle);
    draw_text_line(fit_text(u.display_name, name_r.width, title_px),
                   name_r, title_px, c.accent, Align::Left);
    y += 18;

    // Kind and price
    const Rectangle meta_r = f.rect(kDescX + pad, y, inner_u, 14);
    const int body_px = f.px(kFontBody);
    draw_text_line(kind_label(u.kind), meta_r, body_px, c.dim, Align::Left);
    const Color price_color = owned(run, u) ? c.dim
                            : affordable(run, u) ? c.text : c.warning;
    draw_text_line("Cost " + std::to_string(u.price), meta_r, body_px,
                   price_color, Align::Right);
    y += 16;

    // Cooldown, specials only
    const bool has_cooldown = u.kind == UpgradeKind::Special
                           && u.cooldown_frames.has_value()
                           && *u.cooldown_frames > 0;
    if (has_cooldown) {
        draw_text_line(cooldown_text(*u.cooldown_frames),
                       f.rect(kDescX + pad, y, inner_u, 14), body_px, c.dim, Align::Left);
        y += 14;
    }
    y += 2;

    // Description, wrapped. Lines that do not fit are dropped.
    const float bottom = kDescY + kDescH - 4;
    for (const std::string& line : wrap_text(u.description, inner_px, body_px)) {
        if (y + kLineH > bottom) break;
        draw_text_line(line, f.rect(kDescX + pad, y, inner_u, kLineH), body_px,
                       c.text, Align::Left);
        y += kLineH;
    }
}

void draw_currency(const Frame& f, const Colors& c, const Run& run) {
    draw_text_line("Currency: " + std::to_string(run.currency()),
                   f.rect(kCurrencyX, kCurrencyY, kCurrencyW, kCurrencyH),
                   f.px(kFontRow), c.text, Align::Left);
}

void draw_table(const Frame& f, const Colors& c, const Shop& shop,
                const Run& run, const ShopScreenState& s) {
    const auto& items = shop.items();
    const bool focused = s.focus == ShopFocus::Offers;

    const Rectangle box = f.rect(kTableX, kTableY, kTableW, kTableH);
    DrawRectangleRec(box, c.panel);
    DrawRectangleLinesEx(box, focused ? 2 : 1, focused ? c.accent : c.frame);

    // Column layout (logic units, left edge of each column)
    constexpr float kKindX = kTableX + 6,  kKindW = 44;
    constexpr float kNameX = kTableX + 56, kNameW = 82;
    constexpr float kPriceX = kTableX + kTableW - 66, kPriceW = 60;

    // Header
    const int hpx = f.px(kFontLabel);
    draw_text_line("KIND", f.rect(kKindX, kTableY, kKindW, kTableHeaderH), hpx, c.dim, Align::Left);
    draw_text_line("NAME", f.rect(kNameX, kTableY, kNameW, kTableHeaderH), hpx, c.dim, Align::Left);
    draw_text_line("PRICE", f.rect(kPriceX, kTableY, kPriceW, kTableHeaderH), hpx, c.dim, Align::Right);
    DrawRectangleRec(f.rect(kTableX, kTableY + kTableHeaderH, kTableW, 1), c.frame);

    if (items.empty()) {
        draw_text_line("Nothing on offer.",
                       f.rect(kTableX, kTableY + kTableHeaderH, kTableW, kTableH - kTableHeaderH),
                       f.px(kFontBody), c.dim, Align::Center);
        return;
    }

    // Rows shrink if there are more offers than fit, so none are hidden.
    const float avail = kTableH - kTableHeaderH;
    const float row_h = std::min(kRowMaxH, avail / static_cast<float>(items.size()));
    const int rpx = f.px(kFontRow);
    const int kindpx = f.px(kFontLabel);

    for (std::size_t i = 0; i < items.size(); ++i) {
        const UpgradeDef& u = items[i];
        const float y = kTableY + kTableHeaderH + row_h * static_cast<float>(i);
        const bool sel = i == s.cursor;
        const bool grey = owned(run, u) || !affordable(run, u);
        const Color text_color = grey ? c.dim : c.text;
        const Color price_color = owned(run, u) ? c.dim
                                : affordable(run, u) ? c.text : c.warning;

        if (sel) {
            DrawRectangleRec(f.rect(kTableX + 1, y, kTableW - 2, row_h),
                             focused ? c.row_cursor : c.row);
        }

        const Rectangle kind_r = f.rect(kKindX, y, kKindW, row_h);
        draw_text_line(fit_text(kind_label(u.kind), kind_r.width, kindpx),
                       kind_r, kindpx, text_color, Align::Left);

        const Rectangle name_r = f.rect(kNameX, y, kNameW, row_h);
        draw_text_line(fit_text(u.display_name, name_r.width, rpx),
                       name_r, rpx, text_color, Align::Left);

        draw_text_line(std::to_string(u.price),
                       f.rect(kPriceX, y, kPriceW, row_h), rpx, price_color, Align::Right);
    }
}

void draw_button(const Frame& f, const Colors& c, float y, const std::string& label,
                 bool selected, bool disabled) {
    const Rectangle r = f.rect(kMenuX, y, kMenuW, kButtonH);
    DrawRectangleRec(r, selected ? c.row_cursor : c.panel);
    DrawRectangleLinesEx(r, selected ? 2 : 1, selected ? c.accent : c.frame);
    draw_text_line(label, r, f.px(kFontRow), disabled ? c.dim : c.text, Align::Center);
}

void draw_menu(const Frame& f, const Colors& c, const Shop& shop,
               const Run& run, const ShopScreenState& s) {
    const bool menu_focused = s.focus == ShopFocus::Menu;

    // Buy is greyed when the highlighted offer cannot be bought.
    const bool buy_blocked = shop.items().empty()
                          || !offer_block_reason(shop, run, s.cursor).empty();

    draw_button(f, c, kBuyY, "BUY",
                menu_focused && s.menu_cursor == kMenuBuy, buy_blocked);
    draw_button(f, c, kLeaveY, "LEAVE",
                menu_focused && s.menu_cursor == kMenuLeave, false);
}

void draw_status(const Frame& f, const Colors& c, const ShopScreenState& s) {
    if (s.status.empty()) return;
    const int px = f.px(kFontBody);
    const std::vector<std::string> lines = wrap_text(s.status, f.width_px(kMenuW), px);
    float y = kStatusY;
    for (std::size_t i = 0; i < lines.size() && i < 2; ++i) {
        draw_text_line(lines[i], f.rect(kMenuX, y, kMenuW, kLineH), px, c.warning, Align::Left);
        y += kLineH;
    }
}

void draw_dialog(const Frame& f, const Colors& c, const Shop& shop,
                 const Run& run, const ShopScreenState& s) {
    if (s.dialog == ShopDialog::None) return;

    DrawRectangleRec(f.rect(0, 0, kPlayW, kPlayH), Color{0, 0, 0, 170});

    const Rectangle box = f.rect(kDialogX, kDialogY, kDialogW, kDialogH);
    DrawRectangleRec(box, c.panel);
    DrawRectangleLinesEx(box, 2, c.accent);

    const float inner_u = kDialogW - 24;
    const float inner_px = f.width_px(inner_u);
    const int title_px = f.px(kFontTitle);
    const int body_px = f.px(kFontRow);
    const int hint_px = f.px(kFontLabel);

    auto line_at = [&](float y_u, float h_u) {
        return f.rect(kDialogX + 12, y_u, inner_u, h_u);
    };

    if (s.dialog == ShopDialog::ConfirmBuy) {
        const auto& items = shop.items();
        if (s.cursor >= items.size()) return;
        const UpgradeDef& u = items[s.cursor];

        const Rectangle t = line_at(kDialogY + 14, 18);
        draw_text_line(fit_text("Buy " + u.display_name + "?", inner_px, title_px),
                       t, title_px, c.accent, Align::Center);
        draw_text_line("for " + std::to_string(u.price) + " currency. You will have "
                           + std::to_string(run.currency() - u.price) + ".",
                       line_at(kDialogY + 42, 14), body_px, c.text, Align::Center);
        draw_text_line("Enter: yes     Escape: no",
                       line_at(kDialogY + kDialogH - 22, 14), hint_px, c.dim, Align::Center);
        return;
    }

    // ShopDialog::Bought
    draw_text_line(fit_text("Bought " + s.bought_name + ".", inner_px, title_px),
                   line_at(kDialogY + 14, 18), title_px, c.accent, Align::Center);
    draw_text_line("Currency left: " + std::to_string(run.currency()),
                   line_at(kDialogY + 42, 14), body_px, c.text, Align::Center);
    draw_text_line("Enter: continue",
                   line_at(kDialogY + kDialogH - 22, 14), hint_px, c.dim, Align::Center);
}

}  // namespace

void draw_shop(const Shop& shop, const Run& run, const ShopScreenState& s,
               const Layout& layout, const std::map<std::string, Rgba>& palette) {
    const Frame f{layout};
    const Colors c = load_colors(palette);

    const Rectangle area = f.rect(0, 0, kPlayW, kPlayH);
    DrawRectangleRec(area, c.background);
    DrawRectangleLinesEx(area, 1, c.frame);

    draw_portrait(f, c);
    draw_description(f, c, shop, run, s.cursor);
    draw_currency(f, c, run);
    draw_table(f, c, shop, run, s);
    draw_menu(f, c, shop, run, s);
    draw_status(f, c, s);
    draw_dialog(f, c, shop, run, s);
}