// This file implements or exercises the deprecated spellings on purpose.
#define IMKIT_DEPRECATED(message)
#include <imkit/components.h>
#include <imkit/widgets.h>
#include "component_internal.h"
#include "draw_internal.h"
#include "part_style_internal.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <iterator>
#include <vector>

namespace imkit {
namespace {
using detail::SemanticItem;
ImVec4 Mix(ImVec4 a, ImVec4 b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
}
ImVec4 Accent(const Theme *t) {
    return t ? t->colors.accent : ImGui::GetStyleColorVec4(ImGuiCol_CheckMark);
}
ImVec4 Status(StatusKind kind, const Theme *t) {
    if (!t)
        return ImGui::GetStyleColorVec4(kind == StatusKind::Neutral ? ImGuiCol_TextDisabled
                                                                    : ImGuiCol_CheckMark);
    switch (kind) {
    case StatusKind::Success:
        return t->colors.success;
    case StatusKind::Warning:
        return t->colors.warning;
    case StatusKind::Error:
    case StatusKind::Live:
        return t->colors.destructive;
    case StatusKind::Active:
        return t->colors.accent;
    default:
        return t->colors.muted;
    }
}
bool Contains(const char *text, const char *query) {
    // ASCII case folding only. UTF-8 non-ASCII bytes are compared unchanged.
    auto fold = [](unsigned char c) { return c < 128 ? static_cast<unsigned char>(std::tolower(c)) : c; };
    std::string a = text, b = query;
    for (auto &c : a)
        c = static_cast<char>(fold(static_cast<unsigned char>(c)));
    for (auto &c : b)
        c = static_cast<char>(fold(static_cast<unsigned char>(c)));
    return a.find(b) != std::string::npos;
}
} // namespace
namespace {
// The colours of an ActionButton or IconActionButton and the width of its frame.
struct ButtonPalette {
    ImVec4 fill, text, hovered, active;
    ImVec4 border;     // Only SubtleDestructive has its own; the other variants use ImGuiCol_Border.
    ImVec4 focus;      // ImGuiCol_NavCursor as it was before the button hides ImGui's own ring.
    float borderSize = 0;
    bool solid = false, subtleDestructive = false, filled = false;
};
ButtonPalette MakeButtonPalette(ActionVariant variant, const Theme *t, const ImGuiStyle &style) {
    ButtonPalette p;
    p.subtleDestructive = variant == ActionVariant::SubtleDestructive;
    p.solid = variant == ActionVariant::Primary || variant == ActionVariant::Destructive;
    p.filled = variant != ActionVariant::Ghost && !p.subtleDestructive;
    const ImVec4 destructive = t ? t->colors.destructive : ImVec4(.68f, .20f, .25f, 1);
    p.fill = style.Colors[ImGuiCol_Button];
    p.text = style.Colors[ImGuiCol_Text];
    if (variant == ActionVariant::Primary) {
        p.fill = Accent(t);
        // Without a theme the accent comes from the style, which may be light (a yellow brand): pick readable ink.
        p.text = t ? t->colors.onAccent : detail::InkOn(p.fill);
    }
    if (variant == ActionVariant::Destructive) {
        p.fill = destructive;
        p.text = t ? t->colors.onDestructive : ImVec4(1, 1, 1, 1);
    }
    if (p.subtleDestructive) {
        p.fill = destructive;
        p.fill.w *= .12f;
        p.text = destructive;
    }
    if (variant == ActionVariant::Ghost)
        p.fill.w = 0;
    const ImVec4 tone = p.subtleDestructive ? destructive : Accent(t);
    p.hovered = detail::MixColor(p.fill, tone, .18f);
    p.active = detail::MixColor(p.fill, tone, .32f);
    p.border = p.subtleDestructive ? destructive : style.Colors[ImGuiCol_Border];
    if (p.subtleDestructive)
        p.border.w *= .58f;
    // Solid and ghost buttons are drawn without a frame, unless the theme is outlined and every button carries it.
    const bool borderless = (p.solid || variant == ActionVariant::Ghost) && !detail::IsOutlined(style);
    float frameBorder = style.FrameBorderSize;
    // A theme may give buttons a heavier outline than other frames; keep it in step with the UI scale.
    if (t && t->stroke.button > 0)
        frameBorder = t->stroke.border > 0 && style.FrameBorderSize > 0 ? style.FrameBorderSize * t->stroke.button / t->stroke.border
                                                                       : t->stroke.button;
    p.borderSize = borderless ? 0.f : p.subtleDestructive ? std::max(1.f, frameBorder) : frameBorder;
    // The primary action may carry an outline of its own, even in a theme whose other frames are hairlines.
    if (variant == ActionVariant::Primary && t && t->stroke.primary > 0) {
        p.border = t->stroke.primaryColor.w > 0 ? t->stroke.primaryColor : t->semantic.onAccent;
        p.borderSize = t->stroke.border > 0 && style.FrameBorderSize > 0 ? style.FrameBorderSize * t->stroke.primary / t->stroke.border
                                                                         : t->stroke.primary;
    }
    p.focus = style.Colors[ImGuiCol_NavCursor];
    return p;
}
struct PushedButtonStyle {
    int colors = 0, vars = 0;
};
// ImKit always paints button frames itself (smooth corners, skins, hard shadows), so ImGui's own frame, border and
// focus ring are made invisible; PaintButtonFrame draws them instead.
PushedButtonStyle PushButtonPalette(const ButtonPalette &p) {
    const ImVec4 clear{0, 0, 0, 0};
    ImGui::PushStyleColor(ImGuiCol_Button, clear);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, clear);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, clear);
    ImGui::PushStyleColor(ImGuiCol_Text, p.text);
    ImGui::PushStyleColor(ImGuiCol_Border, clear);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, clear);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
    return {6, 1};
}
std::string_view VisibleLabel(const char *label) {
    const std::string_view full = label ? label : "";
    return full.substr(0, full.find("##"));
}
void PopButtonPalette(PushedButtonStyle pushed) {
    ImGui::PopStyleColor(pushed.colors);
    ImGui::PopStyleVar(pushed.vars);
}
// Paints the frame of the item just submitted as a transparent button: the hard shadow, then the skin's frame or the
// default one, then the focus ring. Returns how far the content moves while the button sinks onto its shadow.
ImVec2 PaintButtonFrame(const ButtonPalette &p, ActionVariant variant, const ComponentOptions &o, float hover) {
    const auto &style = ImGui::GetStyle();
    const Theme *t = o.theme;
    auto *draw = ImGui::GetWindowDrawList();
    ImVec2 minimum = ImGui::GetItemRectMin(), maximum = ImGui::GetItemRectMax();
    const bool active = ImGui::IsItemActive(), hovered = ImGui::IsItemHovered(), focused = ImGui::IsItemFocused();
    const float rounding = style.FrameRounding;
    ImVec2 shift{0, 0};
    if (t && t->elevation.hard && p.filled) {
        if (active) {
            shift = {t->elevation.offset.x * style.FontScaleMain, t->elevation.offset.y * style.FontScaleMain};
            minimum = {minimum.x + shift.x, minimum.y + shift.y};
            maximum = {maximum.x + shift.x, maximum.y + shift.y};
        } else {
            DrawShadow(*t, draw, minimum, maximum, rounding, ElevationLevel::Raised);
        }
    }
    SkinFrame frame;
    frame.draw = draw;
    frame.min = minimum;
    frame.max = maximum;
    frame.rounding = rounding;
    frame.part = SkinPart::Button;
    frame.variant = variant;
    frame.hovered = hovered;
    frame.active = active;
    frame.focused = focused;
    frame.disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    frame.hover = hover;
    if (!detail::TrySkin(t, frame)) {
        const SurfaceStyle surfaceStyle = t ? t->surfaceStyle : detail::CurrentSurfaceStyle();
        const bool isDark = t ? (t->scheme == ColorScheme::Dark) : detail::CurrentIsDark();
        const bool elevated = !frame.disabled && !active && p.filled && !(t && t->elevation.hard);
        detail::DrawSurfaceRect(draw, minimum, maximum, active ? p.active : hovered ? p.hovered : p.fill, rounding,
                                surfaceStyle, isDark, elevated);
        if (frame.disabled && t && t->stroke.dashedDisabled) {
            const float width = std::max(1.f, p.borderSize > 0 ? p.borderSize : style.FrameBorderSize);
            detail::DrawDashedRect(draw, minimum, maximum, rounding, ImGui::GetColorU32(p.border), width, std::max(3.f, width * 2.5f));
        } else if (p.borderSize > 0) {
            detail::AddSmoothRect(draw, minimum, maximum, ImGui::GetColorU32(p.border), rounding, p.borderSize);
        }
    }
    if (focused && ImGui::GetIO().NavVisible)
        detail::DrawFocusGlow(draw, minimum, maximum, rounding, 1.f, p.focus, t ? t->stroke.focus : 2.f);
    return shift;
}
// Draws the label of a button whose frame ImKit painted, placed and clipped the way ImGui::Button would.
void DrawButtonLabel(const char *label, ImVec4 color, ImVec2 shift) {
    const std::string_view full = label ? label : "";
    const auto visible = full.substr(0, full.find("##"));
    if (visible.empty())
        return;
    const auto &style = ImGui::GetStyle();
    const ImVec2 a{ImGui::GetItemRectMin().x + shift.x, ImGui::GetItemRectMin().y + shift.y};
    const ImVec2 b{ImGui::GetItemRectMax().x + shift.x, ImGui::GetItemRectMax().y + shift.y};
    const ImVec2 text = ImGui::CalcTextSize(visible.data(), visible.data() + visible.size());
    const ImVec2 at{a.x + style.FramePadding.x + std::max(0.f, b.x - a.x - style.FramePadding.x * 2 - text.x) * style.ButtonTextAlign.x,
                    a.y + style.FramePadding.y + std::max(0.f, b.y - a.y - style.FramePadding.y * 2 - text.y) * style.ButtonTextAlign.y};
    const ImVec4 clip{a.x, a.y, b.x, b.y};
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), at, ImGui::GetColorU32(color), visible.data(),
                                        visible.data() + visible.size(), 0.f, &clip);
}
// The mark of the one action to press next: a chevron at the trailing edge, and a ring that spreads once when the button
// starts being drawn with the mark. The start is remembered per item in ImGui storage, so no host state is needed.
void DrawCallToAction(ImGuiID id, const ButtonPalette &palette, const ComponentOptions &o, ImVec2 shift) {
    const auto &style = ImGui::GetStyle();
    auto *draw = ImGui::GetWindowDrawList();
    const ImVec2 a{ImGui::GetItemRectMin().x + shift.x, ImGui::GetItemRectMin().y + shift.y};
    const ImVec2 b{ImGui::GetItemRectMax().x + shift.x, ImGui::GetItemRectMax().y + shift.y};
    const bool rtl = o.locale && o.locale->direction == TextDirection::RTL;
    const float size = ImGui::GetFontSize() * .32f;
    const float cx = rtl ? a.x + style.FramePadding.x + size : b.x - style.FramePadding.x - size;
    const float cy = (a.y + b.y) * .5f;
    const float dir = rtl ? -1.f : 1.f;
    const ImVec2 chevron[3] = {{cx - size * .5f * dir, cy - size}, {cx + size * .5f * dir, cy}, {cx - size * .5f * dir, cy + size}};
    draw->AddPolyline(chevron, 3, ImGui::GetColorU32(palette.text), ImDrawFlags_None, std::max(1.5f, size * .35f));
    if ((ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0)
        return;
    auto *storage = ImGui::GetStateStorage();
    ImGui::PushID(static_cast<int>(id));
    const ImGuiID seenKey = ImGui::GetID("imkit-cta-seen");
    const ImGuiID startKey = ImGui::GetID("imkit-cta-start");
    ImGui::PopID();
    const int frame = ImGui::GetFrameCount();
    const int lastSeen = storage->GetInt(seenKey, -10);
    if (lastSeen < frame - 1)
        storage->SetFloat(startKey, static_cast<float>(ImGui::GetTime()));
    storage->SetInt(seenKey, frame);
    const bool animate = !(o.theme && (!o.theme->motion.enabled || o.theme->motion.reducedMotion));
    if (!animate)
        return;
    constexpr float kRingSeconds = .9f;
    const float elapsed = static_cast<float>(ImGui::GetTime()) - storage->GetFloat(startKey, -100.f);
    if (elapsed < 0.f || elapsed > kRingSeconds)
        return;
    const float t = elapsed / kRingSeconds;
    const float eased = 1.f - (1.f - t) * (1.f - t);
    const float grow = ImGui::GetFontSize() * .7f * eased;
    ImVec4 ring = Accent(o.theme);
    ring.w = .55f * (1.f - t);
    detail::AddSmoothRect(draw, {a.x - grow, a.y - grow}, {b.x + grow, b.y + grow}, ImGui::GetColorU32(ring),
                          style.FrameRounding + grow, 2.f);
}
float SizeScaleX(ControlSize size) {
    return size == ControlSize::Sm ? .75f : size == ControlSize::Lg ? 1.25f : 1.f;
}
float TargetControlHeight(ControlSize size) {
    const auto &style = ImGui::GetStyle();
    if (size == ControlSize::Sm)
        return std::round(ImGui::GetFontSize() + std::max(4.f, style.FramePadding.y));
    if (size == ControlSize::Lg)
        return std::round(ImGui::GetFrameHeight() * 1.25f);
    return ImGui::GetFrameHeight();
}
struct ControlSizeScope {
    bool pushedPadding = false;
    bool pushedFont = false;
    explicit ControlSizeScope(ControlSize size) {
        if (size == ControlSize::Md)
            return;
        const auto &style = ImGui::GetStyle();
        const float baseFont = ImGui::GetFontSize();
        const float targetFont = size == ControlSize::Sm ? std::max(10.f, std::round(baseFont * .88f))
                                                         : baseFont;
        if (targetFont != baseFont) {
            ImGui::PushFont(ImGui::GetFont(), targetFont);
            pushedFont = true;
        }
        const float targetH = TargetControlHeight(size);
        const float padX = std::max(4.f, std::round(style.FramePadding.x * SizeScaleX(size)));
        const float padY = std::max(2.f, (targetH - ImGui::GetFontSize()) * .5f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {padX, padY});
        pushedPadding = true;
    }
    ~ControlSizeScope() {
        if (pushedPadding)
            ImGui::PopStyleVar();
        if (pushedFont)
            ImGui::PopFont();
    }
};
} // namespace
float ActionButtonMinimumWidth() { return ImGui::GetFontSize() * 3.f; }
float ActionButtonWidth(const char *label) {
    const auto visible = VisibleLabel(label);
    const float text = ImGui::CalcTextSize(visible.data(), visible.data() + visible.size()).x;
    return std::max(text + ImGui::GetStyle().FramePadding.x * 2.f, ActionButtonMinimumWidth());
}
float ActionRowWidth(std::span<const char *const> labels) {
    float width = 0.f;
    for (const char *label : labels)
        width = std::max(width, ActionButtonWidth(label));
    return width;
}
bool ActionButton(const char *label, ActionVariant variant, const ImVec2 &size, ComponentOptions options) {
    ControlSizeScope sizeScope(options.size);
    const auto *t = options.theme;
    auto &style = ImGui::GetStyle();
    const ButtonPalette palette = MakeButtonPalette(variant, t, style);
    const auto pushed = PushButtonPalette(palette);
    const auto id = ImGui::GetID(label);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0)); // The label is drawn after the frame.
    // A call to action reserves room for its trailing chevron when the width follows the label.
    const float ctaSpace = options.callToAction ? ImGui::GetFontSize() * 1.2f : 0.f;
    ImVec2 buttonSize = size;
    // A width that follows the label never drops below four text heights, so short labels stay easy to hit.
    if (size.x == 0.f)
        buttonSize.x = ActionButtonWidth(label) + ctaSpace;
    // With a chevron, the label starts at the padding and the chevron takes the room after it.
    const bool ctaAutoWidth = ctaSpace > 0.f && size.x == 0.f;
    if (ctaAutoWidth)
        ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.f, style.ButtonTextAlign.y));
    bool pressed = ImGui::Button(label, buttonSize);
    ImGui::PopStyleColor();
    if(ImGui::IsItemFocused()) ImGui::SetNavCursorVisible(true);
    // An empty reason means the host explains it itself; null keeps the generic word.
    if((ImGui::GetItemFlags()&ImGuiItemFlags_Disabled)!=0 &&
       ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) &&
       !(options.disabledReason && !*options.disabledReason))
        ImGui::SetTooltip("%s",options.disabledReason?options.disabledReason:"Unavailable");
    pressed = SemanticItem(options,label,accessibility::SemanticRole::Button,accessibility::SemanticAction::Press) || pressed;
    const float hover = detail::Ease(options, id, ImGui::IsItemHovered() ? 1.f : 0.f);
    const ImVec2 shift = PaintButtonFrame(palette, variant, options, hover);
    auto *draw = ImGui::GetWindowDrawList();
    if (std::isfinite(options.progress) && options.progress >= 0.f) {
        // The work the button started, as a fill from the leading edge under the label, clipped to the button's shape.
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        const float inset = std::max(1.f, palette.borderSize);
        const ImVec2 lo{a.x + shift.x + inset, a.y + shift.y + inset}, hi{b.x + shift.x - inset, b.y + shift.y - inset};
        const float fraction = std::clamp(options.progress, 0.f, 1.f);
        const bool rtl = options.locale && options.locale->direction == TextDirection::RTL;
        const float width = (hi.x - lo.x) * fraction;
        ImVec4 fill = palette.solid ? palette.text : Accent(t);
        fill.w = palette.solid ? .22f : .28f;
        if (width > 0) {
            draw->PushClipRect(rtl ? ImVec2{hi.x - width, lo.y} : lo, rtl ? hi : ImVec2{lo.x + width, hi.y}, true);
            detail::AddSmoothRectFilled(draw, lo, hi, ImGui::GetColorU32(fill), std::max(0.f, style.FrameRounding - inset));
            draw->PopClipRect();
        }
    }
    DrawButtonLabel(label, palette.text, shift);
    if (ctaAutoWidth)
        ImGui::PopStyleVar();
    if (options.callToAction)
        DrawCallToAction(id, palette, options, shift);
    if (options.animation && hover > 0) {
        // Hover is a soft tonal wash that fades in; no outline.
        auto color = palette.solid ? ImVec4(1, 1, 1, 1) : Accent(t);
        color.w = (palette.solid ? .10f : .08f) * hover;
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        detail::AddSmoothRectFilled(draw, {a.x + shift.x, a.y + shift.y}, {b.x + shift.x, b.y + shift.y}, ImGui::GetColorU32(color),
                                    style.FrameRounding);
    }
    PopButtonPalette(pushed);
    return pressed;
}
void DrawAtlasIcon(const IconAtlas& atlas,IconId icon,ImVec2 position,float size,ImU32 tint=0) {
    const auto scale=ImGui::GetIO().DisplayFramebufferScale;
    const float pixels=size*std::max({1.f,scale.x,scale.y});
    int level=5;
    for(int i=0;i<5;++i) if(IconPixelSizes[i]>=pixels) {level=i;break;}
    const auto texture=atlas.textures[static_cast<std::size_t>(level)];
    if(!GetIconInfo(icon) || texture.GetTexID()==ImTextureID{}) return;
    const auto region=GetIconRegion(icon,IconPixelSizes[static_cast<std::size_t>(level)]);
    ImGui::GetWindowDrawList()->AddImage(texture,position,{position.x+size,position.y+size},
                                         region.uv0,region.uv1,tint!=0?tint:ImGui::GetColorU32(ImGuiCol_Text));
}
bool ActionButton(const char *label, const IconAtlas *icons, IconId icon,
                  ActionVariant variant, const ImVec2 &size, ComponentOptions options) {
    if (!icons || icon == IconId::Count || !GetIconInfo(icon))
        return ActionButton(label, variant, size, options);
    ControlSizeScope sizeScope(options.size);
    const auto *t = options.theme;
    auto &style = ImGui::GetStyle();
    const ButtonPalette palette = MakeButtonPalette(variant, t, style);
    const auto pushed = PushButtonPalette(palette);
    const auto id = ImGui::GetID(label);
    const std::string_view visible = VisibleLabel(label);
    const float iconSize = std::max(12.f, ImGui::GetFontSize());
    const ImVec2 textSize = visible.empty()
        ? ImVec2(0, 0)
        : ImGui::CalcTextSize(visible.data(), visible.data() + visible.size());
    const float gap = visible.empty() ? 0.f : style.ItemInnerSpacing.x;
    const float contentWidth = iconSize + gap + textSize.x;
    const float ctaSpace = options.callToAction ? ImGui::GetFontSize() * 1.2f : 0.f;
    ImVec2 buttonSize = size;
    if (buttonSize.x == 0.f) {
        const float autoW = contentWidth + style.FramePadding.x * 2.f + ctaSpace;
        buttonSize.x = std::max(autoW, visible.empty() ? ImGui::GetFrameHeight() : ActionButtonMinimumWidth());
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0));
    bool pressed = ImGui::Button(label, buttonSize);
    ImGui::PopStyleColor();
    if (ImGui::IsItemFocused())
        ImGui::SetNavCursorVisible(true);
    if ((ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0 &&
        ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) &&
        !(options.disabledReason && !*options.disabledReason))
        ImGui::SetTooltip("%s", options.disabledReason ? options.disabledReason : "Unavailable");
    pressed = SemanticItem(options, label, accessibility::SemanticRole::Button, accessibility::SemanticAction::Press) || pressed;
    const float hover = detail::Ease(options, id, ImGui::IsItemHovered() ? 1.f : 0.f);
    const ImVec2 shift = PaintButtonFrame(palette, variant, options, hover);
    auto *draw = ImGui::GetWindowDrawList();
    if (std::isfinite(options.progress) && options.progress >= 0.f) {
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        const float inset = std::max(1.f, palette.borderSize);
        const ImVec2 lo{a.x + shift.x + inset, a.y + shift.y + inset}, hi{b.x + shift.x - inset, b.y + shift.y - inset};
        const float fraction = std::clamp(options.progress, 0.f, 1.f);
        const bool rtl = options.locale && options.locale->direction == TextDirection::RTL;
        const float width = (hi.x - lo.x) * fraction;
        ImVec4 fill = palette.solid ? palette.text : Accent(t);
        fill.w = palette.solid ? .22f : .28f;
        if (width > 0) {
            draw->PushClipRect(rtl ? ImVec2{hi.x - width, lo.y} : lo, rtl ? hi : ImVec2{lo.x + width, hi.y}, true);
            detail::AddSmoothRectFilled(draw, lo, hi, ImGui::GetColorU32(fill), std::max(0.f, style.FrameRounding - inset));
            draw->PopClipRect();
        }
    }
    const ImVec2 a{ImGui::GetItemRectMin().x + shift.x, ImGui::GetItemRectMin().y + shift.y};
    const ImVec2 b{ImGui::GetItemRectMax().x + shift.x, ImGui::GetItemRectMax().y + shift.y};
    const float innerW = std::max(0.f, b.x - a.x - style.FramePadding.x * 2.f - ctaSpace);
    const float alignX = (options.callToAction && size.x == 0.f) ? 0.f : style.ButtonTextAlign.x;
    const float startX = a.x + style.FramePadding.x + std::max(0.f, innerW - contentWidth) * alignX;
    const ImU32 ink = ImGui::GetColorU32(palette.text);
    const ImVec4 clip{a.x, a.y, b.x, b.y};
    draw->PushClipRect({a.x + 1.f, a.y}, {std::max(a.x + 1.f, b.x - 1.f), b.y}, true);
    DrawAtlasIcon(*icons, icon, {startX, a.y + (b.y - a.y - iconSize) * .5f}, iconSize, ink);
    if (!visible.empty()) {
        const ImVec2 textAt{startX + iconSize + gap, a.y + (b.y - a.y - textSize.y) * .5f};
        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), textAt, ink,
                      visible.data(), visible.data() + visible.size(), 0.f, &clip);
    }
    draw->PopClipRect();
    if (options.callToAction)
        DrawCallToAction(id, palette, options, shift);
    if (options.animation && hover > 0) {
        auto color = palette.solid ? ImVec4(1, 1, 1, 1) : Accent(t);
        color.w = (palette.solid ? .10f : .08f) * hover;
        detail::AddSmoothRectFilled(draw, a, b, ImGui::GetColorU32(color), style.FrameRounding);
    }
    PopButtonPalette(pushed);
    return pressed;
}
bool CompactIconButton(const char *id, const IconAtlas &atlas, IconId icon,
                       const char *tooltip, ActionVariant variant, ComponentOptions options) {
    ControlSizeScope sizeScope(options.size);
    const auto *t = options.theme;
    auto &style = ImGui::GetStyle();
    const ButtonPalette palette = MakeButtonPalette(variant, t, style);
    const auto pushed = PushButtonPalette(palette);
    const float h = ImGui::GetFrameHeight();
    const float iconSize = std::max(12.f, ImGui::GetFontSize());
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0));
    bool pressed = ImGui::Button(id ? id : "##compact-icon-btn", ImVec2(h, h));
    ImGui::PopStyleColor();
    if (ImGui::IsItemFocused())
        ImGui::SetNavCursorVisible(true);
    pressed = SemanticItem(options, tooltip && *tooltip ? tooltip : (id ? id : ""),
                           accessibility::SemanticRole::Button, accessibility::SemanticAction::Press) || pressed;
    const float hover = detail::Ease(options, ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f);
    const ImVec2 shift = PaintButtonFrame(palette, variant, options, hover);
    const ImVec2 a{ImGui::GetItemRectMin().x + shift.x, ImGui::GetItemRectMin().y + shift.y};
    const ImVec2 b{ImGui::GetItemRectMax().x + shift.x, ImGui::GetItemRectMax().y + shift.y};
    DrawAtlasIcon(atlas, icon, {a.x + (b.x - a.x - iconSize) * .5f, a.y + (b.y - a.y - iconSize) * .5f},
                  iconSize, ImGui::GetColorU32(palette.text));
    if ((ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused())) {
        const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
        if (disabled && options.disabledReason && *options.disabledReason)
            ImGui::SetTooltip("%s", options.disabledReason);
        else if (tooltip && *tooltip)
            ImGui::SetTooltip("%s", tooltip);
    }
    PopButtonPalette(pushed);
    return pressed;
}
bool IconActionButton(const char *id, const IconAtlas &atlas, IconId icon,
                      const char *label, const char *description, ActionVariant variant,
                      ComponentOptions options) {
    ControlSizeScope sizeScope(options.size);
    const auto *t = options.theme;
    auto &style = ImGui::GetStyle();
    const ButtonPalette palette = MakeButtonPalette(variant, t, style);
    const auto pushed = PushButtonPalette(palette);
    const float iconSize = std::max(12.f, ImGui::GetFontSize());
    const auto visibleLabel=VisibleLabel(label);
    const auto labelSize=ImGui::CalcTextSize(visibleLabel.data(),visibleLabel.data()+visibleLabel.size());
    const float gap=visibleLabel.empty()?0.f:style.ItemInnerSpacing.x;
    const float height=std::max(ImGui::GetFrameHeight(),std::max(iconSize,labelSize.y)+2*style.FramePadding.y);
    // An icon alone is a square; with a label the width follows the label like ActionButton.
    const ImVec2 extent{visibleLabel.empty()?height:std::max(iconSize+gap+labelSize.x+2*style.FramePadding.x,ActionButtonMinimumWidth()),
                        height};
    std::array<char,1024> widgetLabel{};
    std::snprintf(widgetLabel.data(),widgetLabel.size(),"%.*s##%s",
                  static_cast<int>(std::min<std::size_t>(visibleLabel.size(),900)),
                  visibleLabel.data(),id?id:"");
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0,0,0,0));
    const bool pressedByWidget=ImGui::Button(widgetLabel.data(),extent);
    ImGui::PopStyleColor();
    if(ImGui::IsItemFocused()) ImGui::SetNavCursorVisible(true);
    const ImVec2 shift = PaintButtonFrame(palette, variant, options,
                                          detail::Ease(options, ImGui::GetItemID(), ImGui::IsItemHovered() ? 1.f : 0.f));
    const auto minimum=ImVec2{ImGui::GetItemRectMin().x+shift.x,ImGui::GetItemRectMin().y+shift.y};
    const float iconX=visibleLabel.empty()?(extent.x-iconSize)*.5f:style.FramePadding.x;
    DrawAtlasIcon(atlas,icon,{minimum.x+iconX,
                             minimum.y+(extent.y-iconSize)*.5f},iconSize);
    ImGui::GetWindowDrawList()->AddText(
        {minimum.x+style.FramePadding.x+iconSize+gap,
         minimum.y+(extent.y-labelSize.y)*.5f},ImGui::GetColorU32(ImGuiCol_Text),
        visibleLabel.data(),visibleLabel.data()+visibleLabel.size());
    bool pressed = SemanticItem(options, label, accessibility::SemanticRole::Button,
                                accessibility::SemanticAction::Press) || pressedByWidget;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || ImGui::IsItemFocused()) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32.f);
        // An icon-only button has no label: its description is the name.
        if (!visibleLabel.empty())
            ImGui::TextUnformatted(visibleLabel.data(), visibleLabel.data() + visibleLabel.size());
        const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
        if (disabled && options.disabledReason && *options.disabledReason)
            ImGui::TextDisabled("%s", options.disabledReason);
        else if (description && *description)
            ImGui::TextUnformatted(description);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    PopButtonPalette(pushed);
    return pressed;
}
bool IconButton(const char *id, ImGuiDir direction, const char *accessibleLabel, ComponentOptions options) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0)); // The stock arrow is replaced below.
    bool pressed = ImGui::ArrowButton(id, direction);
    ImGui::PopStyleColor();
    const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    detail::DrawChevron(ImGui::GetWindowDrawList(), {(a.x + b.x) * .5f, (a.y + b.y) * .5f}, (b.y - a.y) * .36f,
                        ImGui::GetColorU32(ImGui::GetStyleColorVec4(ImGuiCol_Text)), direction);
    pressed = SemanticItem(options,accessibleLabel,accessibility::SemanticRole::Button,accessibility::SemanticAction::Press) || pressed;
    if (ImGui::IsItemHovered() || ImGui::IsItemFocused())
        ImGui::SetTooltip("%s", accessibleLabel);
    return pressed;
}
bool Toggle(const char *label, bool *value, ComponentOptions options) {
    const auto id = ImGui::GetID(label);
    const ImGuiCol hidden[] = {ImGuiCol_FrameBg,       ImGuiCol_FrameBgHovered,
                               ImGuiCol_FrameBgActive, ImGuiCol_CheckboxSelectedBg,
                               ImGuiCol_CheckMark,     ImGuiCol_Border};
    for (auto color : hidden)
        ImGui::PushStyleColor(color, ImVec4(0, 0, 0, 0));
    // The hit square is toggleHeightScale font heights (1.75 by default): a switch needs less height than a 30 px control.
    // The ImKit checkbox sizes its square from boxSize, so the switch passes its own size rather than frame padding.
    const float toggleScale = detail::CurrentParts().toggleHeightScale;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {ImGui::GetStyle().FramePadding.x, std::max(1.f, ImGui::GetFontSize() * (toggleScale - 1.f) * .5f)});
    CheckboxStyle square; // Part lengths are design pixels.
    const auto &partTheme = detail::CurrentPartTheme();
    const float designScale = std::max(.01f, partTheme.applied ? partTheme.scale : ImGui::GetStyle().FontScaleMain);
    square.boxSize = std::round(ImGui::GetFontSize() * toggleScale) / designScale;
    for (PartState state : {PartState::Rest, PartState::Hover, PartState::Pressed, PartState::On, PartState::Disabled}) {
        square.colors[state].fill = ImVec4(0, 0, 0, 0); // The switch draws itself below; the square only lays out.
        square.colors[state].border = ImVec4(0, 0, 0, 0);
        square.colors[state].mark = ImVec4(0, 0, 0, 0);
    }
    bool changed = imkit::Checkbox(label, value, square);
    ImGui::PopStyleVar();
    if(SemanticItem(options,label,accessibility::SemanticRole::Toggle,accessibility::SemanticAction::Toggle,*value)) {
        *value=!*value; changed=true;
    }
    ImGui::PopStyleColor(6);
    auto min = ImGui::GetItemRectMin();
    float h = ImGui::GetItemRectSize().y, round = h * .5f;
    auto &style = ImGui::GetStyle();
    float position = *value ? 1.f : 0.f;
    if (options.animation) {
        auto motion = options.theme ? options.theme->motion : Motion{};
        position = options.animation->Update(id, position, ImGui::GetIO().DeltaTime, motion.controlSeconds,
                                             ImGui::GetFrameCount(), motion.enabled && !motion.reducedMotion, motion.easing);
    }
    auto *d = ImGui::GetWindowDrawList();
    const ImVec4 off = detail::WithAlpha(style.Colors[ImGuiCol_Text], .22f);
    auto fill = detail::MixColor(off, Accent(options.theme), position);
    auto thumb = detail::MixColor(ImVec4(1, 1, 1, 1), options.theme ? options.theme->colors.onAccent : ImVec4(1, 1, 1, 1), position);
    // Fit in native checkbox's square so label layout and hit target remain native.
    const float trackHeight = h * .6f, trackWidth = std::min(h, trackHeight * 1.8f);
    const float y = min.y + (h - trackHeight) * .5f;
    // An outline takes room from inside the track, so the thumb shrinks with it.
    const float inset = detail::IsOutlined(style) ? style.FrameBorderSize * .5f : 0.f;
    const float thumbRadius = std::max(2.f, trackHeight * .5f - 2.5f - inset);
    d->AddRectFilled({min.x, y}, {min.x + trackWidth, y + trackHeight}, ImGui::GetColorU32(fill), trackHeight * .5f);
    if (detail::IsOutlined(style))
        detail::DrawOutline(d, {min.x, y}, {min.x + trackWidth, y + trackHeight}, trackHeight * .5f);
    else if (position < .99f)
        d->AddRect({min.x, y}, {min.x + trackWidth, y + trackHeight},
                   ImGui::GetColorU32(detail::WithAlpha(style.Colors[ImGuiCol_Text], .16f * (1.f - position))),
                   trackHeight * .5f, ImDrawFlags_None, 1.f);
    // The thumb overshoots slightly mid-travel, then settles.
    const float travel = position + std::sin(position * 3.14159265f) * .06f;
    const float left = min.x + trackHeight * .5f, right = min.x + trackWidth - trackHeight * .5f;
    const ImVec2 thumbCenter{left + (right - left) * travel, y + trackHeight * .5f};
    d->AddCircleFilled({thumbCenter.x, thumbCenter.y + 1.f}, thumbRadius + .5f, IM_COL32(0, 0, 0, 48));
    d->AddCircleFilled(thumbCenter, thumbRadius, ImGui::GetColorU32(thumb));
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
        detail::DrawFocusGlow(d, {min.x, y}, {min.x + trackWidth, y + trackHeight}, trackHeight * .5f, 1.f,
                              style.Colors[ImGuiCol_NavCursor], 1.5f);
    return changed;
}
bool IndeterminateCheckbox(const char *label, CheckState *value) {
    bool checked = *value == CheckState::Checked;
    bool mixed = *value == CheckState::Mixed;
    bool changed = imkit::Checkbox(label, &checked);
    if (changed)
        *value = mixed ? CheckState::Checked : checked ? CheckState::Checked : CheckState::Unchecked;
    if (mixed && !changed) {
        auto p = ImGui::GetItemRectMin();
        float h = ImGui::GetItemRectSize().y;
        ImGui::GetWindowDrawList()->AddLine({p.x + h * .27f, p.y + h * .5f}, {p.x + h * .73f, p.y + h * .5f},
                                            ImGui::GetColorU32(ImGuiCol_CheckMark), 2);
    }
    return changed;
}
bool Segmented(const char *id, int *selected, std::span<const char *const> labels, ComponentOptions options) {
    bool changed = false;
    if (labels.empty())
        return false;
    ControlSizeScope sizeScope(options.size);
    const auto &style = ImGui::GetStyle();
    const float inset = detail::CurrentParts().segmentedInset, height = ImGui::GetFrameHeight();
    const int count = static_cast<int>(labels.size());
    std::array<float, 32> widths{}, lefts{};
    float total = 0;
    for (int i = 0; i < std::min(count, 32); ++i) {
        widths[i] = ImGui::CalcTextSize(labels[i], nullptr, true).x + style.FramePadding.x * 2;
        lefts[i] = total;
        total += widths[i];
    }
    const int shown = std::min(count, 32);
    ImGui::PushID(id);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    // Submit the whole control first so a preceding SameLine() applies to it, not to the first segment.
    ImGui::Dummy({total + inset * 2, height});
    const ImVec2 after = ImGui::GetCursorScreenPos();
    auto *draw = ImGui::GetWindowDrawList();
    const float rounding = style.FrameRounding;
    const float thumbRounding = std::max(0.f, rounding - inset);
    const ImVec2 trackMax{origin.x + total + inset * 2, origin.y + height};
    detail::AddSmoothRectFilled(draw, origin, trackMax, ImGui::GetColorU32(detail::WithAlpha(style.Colors[ImGuiCol_Text], .08f)),
                                rounding);
    if (detail::IsOutlined(style))
        detail::AddSmoothRect(draw, origin, trackMax, ImGui::GetColorU32(ImGuiCol_Border), rounding, style.FrameBorderSize);
    // The raised thumb glides between segments (fractional index while animating).
    float index = static_cast<float>(std::clamp(*selected, 0, shown - 1));
    if (options.animation) {
        const auto motion = options.theme ? options.theme->motion : Motion{};
        index = options.animation->Update(ImGui::GetID("##segment-thumb"), index, ImGui::GetIO().DeltaTime,
                                          motion.controlSeconds, ImGui::GetFrameCount(),
                                          motion.enabled && !motion.reducedMotion, motion.easing);
    }
    const int lower = std::clamp(static_cast<int>(std::floor(index)), 0, shown - 1);
    const int upper = std::min(lower + 1, shown - 1);
    const float blend = index - static_cast<float>(lower);
    const float thumbLeft = lefts[lower] + (lefts[upper] - lefts[lower]) * blend;
    const float thumbWidth = widths[lower] + (widths[upper] - widths[lower]) * blend;
    const ImVec2 thumbMin{origin.x + inset + thumbLeft, origin.y + inset},
        thumbMax{origin.x + inset + thumbLeft + thumbWidth, origin.y + height - inset};
    // Only the chosen segment is filled, in the accent, so the choice reads at a glance without relying on a shadow.
    const ImVec4 thumb = options.theme ? options.theme->colors.accent : style.Colors[ImGuiCol_CheckMark];
    const ImVec4 onThumb = options.theme ? options.theme->colors.onAccent : detail::InkOn(thumb);
    const SurfaceStyle surfaceStyle = options.theme ? options.theme->surfaceStyle : detail::CurrentSurfaceStyle();
    const bool isDark = options.theme ? (options.theme->scheme == ColorScheme::Dark) : detail::CurrentIsDark();
    detail::DrawSurfaceRect(draw, thumbMin, thumbMax, thumb, thumbRounding, surfaceStyle, isDark, true);
    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, detail::WithAlpha(style.Colors[ImGuiCol_Text], .06f));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, detail::WithAlpha(style.Colors[ImGuiCol_Text], .10f));
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {.5f, .5f});
    for (int i = 0; i < shown; ++i) {
        ImGui::SetCursorScreenPos({origin.x + inset + lefts[i], origin.y + inset});
        ImGui::PushID(i);
        const bool active = *selected == i;
        ImGui::PushStyleColor(ImGuiCol_Text, active ? onThumb : style.Colors[ImGuiCol_Text]);
        const bool hit = ImGui::Selectable(labels[i], false, 0, {widths[i], height - inset * 2});
        ImGui::PopStyleColor();
        if (hit | SemanticItem(options, labels[i], accessibility::SemanticRole::Radio,
                               accessibility::SemanticAction::Select, active)) {
            changed = *selected != i;
            *selected = i;
        }
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    ImGui::SetCursorScreenPos(after);
    ImGui::PopID();
    return changed;
}
bool SearchableCombo(const char *label, int *selected, std::span<const char *const> labels, char *search,
                     std::size_t capacity, std::span<const bool> disabled, ComponentOptions options) {
    const char *preview =
        *selected >= 0 && *selected < static_cast<int>(labels.size()) ? labels[*selected] : "";
    bool changed = false;
    if (imkit::BeginCombo(label, preview)) {
        if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        ImGui::InputTextWithHint("##search", options.locale?options.locale->Text("search","Search..."):"Search...", search, capacity);
        SemanticItem(options,label,accessibility::SemanticRole::TextField,accessibility::SemanticAction::Focus);
        for (int i = 0; i < static_cast<int>(labels.size()); ++i)
            if (Contains(labels[i], search)) {
                ImGui::PushID(i);
                ImGui::BeginDisabled(i < static_cast<int>(disabled.size()) && disabled[i]);
                if (imkit::Selectable(labels[i], *selected == i)) {
                    changed = *selected != i;
                    *selected = i;
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }
        imkit::EndCombo();
    }
    return changed;
}
bool InputScalarWithUnit(const char *label, ImGuiDataType type, void *value, const char *unit,
                         const void *step, const void *fast, const char *format, ImGuiInputTextFlags flags) {
    ImGui::PushID(label);
    ImGui::BeginGroup();
    bool changed = ImGui::InputScalar("##value", type, value, step, fast, format, flags);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", unit);
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}
bool DragFloatWithUnit(const char *label, float *value, const char *unit, float speed, float minimum,
                       float maximum, const char *format, ImGuiSliderFlags flags) {
    ImGui::PushID(label);
    ImGui::BeginGroup();
    bool changed = imkit::DragFloat("##value", value, speed, minimum, maximum, format, flags);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", unit);
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}
bool InputVector3WithUnit(const char *label, float *value, const char *unit, const char *format) {
    bool changed = false;
    ImGui::PushID(label);
    ImGui::BeginGroup();
    const float available = ImGui::CalcItemWidth();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label, std::strstr(label, "##"));
    if (unit && *unit) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", unit);
    }
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool stacked = available < 240.f;
    const float width = stacked ? std::max(72.f, available) : (available - 2 * spacing) / 3;
    const char *axes[] = {"X", "Y", "Z"};
    const ImGuiCol colors[] = {ImGuiCol_PlotLines, ImGuiCol_PlotHistogram, ImGuiCol_CheckMark};
    for (int i = 0; i < 3; ++i) {
        if (i && !stacked)
            ImGui::SameLine();
        ImGui::PushID(i);
        ImGui::BeginGroup();
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImGui::GetStyleColorVec4(colors[i]), "%s", axes[i]);
        ImGui::SameLine(0, spacing * .5f);
        ImGui::SetNextItemWidth(std::max(45.f, width - ImGui::CalcTextSize(axes[i]).x - spacing * .5f));
        changed |= imkit::InputFloat("##value", value + i, 0, 0, format);
        ImGui::EndGroup();
        ImGui::PopID();
    }
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}
bool DragVector3WithUnit(const char *label, float *value, const char *unit, float speed,
                         float minimum, float maximum, const char *format, ImGuiSliderFlags flags) {
    bool changed = false;
    ImGui::PushID(label);
    ImGui::BeginGroup();
    const float available = ImGui::CalcItemWidth();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label, std::strstr(label, "##"));
    if (unit && *unit) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", unit);
    }
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool stacked = available < 240.f;
    const float width = stacked ? std::max(72.f, available) : (available - 2 * spacing) / 3;
    const char *axes[] = {"X", "Y", "Z"};
    const ImGuiCol colors[] = {ImGuiCol_PlotLines, ImGuiCol_PlotHistogram, ImGuiCol_CheckMark};
    for (int i = 0; i < 3; ++i) {
        if (i && !stacked)
            ImGui::SameLine();
        ImGui::PushID(i);
        ImGui::BeginGroup();
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImGui::GetStyleColorVec4(colors[i]), "%s", axes[i]);
        ImGui::SameLine(0, spacing * .5f);
        ImGui::SetNextItemWidth(std::max(45.f, width - ImGui::CalcTextSize(axes[i]).x - spacing * .5f));
        changed |= imkit::DragFloat("##value", value + i, speed, minimum, maximum, format, flags);
        ImGui::EndGroup();
        ImGui::PopID();
    }
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}
bool CompactIconActionButton(const char *id, const IconAtlas &atlas, IconId icon,
                             const char *label, bool selected, ImVec4 accent,
                             const ImVec2 &size, const char *description,
                             ComponentOptions options) {
    ControlSizeScope sizeScope(options.size);
    const auto &style = ImGui::GetStyle();
    const float iconSize = std::max(12.f, ImGui::GetFontSize());
    const ImVec2 textSize = ImGui::CalcTextSize(label);
    const float width = size.x > 0.f ? size.x : iconSize + textSize.x +
        style.ItemInnerSpacing.x + style.FramePadding.x * 2.f;
    const float height = size.y > 0.f ? size.y
        : std::max(ImGui::GetFrameHeight(), std::max(iconSize, textSize.y) + style.FramePadding.y * 2.f);
    const bool pressedByWidget = ImGui::InvisibleButton(id, ImVec2(width, height));
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    const bool hovered = !disabled && ImGui::IsItemHovered();
    const bool active = !disabled && ImGui::IsItemActive();
    const bool focused = !disabled && ImGui::IsItemFocused();
    if (focused)
        ImGui::SetNavCursorVisible(true);
    auto *draw = ImGui::GetWindowDrawList();
    const Theme *t = options.theme;
    const SurfaceStyle surfaceStyle = t ? t->surfaceStyle : detail::CurrentSurfaceStyle();
    const bool isDark = t ? (t->scheme == ColorScheme::Dark) : detail::CurrentIsDark();
    const bool flatModern = !detail::ClassicLook() && surfaceStyle == SurfaceStyle::Flat && !detail::IsOutlined(style);

    ImVec4 iconColor = accent;
    ImVec4 textColor = style.Colors[ImGuiCol_Text];
    if (flatModern) {
        if (disabled) {
            const ImVec4 restFill = t ? t->semantic.control.disabled : detail::WithAlpha(style.Colors[ImGuiCol_Button], .5f);
            detail::AddSmoothRectFilled(draw, min, max, ImGui::GetColorU32(restFill), style.FrameRounding);
            const ImVec4 borderCol = t ? t->semantic.border : style.Colors[ImGuiCol_Border];
            const float bw = std::max(1.f, style.FrameBorderSize);
            if (t && t->stroke.dashedDisabled)
                detail::DrawDashedRect(draw, min, max, style.FrameRounding, ImGui::GetColorU32(borderCol), bw,
                                       std::max(3.f, bw * 2.5f));
            else
                detail::AddSmoothRect(draw, min, max, ImGui::GetColorU32(borderCol), style.FrameRounding, bw);
            const ImVec4 muted = t ? t->semantic.textDisabled : style.Colors[ImGuiCol_TextDisabled];
            iconColor = muted;
            textColor = muted;
        } else if (selected) {
            const ImVec4 base = t ? t->semantic.surface : style.Colors[ImGuiCol_Button];
            const ImVec4 fill = Mix(base, accent, isDark ? .24f : .16f);
            detail::AddSmoothRectFilled(draw, min, max, ImGui::GetColorU32(fill), style.FrameRounding);
            detail::AddSmoothRect(draw, min, max, ImGui::GetColorU32(detail::WithAlpha(accent, .80f)),
                                  style.FrameRounding, 1.25f);
        } else {
            const ImVec4 base = t ? t->semantic.control.rest : style.Colors[ImGuiCol_Button];
            const ImVec4 hoverFill = t ? t->semantic.control.hover : Mix(base, style.Colors[ImGuiCol_Text], .08f);
            const ImVec4 activeFill = t ? t->semantic.control.pressed : Mix(base, style.Colors[ImGuiCol_Text], .14f);
            const ImVec4 fill = active ? activeFill : (hovered ? hoverFill : base);
            detail::AddSmoothRectFilled(draw, min, max, ImGui::GetColorU32(fill), style.FrameRounding);
            const float borderW = std::max(1.f, style.FrameBorderSize);
            const ImVec4 borderBase = t ? t->semantic.border : style.Colors[ImGuiCol_Border];
            const ImVec4 borderCol = (hovered || active)
                ? Mix(borderBase, accent, .35f)
                : borderBase;
            detail::AddSmoothRect(draw, min, max, ImGui::GetColorU32(borderCol), style.FrameRounding, borderW);
            const ImVec4 secondary = t ? t->semantic.textSecondary : style.Colors[ImGuiCol_TextDisabled];
            iconColor = (hovered || active) ? style.Colors[ImGuiCol_Text] : secondary;
            textColor = style.Colors[ImGuiCol_Text];
        }
    } else {
        const ImVec4 base = style.Colors[ImGuiCol_Button];
        const ImVec4 fill = Mix(base, accent, selected ? .27f : (hovered ? .13f : .04f));
        detail::DrawSurfaceRect(draw, min, max, fill, style.FrameRounding, surfaceStyle, isDark, selected && !active);
        detail::AddSmoothRect(draw, min, max, ImGui::GetColorU32(selected ? accent : style.Colors[ImGuiCol_Border]),
                              style.FrameRounding, selected ? 1.5f : 1.f);
    }
    if (focused && ImGui::GetIO().NavVisible)
        detail::DrawFocusGlow(draw, min, max, style.FrameRounding, 1.f, accent, t ? t->stroke.focus : 2.f);

    const float contentWidth = iconSize + style.ItemInnerSpacing.x + textSize.x;
    const float x = min.x + std::max(style.FramePadding.x, (width - contentWidth) * .5f);
    DrawAtlasIcon(atlas, icon, ImVec2(x, min.y + (height - iconSize) * .5f), iconSize, ImGui::GetColorU32(iconColor));
    draw->AddText(ImVec2(x + iconSize + style.ItemInnerSpacing.x,
                         min.y + (height - textSize.y) * .5f),
                  ImGui::GetColorU32(textColor), label);
    if ((ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || focused) &&
        description && *description) ImGui::SetTooltip("%s", description);
    return SemanticItem(options, label, accessibility::SemanticRole::Button,
                        accessibility::SemanticAction::Press, selected) || pressedByWidget;
}
bool AxisVector3Field(const char *id, const char *label, float *value, const char *unit,
                      float speed, float minimum, float maximum, const char *format,
                      ImGuiSliderFlags flags, AxisVector3Interaction *interaction) {
    if (interaction) *interaction = {};
    ImGui::PushID(id);
    ImGui::BeginGroup();
    ImGui::TextUnformatted(label);
    if (unit && *unit) {
        ImGui::SameLine(0.f, 5.f);
        ImGui::TextDisabled("(%s)", unit);
    }
    ImGui::Spacing();
    const float available = ImGui::GetContentRegionAvail().x;
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const bool stacked = available < 330.f;
    const float cellWidth = stacked ? available : (available - gap * 2.f) / 3.f;
    const ImVec4 axes[] = {{.91f, .37f, .37f, 1.f}, {.37f, .77f, .46f, 1.f}, {.38f, .60f, .94f, 1.f}};
    const char *names[] = {"X", "Y", "Z"};
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(7.f, std::min(5.f, ImGui::GetStyle().FramePadding.y)));
    bool changed = false;
    for (int axis = 0; axis < 3; ++axis) {
        if (axis && !stacked) ImGui::SameLine(0.f, gap);
        ImGui::PushID(axis);
        ImGui::BeginGroup();
        ImGui::PushStyleColor(ImGuiCol_Text, axes[axis]);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(names[axis]);
        ImGui::PopStyleColor();
        ImGui::SameLine(0.f, 5.f);
        const float labelWidth = ImGui::CalcTextSize(names[axis]).x + 5.f;
        ImGui::SetNextItemWidth(std::max(55.f, cellWidth - labelWidth));
        const ImVec4 base = ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, Mix(base, axes[axis], .06f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Mix(base, axes[axis], .14f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, Mix(base, axes[axis], .19f));
        ImGui::PushStyleColor(ImGuiCol_Border, Mix(base, axes[axis], .42f));
        changed |= imkit::DragFloat("##value", value + axis, speed, minimum, maximum, format, flags);
        if (interaction) {
            interaction->activated |= ImGui::IsItemActivated();
            interaction->committed |= ImGui::IsItemDeactivatedAfterEdit();
            interaction->canceled |= ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Escape);
        }
        ImGui::PopStyleColor(4);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s %s%s%s", label, names[axis],
            unit && *unit ? " / " : "", unit && *unit ? unit : "");
        ImGui::EndGroup();
        ImGui::PopID();
    }
    ImGui::PopStyleVar(3);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}
bool SliderFloatWithInput(const char *label, float *value, float minimum, float maximum, const char *format,
                          float step, SliderInputInteraction *interaction, ComponentOptions options) {
    (void)options;
    if (interaction) *interaction = {};
    if (!value || !std::isfinite(minimum) || !std::isfinite(maximum)) return false;
    if (maximum < minimum) std::swap(minimum, maximum);
    format = detail::SafeFormat(format, "fge", "%.2f");
    const auto normalize = [&](float v) {
        if (!std::isfinite(v)) v = minimum;
        if (step > 0.f) v = minimum + std::round((v - minimum) / step) * step;
        return std::min(std::max(v, minimum), maximum);
    };
    // 外から来た値は、表示のために丸めても「変更」にしない（丸めは書き戻さない）。変更は利用者が動かしたときだけ。
    bool changed = false;
    const auto &style = ImGui::GetStyle();
    const float total = ImGui::CalcItemWidth();
    // The figures use the theme's numeric font when it has one; the label keeps the current font.
    ImFont *numeric = options.theme ? options.theme->fonts.numeric : nullptr;
    if (numeric) ImGui::PushFont(numeric, 0.f);
    char sample[48];
    std::snprintf(sample, sizeof sample, format, static_cast<double>(maximum));
    const float inputWidth = std::max(48.f, ImGui::CalcTextSize(sample).x + style.FramePadding.x * 2.f + 8.f);
    const bool stacked = total < 160.f;
    const float gap = style.ItemInnerSpacing.x;
    const char *hidden = std::strstr(label, "##");
    ImGui::PushID(label);
    ImGui::BeginGroup();
    SliderInputInteraction result;
    const auto track = [&](bool edited) {
        result.activated |= ImGui::IsItemActivated();
        result.committed |= ImGui::IsItemDeactivatedAfterEdit();
        result.canceled |= ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
        changed |= edited;
    };
    ImGui::SetNextItemWidth(stacked ? total : std::max(40.f, total - inputWidth - gap));
    float v = *value;
    bool edited = imkit::SliderFloat("##slider", &v, minimum, maximum, format, ImGuiSliderFlags_AlwaysClamp);
    if (edited) *value = normalize(v);
    track(edited);
    if (!stacked) ImGui::SameLine(0.f, gap);
    ImGui::SetNextItemWidth(stacked ? total : inputWidth);
    v = *value;
    edited = imkit::InputFloat("##input", &v, 0.f, 0.f, format, ImGuiInputTextFlags_AutoSelectAll);
    if (edited) *value = normalize(v);
    track(edited);
    if (numeric) ImGui::PopFont();
    if (hidden != label) {
        ImGui::SameLine(0.f, gap);
        ImGui::TextUnformatted(label, hidden);
    }
    ImGui::EndGroup();
    ImGui::PopID();
    result.changed = changed;
    if (interaction) *interaction = result;
    return changed;
}
bool BeginSettingRow(const char *id, const char *label, float width) {
    if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchProp))
        return false;
    ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, width);
    ImGui::TableSetupColumn("Value");
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::TableNextColumn();
    return true;
}
void EndSettingRow() {
    ImGui::EndTable();
}
ImVec2 StatusBadgeSize(const char *text, float fontSize) {
    const float font = fontSize > 0.f ? fontSize : ImGui::GetFontSize();
    const float pad = font * .75f;
    const float textWidth = ImGui::GetFont()->CalcTextSizeA(font, FLT_MAX, 0.f, text).x;
    const float extra = detail::CurrentParts().badgeExtraHeight * font / std::max(ImGui::GetFontSize(), 1.f);
    return {textWidth + pad * 2 + font * .55f, font + extra};
}
ImVec2 DrawStatusBadge(ImDrawList *d, ImVec2 p, const char *text, StatusKind kind, float fontSize,
                       ComponentOptions options) {
    const Theme *theme = options.theme;
    const float font = fontSize > 0.f ? fontSize : ImGui::GetFontSize();
    const auto size = StatusBadgeSize(text, font);
    if (!d)
        return size;
    auto color = Status(kind, theme);
    auto fill = color;
    fill.w = .14f;
    SkinFrame frame;
    frame.draw = d;
    frame.min = p;
    frame.max = {p.x + size.x, p.y + size.y};
    frame.rounding = size.y * .5f;
    frame.part = SkinPart::Badge;
    frame.status = kind;
    if (!detail::TrySkin(theme, frame)) {
        d->AddRectFilled(p, {p.x + size.x, p.y + size.y}, ImGui::GetColorU32(fill), size.y * .5f);
        if (detail::IsOutlined(ImGui::GetStyle()))
            detail::DrawOutline(d, p, {p.x + size.x, p.y + size.y}, size.y * .5f);
        else
            d->AddRect(p, {p.x + size.x, p.y + size.y}, ImGui::GetColorU32(detail::WithAlpha(color, .28f)),
                       size.y * .5f, ImDrawFlags_None, 1.f);
    }
    // Marker shape and text carry meaning in addition to color.
    const float u = font * .3f;
    const ImVec2 m{p.x + size.y * .5f + u * .4f, p.y + size.y * .5f};
    if (kind == StatusKind::Error)
        d->AddRectFilled({m.x - u * .8f, m.y - u * .8f}, {m.x + u * .8f, m.y + u * .8f}, ImGui::GetColorU32(color), 1.5f);
    else if (kind == StatusKind::Warning)
        d->AddTriangleFilled({m.x, m.y - u}, {m.x - u * 1.05f, m.y + u * .8f}, {m.x + u * 1.05f, m.y + u * .8f},
                             ImGui::GetColorU32(color));
    else if (kind == StatusKind::Live) {
        // A ring around the dot, so "on air" differs from an ordinary state by shape as well as colour.
        d->AddCircle(m, u * 1.05f, ImGui::GetColorU32(color), 0, std::max(1.f, u * .3f));
        d->AddCircleFilled(m, u * .55f, ImGui::GetColorU32(color));
    } else
        d->AddCircleFilled(m, u * .8f, ImGui::GetColorU32(color));
    d->AddText(ImGui::GetFont(), font, {m.x + u * 1.6f, p.y + (size.y - font) * .5f}, ImGui::GetColorU32(color), text);
    return size;
}
void StatusBadge(const char *text, StatusKind kind, const Theme *theme) {
    const auto p = ImGui::GetCursorScreenPos();
    const auto size = StatusBadgeSize(text);
    ImGui::Dummy(size);
    DrawStatusBadge(ImGui::GetWindowDrawList(), p, text, kind, 0.f, ComponentOptions{theme});
}
CompactActionRowRequest CompactActionRow(const char *id,
                                         const CompactActionRowOptions &options) {
    const bool hasStatus = options.statusText && options.statusText[0] != '\0';
    const bool hasPrimary = options.primaryLabel && options.primaryLabel[0] != '\0';
    const bool hasSettings = options.settingsLabel && options.settingsLabel[0] != '\0';
    const auto &style = ImGui::GetStyle();
    const float spacing = style.ItemSpacing.x;
    const auto textWidth = [](const char *label) {
        return ImGui::CalcTextSize(label, nullptr, true).x +
               ImGui::GetStyle().FramePadding.x * 2.0f;
    };
    const float statusWidth = hasStatus ? StatusBadgeSize(options.statusText).x : 0.0f;
    const float primaryWidth = hasPrimary ? textWidth(options.primaryLabel) : 0.0f;
    const float settingsWidth = hasSettings ? textWidth(options.settingsLabel) : 0.0f;
    const float available = ImGui::GetContentRegionAvail().x;
    float oneLineWidth = statusWidth + primaryWidth + settingsWidth;
    int itemCount = static_cast<int>(hasStatus) + static_cast<int>(hasPrimary) + static_cast<int>(hasSettings);
    if (itemCount > 1)
        oneLineWidth += spacing * static_cast<float>(itemCount - 1);
    const bool allFit = oneLineWidth <= available;
    const bool actionsFit = primaryWidth + settingsWidth +
        ((hasPrimary && hasSettings) ? spacing : 0.0f) <= available;

    CompactActionRowRequest request = CompactActionRowRequest::None;
    ImGui::PushID(id ? id : "##compactActionRow");
    ImGui::BeginGroup();
    if (hasStatus)
        StatusBadge(options.statusText, options.statusKind, options.components.theme);

    if (hasPrimary) {
        if (hasStatus && allFit)
            ImGui::SameLine();
        ImGui::BeginDisabled(!options.primaryEnabled);
        ImGui::PushID("primary");
        auto primaryOptions = options.components;
        primaryOptions.disabledReason = options.primaryDisabledReason
            ? options.primaryDisabledReason : options.components.disabledReason;
        if (ActionButton(options.primaryLabel, options.primaryVariant, {}, primaryOptions))
            request = CompactActionRowRequest::Primary;
        ImGui::PopID();
        ImGui::EndDisabled();
    }

    if (hasSettings) {
        if ((hasPrimary || hasStatus) && (allFit || (!allFit && actionsFit && hasPrimary)))
            ImGui::SameLine();
        ImGui::BeginDisabled(!options.settingsEnabled);
        ImGui::PushID("settings");
        auto settingsOptions = options.components;
        settingsOptions.disabledReason = options.settingsDisabledReason
            ? options.settingsDisabledReason : options.components.disabledReason;
        if (ActionButton(options.settingsLabel, options.settingsVariant, {}, settingsOptions) &&
            request == CompactActionRowRequest::None)
            request = CompactActionRowRequest::Settings;
        ImGui::PopID();
        ImGui::EndDisabled();
    }
    ImGui::EndGroup();
    ImGui::PopID();
    return request;
}
bool NotificationCard(const Notification &n, double now, const Theme *t) {
    if (n.expiresAt > 0 && now >= n.expiresAt)
        return false;
    ImGui::PushID(n.id);
    const auto &style = ImGui::GetStyle();
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float pad = style.FramePadding.x, close = ImGui::GetFrameHeight() * .8f;
    const float textWidth = std::max(1.f, width - pad * 2 - close - 6.f);
    const float height = std::max(close, ImGui::CalcTextSize(n.text, nullptr, false, textWidth).y) + style.FramePadding.y * 2;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    auto *d = ImGui::GetWindowDrawList();
    const auto color = Status(n.kind, t);
    SkinFrame frame;
    frame.draw = d;
    frame.min = origin;
    frame.max = {origin.x + width, origin.y + height};
    frame.rounding = style.FrameRounding;
    frame.part = SkinPart::Card;
    frame.status = n.kind;
    if (!detail::TrySkin(t, frame)) {
        d->AddRectFilled(origin, {origin.x + width, origin.y + height}, ImGui::GetColorU32(detail::WithAlpha(color, .10f)),
                         style.FrameRounding);
        detail::DrawOutline(d, origin, {origin.x + width, origin.y + height}, style.FrameRounding);
    }
    d->AddRectFilled({origin.x + 5, origin.y + 8}, {origin.x + 8, origin.y + height - 8}, ImGui::GetColorU32(color), 1.5f);
    const float textHeight = ImGui::CalcTextSize(n.text, nullptr, false, textWidth).y;
    d->AddText(ImGui::GetFont(), ImGui::GetFontSize(), {origin.x + pad + 6, origin.y + (height - textHeight) * .5f},
               ImGui::GetColorU32(ImGuiCol_Text), n.text, nullptr, textWidth);
    ImGui::Dummy({width, height});
    ImGui::SetCursorScreenPos({origin.x + width - close - 4, origin.y + (height - close) * .5f});
    const bool dismiss = ImGui::InvisibleButton("##dismiss", {close, close});
    const ImVec2 c{origin.x + width - close * .5f - 4, origin.y + height * .5f};
    if (ImGui::IsItemHovered())
        d->AddCircleFilled(c, close * .5f, ImGui::GetColorU32(detail::WithAlpha(ImGui::GetStyleColorVec4(ImGuiCol_Text), .10f)));
    detail::DrawCross(d, c, close * .32f, ImGui::GetColorU32(ImGuiCol_TextDisabled));
    if (ImGui::IsItemHovered() || ImGui::IsItemFocused())
        ImGui::SetTooltip("Dismiss");
    ImGui::SetCursorScreenPos({origin.x, origin.y + height});
    ImGui::Dummy({0, 0});
    ImGui::PopID();
    return dismiss;
}
bool BeginToolbar(const char *id, const ImVec2 &size) {
    ImVec2 actual = size;
    const float padding = ImGui::GetStyle().ItemSpacing.y + 2.f;
    if (actual.y == 0)
        actual.y = ImGui::GetFrameHeight() + 2 * padding;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_Button));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, ImGui::GetStyle().FrameRounding + 2.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {ImGui::GetStyle().WindowPadding.x, padding});
    const bool visible = ImGui::BeginChild(id, actual, ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding,
                                           ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    return visible;
}
void EndToolbar() {
    ImGui::EndChild();
}
void ValidationMessage(const char *message, bool invalid, const Theme *t) {
    if (!invalid)
        return;
    auto p = ImGui::GetItemRectMin(), q = ImGui::GetItemRectMax();
    auto color = t ? t->colors.destructive : ImVec4(.8f, .2f, .25f, 1);
    ImGui::GetWindowDrawList()->AddRect(p, q, ImGui::GetColorU32(color), ImGui::GetStyle().FrameRounding,
                                        ImDrawFlags_None, 1.5f);
    if (ImGui::IsItemHovered() || ImGui::IsItemFocused())
        ImGui::SetTooltip("%s", message);
}
void OverlayDecoration(const Theme &t, AnimationState *state) {
    float a = 1;
    if (state) {
        auto id = ImGui::GetID("##imkit-elevation");
        int frame = ImGui::GetFrameCount();
        if (ImGui::IsWindowAppearing())
            state->Update(id, 0, 0, t.motion.overlaySeconds, frame, t.motion.enabled && !t.motion.reducedMotion, t.motion.easing);
        a = state->Update(id, 1, ImGui::GetIO().DeltaTime, t.motion.overlaySeconds, frame, t.motion.enabled && !t.motion.reducedMotion, t.motion.easing);
    }
    const auto p = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    DrawShadow(t, ImGui::GetWindowDrawList(), p, {p.x + size.x, p.y + size.y}, t.radius.overlay, ElevationLevel::Overlay, a);
}
void DrawShadow(const Theme &t, ImDrawList *draw, ImVec2 minimum, ImVec2 maximum, float rounding, ElevationLevel level,
                float alpha) {
    const float extent = level == ElevationLevel::Raised ? t.elevation.raised : t.elevation.overlay;
    const bool hasColor = t.semantic.shadow.w > 0;
    if (alpha <= 0 || (!t.elevation.hard && extent <= 0))
        return;
    // The shadow lies outside the shape, so allow drawing beyond the current clip rectangle.
    draw->PushClipRectFullScreen();
    if (t.elevation.hard) {
        // A solid copy of the shape, moved by the offset; it scales with the UI like the outline does.
        const float scale = ImGui::GetStyle().FontScaleMain;
        const ImVec2 offset{t.elevation.offset.x * scale, t.elevation.offset.y * scale};
        ImVec4 color = hasColor ? t.semantic.shadow : ImVec4(0, 0, 0, .25f);
        color.w *= alpha;
        draw->AddRectFilled({minimum.x + offset.x, minimum.y + offset.y}, {maximum.x + offset.x, maximum.y + offset.y},
                            ImGui::GetColorU32(color), rounding);
    } else {
        const float peak = (t.scheme == ColorScheme::Dark ? .34f : .16f) * alpha;
        detail::DrawLayeredShadow(draw, minimum, maximum, rounding, extent, peak, hasColor ? t.semantic.shadow : ImVec4(0, 0, 0, 1));
    }
    draw->PopClipRect();
}
namespace {
// Floating panels pushed and not yet popped, per context. Push and Pop sit around one Begin, so this stays tiny.
struct FloatingPanelEntry { ImGuiContext *context; const Theme *theme; };
std::vector<FloatingPanelEntry> &FloatingPanels() { static std::vector<FloatingPanelEntry> stack; return stack; }
} // namespace
void PushFloatingPanel(const Theme &t) {
    FloatingPanels().push_back({ImGui::GetCurrentContext(), &t});
    ImGui::PushStyleColor(ImGuiCol_WindowBg, t.zones.header.w > 0 ? t.zones.header : ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
    ImGui::PushStyleColor(ImGuiCol_Border, t.colors.border.w > 0 ? t.colors.border : ImGui::GetStyleColorVec4(ImGuiCol_Border));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);
}
void PopFloatingPanel() {
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    auto &stack = FloatingPanels();
    const Theme *t = nullptr;
    for (auto it = stack.rbegin(); it != stack.rend(); ++it)
        if (it->context == ImGui::GetCurrentContext()) {
            t = it->theme;
            stack.erase(std::next(it).base());
            break;
        }
    if (!t || ImGui::IsWindowDocked())
        return;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetWindowPos(), size = ImGui::GetWindowSize(), q{p.x + size.x, p.y + size.y};
    const float rounding = ImGui::GetStyle().WindowRounding;
    if (!t->elevation.hard) {
        // The soft shadow lies outside the window, so drawing it after the background is safe.
        DrawShadow(*t, draw, p, q, rounding, ElevationLevel::Raised);
        return;
    }
    // The window's draw list is drawn over its background, so the solid copy is clipped to the parts outside it.
    const float scale = ImGui::GetStyle().FontScaleMain;
    const ImVec2 o{t->elevation.offset.x * scale, t->elevation.offset.y * scale};
    const ImVec2 a{p.x + o.x, p.y + o.y}, b{q.x + o.x, q.y + o.y};
    ImVec4 color = t->semantic.shadow.w > 0 ? t->semantic.shadow : ImVec4(0, 0, 0, .25f);
    color.w *= ImGui::GetStyle().Alpha;
    const ImU32 col = ImGui::GetColorU32(color);
    const ImVec2 strips[4][2] = {{{a.x, a.y}, {b.x, p.y}}, {{a.x, q.y}, {b.x, b.y}},
                                 {{a.x, p.y}, {p.x, q.y}}, {{q.x, p.y}, {b.x, q.y}}};
    for (const auto &s : strips) {
        if (s[1].x <= s[0].x || s[1].y <= s[0].y)
            continue;
        draw->PushClipRect(s[0], s[1], false);
        draw->AddRectFilled(a, b, col, rounding);
        draw->PopClipRect();
    }
}
void StatusBadge(const char *text, StatusKind kind, ComponentOptions options) { StatusBadge(text, kind, options.theme); }
bool StatusPill(const char *id, const char *text, StatusKind kind, ComponentOptions options) {
    const Theme *theme = options.theme;
    const float font = options.size == ControlSize::Sm
        ? std::max(10.f, std::round(ImGui::GetFontSize() * .86f))
        : ImGui::GetFontSize();
    const ImVec2 size = StatusBadgeSize(text, font);
    ImGui::PushID(id ? id : "##status-pill");
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton("##pill", size);
    const bool hovered = ImGui::IsItemHovered();
    const bool focused = ImGui::IsItemFocused();
    if (focused)
        ImGui::SetNavCursorVisible(true);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (hovered) {
        const ImVec4 tint = Status(kind, theme);
        draw->AddRectFilled(pos, {pos.x + size.x, pos.y + size.y},
                            ImGui::GetColorU32(detail::WithAlpha(tint, .12f)), size.y * .5f);
    }
    DrawStatusBadge(draw, pos, text, kind, font, options);
    if (focused && ImGui::GetIO().NavVisible)
        detail::DrawFocusGlow(draw, pos, {pos.x + size.x, pos.y + size.y}, size.y * .5f, 1.f,
                              Status(kind, theme), theme ? theme->stroke.focus : 2.f);
    ImGui::PopID();
    return pressed;
}
bool NotificationCard(const Notification &n, double now, ComponentOptions options) { return NotificationCard(n, now, options.theme); }
void ValidationMessage(const char *message, bool invalid, ComponentOptions options) { ValidationMessage(message, invalid, options.theme); }
} // namespace imkit
