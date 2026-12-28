#include <imkit/components.h>
#include <imkit/widgets.h>
#include "component_internal.h"
#include "draw_internal.h"
#include "imgui_internal_compat.h"
#include "part_style_internal.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>
#include <string_view>
#include <vector>

namespace imkit {
namespace {
struct SectionCardState {
    ImVec2 start{};
    float width = 0.f;
    float padY = 0.f;
    float contentRight = 0.f, workRight = 0.f; // The window's right limits while the card narrows them.
    const Theme *theme = nullptr;
    ImDrawListSplitter splitter{};
};
// Cards open and spare, per context. A closed card keeps its draw channels for the next one, so a steady frame allocates
// nothing; the shutdown hook frees them with the context that owns the memory.
struct CardContext {
    ImGuiContext *context = nullptr;
    std::vector<std::unique_ptr<SectionCardState>> open, spare;
};
std::vector<std::unique_ptr<CardContext>> &CardContexts() {
    static std::vector<std::unique_ptr<CardContext>> contexts;
    return contexts;
}
void ForgetCards(ImGuiContext *context, ImGuiContextHook *) {
    std::erase_if(CardContexts(), [&](const auto &c) { return c->context == context; });
}
CardContext &Cards() {
    ImGuiContext *context = ImGui::GetCurrentContext();
    for (auto &c : CardContexts())
        if (c->context == context)
            return *c;
    ImGuiContextHook hook;
    hook.Type = ImGuiContextHookType_Shutdown;
    hook.Callback = ForgetCards;
    ImGui::AddContextHook(context, &hook);
    CardContexts().push_back(std::make_unique<CardContext>());
    CardContexts().back()->context = context;
    return *CardContexts().back();
}
// Opens a card: content goes to channel 1 so that the frame, whose height is known last, can be drawn below it.
SectionCardState &OpenCard(ImDrawList *draw, ImVec2 start, float width, float padY, const Theme *theme) {
    auto &cards = Cards();
    if (cards.spare.empty())
        cards.spare.push_back(std::make_unique<SectionCardState>());
    cards.open.push_back(std::move(cards.spare.back()));
    cards.spare.pop_back();
    auto &state = *cards.open.back();
    state.start = start;
    state.width = width;
    state.padY = padY;
    state.theme = theme;
    state.splitter.Split(draw, 2);
    state.splitter.SetCurrentChannel(draw, 1);
    return state;
}
// Between the two calls, "the available width" ends at the card's right padding, so full-width widgets stay inside.
void NarrowContent(SectionCardState &state, float right) {
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    state.contentRight = window->ContentRegionRect.Max.x;
    state.workRight = window->WorkRect.Max.x;
    window->ContentRegionRect.Max.x = std::min(window->ContentRegionRect.Max.x, right);
    window->WorkRect.Max.x = std::min(window->WorkRect.Max.x, right);
}
void RestoreContent(const SectionCardState &state) {
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    window->ContentRegionRect.Max.x = state.contentRight;
    window->WorkRect.Max.x = state.workRight;
}
void CloseCard() {
    auto &cards = Cards();
    cards.spare.push_back(std::move(cards.open.back()));
    cards.open.pop_back();
}

// The frame shared by the plain and the collapsible card.
struct CardLook {
    ImVec4 fill, border;
    float radius = 0.f;
    SurfaceStyle surface = SurfaceStyle::Flat;
    bool isDark = true;
};
CardLook ResolveCardLook(const Theme *t) {
    const auto &style = ImGui::GetStyle();
    CardLook look;
    look.surface = t ? t->surfaceStyle : detail::CurrentSurfaceStyle();
    look.isDark = t ? (t->scheme == ColorScheme::Dark) : detail::CurrentIsDark();
    look.fill = t ? t->semantic.surface : style.Colors[ImGuiCol_ChildBg];
    if (look.fill.w <= 0.f)
        look.fill = style.Colors[ImGuiCol_WindowBg];
    look.border = detail::IsOutlined(style) ? style.Colors[ImGuiCol_Border]
                                            : detail::WithAlpha(style.Colors[ImGuiCol_Text], look.isDark ? .09f : .10f);
    look.radius = style.ChildRounding > 0.f ? style.ChildRounding : style.FrameRounding;
    return look;
}
// Draws the frame under the content, joins the channels and lays the card out as one item.
void FinishCard(ImDrawList *draw, SectionCardState &state, float bottom, const CardLook &look) {
    const ImVec2 end{state.start.x + state.width, std::max(state.start.y + 1.f, bottom)};
    state.splitter.SetCurrentChannel(draw, 0);
    detail::DrawSurfaceRect(draw, state.start, end, look.fill, look.radius, look.surface, look.isDark, false);
    detail::AddSmoothRect(draw, state.start, end, ImGui::GetColorU32(look.border), look.radius,
                          std::max(1.f, ImGui::GetStyle().ChildBorderSize));
    state.splitter.Merge(draw);
    ImGui::SetCursorScreenPos(state.start);
    ImGui::Dummy({state.width, end.y - state.start.y});
}

std::string_view VisibleText(const char *label) {
    const std::string_view full = label ? label : "";
    return full.substr(0, full.find("##"));
}

struct ResolvedTextSpec {
    ImFont *font = nullptr;
    float size = 0.f;
    ImVec4 color{0, 0, 0, 0};
};

ResolvedTextSpec ResolveTextSpec(TextRole role, bool muted, ComponentOptions options) {
    const auto &pt = detail::CurrentPartTheme();
    const Theme *t = options.theme;
    const Typography &typo = t ? t->typography : (pt.applied ? pt.typography : Typography{});
    const FontSet &fonts = t ? t->fonts : pt.fonts;
    const auto &style = ImGui::GetStyle();
    const float currentBase = ImGui::GetFontSize();
    const float bodyRef = std::max(1.f, typo.body);
    const float scale = currentBase / bodyRef;

    ResolvedTextSpec spec;
    switch (role) {
    case TextRole::Title:
        spec.font = fonts.display ? fonts.display : (fonts.emphasis ? fonts.emphasis : fonts.regular);
        spec.size = std::round(typo.title * scale);
        spec.color = style.Colors[ImGuiCol_Text];
        break;
    case TextRole::Heading:
        spec.font = fonts.display ? fonts.display : (fonts.emphasis ? fonts.emphasis : fonts.regular);
        spec.size = std::round(typo.heading * scale);
        spec.color = style.Colors[ImGuiCol_Text];
        break;
    case TextRole::Caption:
        spec.font = fonts.regular;
        spec.size = std::max(10.f, std::round(typo.caption * scale));
        spec.color = style.Colors[ImGuiCol_TextDisabled];
        break;
    case TextRole::Numeric:
        spec.font = fonts.numeric ? fonts.numeric : fonts.regular;
        spec.size = currentBase;
        spec.color = style.Colors[ImGuiCol_Text];
        break;
    case TextRole::Mono:
        spec.font = fonts.numeric ? fonts.numeric : fonts.regular;
        spec.size = std::max(10.f, std::round(typo.monospace * scale));
        spec.color = style.Colors[ImGuiCol_Text];
        break;
    case TextRole::Body:
    default:
        spec.font = muted && fonts.emphasis ? fonts.emphasis : fonts.regular;
        spec.size = currentBase;
        spec.color = muted ? (t ? t->semantic.textSecondary
                                : (pt.applied ? pt.textSecondary : style.Colors[ImGuiCol_TextDisabled]))
                           : style.Colors[ImGuiCol_Text];
        break;
    }
    if (muted && role == TextRole::Body)
        spec.size = std::max(11.f, std::round(typo.label * scale * .92f));
    if (!spec.font)
        spec.font = ImGui::GetFont();
    return spec;
}
// One line of text that never leaves `room`: shortened with "..." and explained in full by a tooltip.
void LineText(std::string_view text, float room, const ResolvedTextSpec &spec) {
    detail::PushFontPixels(spec.font, spec.size);
    ImGui::PushStyleColor(ImGuiCol_Text, spec.color);
    ImGui::PushTextWrapPos(-1.f); // A card wraps its text; this line is shortened instead.
    const float width = ImGui::CalcTextSize(text.data(), text.data() + text.size()).x;
    if (width <= room) {
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
    } else {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float baseline = ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset;
        ImGui::Dummy({std::max(1.f, room), ImGui::GetTextLineHeight() + baseline});
        detail::AddTextEllipsis(ImGui::GetWindowDrawList(), ImGui::GetFont(), ImGui::GetFontSize(), {at.x, at.y + baseline},
                                ImGui::GetColorU32(ImGuiCol_Text), text, std::max(1.f, room));
    }
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
    if (width > room && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip) && ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.f);
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}
ResolvedTextSpec CurrentText() { return {ImGui::GetFont(), ImGui::GetFontSize(), ImGui::GetStyleColorVec4(ImGuiCol_Text)}; }
// A label at the left and an optional unit at the right edge of the same line; the unit keeps its place.
void FieldTopRow(const char *label, const ResolvedTextSpec &labelSpec, const char *unit, const ResolvedTextSpec &unitSpec) {
    const std::string_view visible = VisibleText(label);
    const float avail = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float startX = ImGui::GetCursorPosX();
    const bool hasUnit = unit && *unit;
    const float unitW = hasUnit ? unitSpec.font->CalcTextSizeA(unitSpec.size, FLT_MAX, 0.f, unit).x : 0.f;
    const bool shareLine = hasUnit && !visible.empty() && avail > unitW + 24.f;
    if (!visible.empty())
        LineText(visible, shareLine ? avail - unitW - ImGui::GetStyle().ItemInnerSpacing.x : avail, labelSpec);
    if (hasUnit) {
        if (shareLine) {
            ImGui::SameLine();
            ImGui::SetCursorPosX(startX + avail - unitW);
        }
        LineText(unit, avail, unitSpec);
    }
}
void RenderFieldTopRow(const char *label, const char *unit, ComponentOptions options) {
    FieldTopRow(label, ResolveTextSpec(TextRole::Body, true, options), unit, ResolveTextSpec(TextRole::Caption, true, options));
}
} // namespace

bool LabeledSliderFloat(const char *label, float *value, float minimum, float maximum, const char *unit,
                        const char *format, float step, SliderInputInteraction *interaction,
                        ComponentOptions options) {
    ImGui::PushID(label ? label : "##labeled-slider");
    ImGui::BeginGroup();
    const float avail = std::max(1.f, ImGui::GetContentRegionAvail().x);
    ResolvedTextSpec unitSpec = CurrentText();
    unitSpec.color = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    FieldTopRow(label, CurrentText(), unit, unitSpec);
    ImGui::SetNextItemWidth(avail);
    const bool changed = SliderFloatWithInput("##slider", value, minimum, maximum, format, step, interaction, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

bool ChoiceCard(const char *id, const char *title, const ChoiceCardOptions &options) {
    const auto &style = ImGui::GetStyle();
    const float avail = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float width = options.width > 0.f ? options.width : avail;
    const bool hasSub = options.subtitle && *options.subtitle;
    const float font = ImGui::GetFontSize();
    const float padX = style.FramePadding.x;
    const float padY = std::max(6.f, style.FramePadding.y);
    const float height = hasSub ? (font * 2.f + padY * 2.f + 2.f) : std::max(ImGui::GetFrameHeight(), font + padY * 2.f);

    ImGui::BeginDisabled(options.disabled);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0)); // The card draws its own ring.
    const bool pressedByWidget = ImGui::InvisibleButton(id ? id : "##choice-card", {width, height}, ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();

    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    const bool focused = ImGui::IsItemFocused();

    const Theme *t = options.components.theme;
    const SurfaceStyle surfaceStyle = t ? t->surfaceStyle : detail::CurrentSurfaceStyle();
    const bool isDark = t ? (t->scheme == ColorScheme::Dark) : detail::CurrentIsDark();
    const ImVec4 accent = t ? t->colors.accent : style.Colors[ImGuiCol_CheckMark];
    ImVec4 baseFill = t ? t->semantic.surface : style.Colors[ImGuiCol_ChildBg];
    if (baseFill.w <= 0.f)
        baseFill = style.Colors[ImGuiCol_WindowBg];

    ImVec4 fill = baseFill;
    if (options.selected)
        fill = detail::MixColor(baseFill, accent, isDark ? .16f : .10f);
    else if (hovered && !options.disabled)
        fill = detail::MixColor(baseFill, style.Colors[ImGuiCol_Text], .04f);

    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float radius = style.FrameRounding;
    detail::DrawSurfaceRect(draw, min, max, fill, radius, surfaceStyle, isDark, !options.disabled && !active);

    const ImVec4 borderCol = options.selected
        ? accent
        : detail::WithAlpha(style.Colors[ImGuiCol_Text], (hovered && !options.disabled) ? .22f : .12f);
    detail::AddSmoothRect(draw, min, max, ImGui::GetColorU32(borderCol), radius, options.selected ? 1.5f : 1.f);

    if (focused && ImGui::GetIO().NavVisible && !options.disabled)
        detail::DrawFocusGlow(draw, min, max, radius, 1.f, accent, t ? t->stroke.focus : 2.f);

    float leftX = min.x + padX;
    if (options.dotColor.w > 0.f) {
        const float dotR = 3.5f;
        const float dotY = hasSub ? (min.y + padY + font * .5f) : (min.y + height * .5f);
        draw->AddCircleFilled({leftX + dotR, dotY}, dotR, ImGui::GetColorU32(options.dotColor), 16);
        leftX += dotR * 2.f + 6.f;
    }

    float rightLimit = max.x - padX;
    const ImVec4 mutedCol = style.Colors[ImGuiCol_TextDisabled];
    if (options.trailingText && *options.trailingText) {
        const float trailingW = ImGui::CalcTextSize(options.trailingText).x;
        const float trailingY = hasSub ? (min.y + padY) : (min.y + (height - font) * .5f);
        draw->AddText({std::max(leftX, rightLimit - trailingW), trailingY}, ImGui::GetColorU32(mutedCol),
                      options.trailingText);
        rightLimit -= trailingW + 8.f;
    }

    const std::string_view titleView = VisibleText(title);
    bool shortened = false;
    if (!titleView.empty() && rightLimit > leftX) {
        const float titleY = hasSub ? (min.y + padY) : (min.y + (height - font) * .5f);
        shortened |= detail::AddTextEllipsis(draw, ImGui::GetFont(), font, {leftX, titleY},
                                             ImGui::GetColorU32(style.Colors[ImGuiCol_Text]), titleView, rightLimit - leftX);
    }
    const float subtitleRight = max.x - padX; // The trailing text sits on the title line only.
    if (hasSub && subtitleRight > leftX)
        shortened |= detail::AddTextEllipsis(draw, ImGui::GetFont(), font, {leftX, min.y + padY + font + 2.f},
                                             ImGui::GetColorU32(mutedCol), options.subtitle, subtitleRight - leftX);
    if (shortened && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled) &&
        ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(font * 24.f);
        ImGui::TextUnformatted(titleView.data(), titleView.data() + titleView.size());
        if (hasSub)
            ImGui::TextUnformatted(options.subtitle);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }

    const bool pressed = detail::SemanticItem(options.components, title ? title : "", accessibility::SemanticRole::Radio,
                                              accessibility::SemanticAction::Select, options.selected) ||
                         pressedByWidget;
    ImGui::EndDisabled();
    return pressed;
}

bool BeginSectionCard(const char *id, const char *title, const char *description, ComponentOptions options) {
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    ImGui::PushID(id ? id : "##section-card");
    const auto &style = ImGui::GetStyle();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float padX = style.WindowPadding.x;
    const float padY = style.WindowPadding.y;

    NarrowContent(OpenCard(window->DrawList, start, width, padY, options.theme), start.x + width - padX);
    ImGui::SetCursorScreenPos({start.x + padX, start.y + padY});
    ImGui::BeginGroup();
    const float innerW = std::max(1.f, width - padX * 2.f);
    ImGui::PushTextWrapPos(start.x + width - padX - ImGui::GetWindowPos().x + ImGui::GetScrollX());
    ImGui::PushItemWidth(innerW);

    if (title && *title)
        TextHeading(title, options);
    if (description && *description)
        TextCaption(description, options);
    if ((title && *title) || (description && *description))
        ImGui::Spacing();
    return true;
}

void EndSectionCard() {
    ImGui::PopItemWidth();
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();

    auto &open = Cards().open;
    IM_ASSERT(!open.empty() && "EndSectionCard() without BeginSectionCard()");
    if (!open.empty()) {
        SectionCardState &state = *open.back();
        RestoreContent(state);
        FinishCard(ImGui::GetWindowDrawList(), state, ImGui::GetItemRectMax().y + state.padY, ResolveCardLook(state.theme));
        CloseCard();
    }
    ImGui::PopID();
}

int ActionButtonRow(const char *id, std::span<const ActionRowItem> items, ComponentOptions options) {
    if (items.empty())
        return -1;
    const auto &style = ImGui::GetStyle();
    const float avail = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float gap = style.ItemSpacing.x;
    const int count = static_cast<int>(items.size());
    // Every button needs room for the longest label; when one line cannot give it, the buttons continue on the next.
    float needed = 1.f;
    for (const auto &item : items)
        needed = std::max(needed, ActionButtonWidth(item.label ? item.label : ""));
    const int perLine = std::clamp(static_cast<int>((avail + gap) / (needed + gap)), 1, count);

    int pressed = -1;
    ImGui::PushID(id ? id : "##action-row");
    for (int i = 0; i < count; ++i) {
        const int column = i % perLine;
        const int onLine = std::min(perLine, count - (i - column)); // A shorter last line still fills the width.
        const float buttonW = std::max(1.f, (avail - gap * static_cast<float>(onLine - 1)) / static_cast<float>(onLine));
        if (column > 0)
            ImGui::SameLine(0.f, gap);
        ImGui::PushID(i);
        ImGui::BeginDisabled(!items[i].enabled);
        ComponentOptions itemOpts = options;
        if (items[i].disabledReason)
            itemOpts.disabledReason = items[i].disabledReason;
        if (ActionButton(items[i].label ? items[i].label : "", items[i].variant, {buttonW, 0.f}, itemOpts) &&
            pressed < 0) {
            pressed = i;
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopID();
    return pressed;
}

void TextTitle(const char *text, ComponentOptions options) {
    const auto spec = ResolveTextSpec(TextRole::Title, false, options);
    detail::PushFontPixels(spec.font, spec.size);
    ImGui::TextWrapped("%s", text ? text : "");
    ImGui::PopFont();
}

void TextHeading(const char *text, ComponentOptions options) {
    const auto spec = ResolveTextSpec(TextRole::Heading, false, options);
    detail::PushFontPixels(spec.font, spec.size);
    ImGui::TextWrapped("%s", text ? text : "");
    ImGui::PopFont();
}

void TextLabel(const char *text, ComponentOptions options) {
    const auto spec = ResolveTextSpec(TextRole::Body, true, options);
    detail::PushFontPixels(spec.font, spec.size);
    ImGui::PushStyleColor(ImGuiCol_Text, spec.color);
    ImGui::TextUnformatted(text ? text : "");
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void TextCaption(const char *text, ComponentOptions options) {
    const auto spec = ResolveTextSpec(TextRole::Caption, true, options);
    detail::PushFontPixels(spec.font, spec.size);
    ImGui::PushStyleColor(ImGuiCol_Text, spec.color);
    ImGui::TextWrapped("%s", text ? text : "");
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void KeyValueRow(const char *label, const char *value, bool numericValue, ComponentOptions options) {
    const auto labelSpec = ResolveTextSpec(TextRole::Body, true, options);
    const auto valueSpec = ResolveTextSpec(numericValue ? TextRole::Numeric : TextRole::Body, false, options);
    const char *text = value ? value : "";
    const float avail = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float startX = ImGui::GetCursorPosX();
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float valueW = valueSpec.font->CalcTextSizeA(valueSpec.size, FLT_MAX, 0.f, text).x;
    const bool shareLine = avail > valueW + gap + 24.f;
    LineText(label ? label : "", shareLine ? avail - valueW - gap : avail, labelSpec);
    if (shareLine) {
        ImGui::SameLine();
        ImGui::SetCursorPosX(startX + avail - valueW);
    }
    LineText(text, avail, valueSpec);
}

bool SettingToggleRow(const char *label, bool *value, const char *hint, ComponentOptions options) {
    ImGui::PushID(label ? label : "##setting-toggle");
    ImGui::BeginGroup();
    const float avail = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float startX = ImGui::GetCursorPosX();
    const float toggleScale = detail::CurrentParts().toggleHeightScale;
    const float toggleH = ImGui::GetFontSize() * toggleScale;
    const float toggleW = toggleH; // The switch is laid out in a square of its height.
    const float startY = ImGui::GetCursorPosY();
    const std::string_view visible = VisibleText(label);

    const bool shareLine = avail > toggleW + 24.f;
    ImGui::AlignTextToFramePadding();
    LineText(visible, shareLine ? avail - toggleW - ImGui::GetStyle().ItemSpacing.x : avail, CurrentText());
    if (shareLine) {
        ImGui::SameLine();
        ImGui::SetCursorPos({startX + avail - toggleW, startY + (ImGui::GetFrameHeight() - toggleH) * .5f});
    }
    // The switch has no visible label of its own, so it is announced here under the label of the row.
    ComponentOptions quiet = options;
    quiet.accessibility = nullptr;
    bool changed = Toggle("##toggle", value, quiet);
    if (detail::SemanticItem(options, label ? label : "", accessibility::SemanticRole::Toggle,
                             accessibility::SemanticAction::Toggle, *value)) {
        *value = !*value;
        changed = true;
    }
    if (hint && *hint)
        TextCaption(hint, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

bool LabeledCombo(const char *label, int *current, std::span<const char *const> items, const char *hint,
                  ComponentOptions options) {
    ImGui::PushID(label ? label : "##labeled-combo");
    ImGui::BeginGroup();
    RenderFieldTopRow(label, nullptr, options);
    ImGui::SetNextItemWidth(-1.f);
    const bool changed = Combo("##combo", current, items.data(), static_cast<int>(items.size()));
    if (hint && *hint)
        TextCaption(hint, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

void SectionHeader(const char *title, const char *subtitle, ComponentOptions options) {
    ImGui::BeginGroup();
    if (title && *title)
        TextHeading(title, options);
    if (subtitle && *subtitle)
        TextCaption(subtitle, options);
    ImGui::EndGroup();
}

bool LabeledDragFloat(const char *label, float *value, float speed, float minimum, float maximum,
                      const char *unit, const char *format, const char *hint, ComponentOptions options) {
    ImGui::PushID(label ? label : "##labeled-drag");
    ImGui::BeginGroup();
    RenderFieldTopRow(label, unit, options);
    const auto numSpec = ResolveTextSpec(TextRole::Numeric, false, options);
    const bool pushNum = numSpec.font != nullptr && numSpec.font != ImGui::GetFont();
    if (pushNum)
        detail::PushFontPixels(numSpec.font, numSpec.size);
    ImGui::SetNextItemWidth(-1.f);
    const bool changed = DragFloat("##drag", value, speed, minimum, maximum, format ? format : "%.3f");
    if (pushNum)
        ImGui::PopFont();
    if (hint && *hint)
        TextCaption(hint, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

bool LabeledInputText(const char *label, char *buffer, std::size_t bufferSize,
                      const char *placeholder, const char *hint, ImGuiInputTextFlags flags,
                      ComponentOptions options) {
    ImGui::PushID(label ? label : "##labeled-input");
    ImGui::BeginGroup();
    RenderFieldTopRow(label, nullptr, options);
    ImGui::SetNextItemWidth(-1.f);
    const bool changed = (placeholder && *placeholder)
        ? ImGui::InputTextWithHint("##input", placeholder, buffer, bufferSize, flags)
        : InputText("##input", buffer, bufferSize, flags);
    if (hint && *hint)
        TextCaption(hint, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

bool LabeledColorEdit4(const char *label, float col[4], ImGuiColorEditFlags flags,
                       const char *hint, ComponentOptions options) {
    ImGui::PushID(label ? label : "##labeled-color");
    ImGui::BeginGroup();
    RenderFieldTopRow(label, nullptr, options);
    ImGui::SetNextItemWidth(-1.f);
    const bool changed = ColorEdit4("##color", col, flags);
    if (hint && *hint)
        TextCaption(hint, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

bool LabeledSearchableCombo(const char *label, int *current, std::span<const char *const> items,
                            char *searchBuffer, std::size_t searchBufferSize,
                            const char *hint, ComponentOptions options) {
    ImGui::PushID(label ? label : "##labeled-searchable-combo");
    ImGui::BeginGroup();
    RenderFieldTopRow(label, nullptr, options);
    ImGui::SetNextItemWidth(-1.f);
    const bool changed = SearchableCombo("##combo", current, items, searchBuffer, searchBufferSize, {}, options);
    if (hint && *hint)
        TextCaption(hint, options);
    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

bool BeginCollapsibleSectionCard(const char *id, const char *title, bool *open, const char *subtitle,
                                 const IconAtlas *icons, IconId icon, ComponentOptions options) {
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;

    const auto &style = ImGui::GetStyle();
    const Theme *t = options.theme;
    const CardLook look = ResolveCardLook(t);
    ImGui::PushID(id ? id : "##collapsible-section-card");
    bool isOpen = open ? *open : true;

    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float padX = style.WindowPadding.x;
    const float padY = style.WindowPadding.y;

    ImDrawList *draw = window->DrawList;
    SectionCardState &state = OpenCard(draw, start, width, padY, t);

    const float headerH = std::max(ImGui::GetFrameHeight(), ImGui::GetTextLineHeight() + padY);
    ImGui::SetCursorScreenPos({start.x + padX, start.y + padY * .5f});
    const float innerW = std::max(1.f, width - padX * 2.f);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0)); // The header draws its own ring.
    bool toggled = ImGui::InvisibleButton("##header-toggle", {innerW, headerH}, ImGuiButtonFlags_EnableNav);
    ImGui::PopStyleColor();
    toggled = detail::SemanticItem(options, title ? title : "", accessibility::SemanticRole::Button,
                                   isOpen ? accessibility::SemanticAction::Collapse : accessibility::SemanticAction::Expand) ||
              toggled;
    if (toggled) {
        isOpen = !isOpen;
        if (open)
            *open = isOpen;
    }
    const bool hdrHovered = ImGui::IsItemHovered();
    const ImVec2 hMin = ImGui::GetItemRectMin();
    const ImVec2 hMax = ImGui::GetItemRectMax();
    if (hdrHovered) {
        detail::AddSmoothRectFilled(draw, hMin, hMax,
                                    ImGui::GetColorU32(detail::WithAlpha(style.Colors[ImGuiCol_Text], .05f)),
                                    std::min(look.radius, 6.f));
    }
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
        detail::DrawFocusGlow(draw, hMin, hMax, std::min(look.radius, 6.f), 1.f, style.Colors[ImGuiCol_NavCursor],
                              t ? t->stroke.focus : 2.f);
    const float chevSize = ImGui::GetFontSize() * .6f;
    float cx = hMin.x + 6.f;
    const float cy = (hMin.y + hMax.y) * .5f;
    detail::DrawChevron(draw, {cx + chevSize * .4f, cy}, chevSize,
                        ImGui::GetColorU32(style.Colors[ImGuiCol_TextDisabled]),
                        isOpen ? ImGuiDir_Down : ImGuiDir_Right, 1.6f);
    cx += chevSize + style.ItemInnerSpacing.x + 4.f;
    if (icons && icon != IconId::Count && GetIconInfo(icon)) {
        const float iconSz = ImGui::GetFontSize();
        const std::size_t lv = detail::IconLevel(iconSz);
        const auto tex = icons->textures[lv];
        if (tex.GetTexID() != ImTextureID{}) {
            const auto reg = GetIconRegion(icon, IconPixelSizes[lv]);
            draw->AddImage(tex, {cx, cy - iconSz * .5f}, {cx + iconSz, cy + iconSz * .5f},
                           reg.uv0, reg.uv1, ImGui::GetColorU32(style.Colors[ImGuiCol_Text]));
            cx += iconSz + style.ItemInnerSpacing.x;
        }
    }
    const auto headSpec = ResolveTextSpec(TextRole::Heading, false, options);
    const std::string_view titleVis = VisibleText(title);
    // The title comes first; the subtitle is dropped when it would touch it.
    const float titleRoom = std::max(0.f, hMax.x - 4.f - cx);
    if (!titleVis.empty())
        detail::AddTextEllipsis(draw, headSpec.font, headSpec.size, {cx, cy - headSpec.size * .5f},
                                ImGui::GetColorU32(headSpec.color), titleVis, titleRoom);
    if (subtitle && *subtitle) {
        const auto capSpec = ResolveTextSpec(TextRole::Caption, true, options);
        const float subW = capSpec.font->CalcTextSizeA(capSpec.size, FLT_MAX, 0.f, subtitle).x;
        const float titleW = headSpec.font->CalcTextSizeA(headSpec.size, FLT_MAX, 0.f, titleVis.data(),
                                                          titleVis.data() + titleVis.size()).x;
        if (titleW + subW + 14.f < titleRoom)
            draw->AddText(capSpec.font, capSpec.size, {hMax.x - subW - 4.f, cy - capSpec.size * .5f},
                          ImGui::GetColorU32(capSpec.color), subtitle);
    }

    if (!isOpen) {
        FinishCard(draw, state, hMax.y + padY * .5f, look);
        CloseCard();
        ImGui::PopID();
        return false;
    }

    const float sepY = hMax.y + padY * .35f;
    draw->AddLine({start.x + padX, sepY}, {start.x + width - padX, sepY},
                  ImGui::GetColorU32(detail::WithAlpha(style.Colors[ImGuiCol_Text], look.isDark ? .08f : .09f)), 1.f);
    ImGui::SetCursorScreenPos({start.x + padX, sepY + padY * .65f});
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(start.x + width - padX - ImGui::GetWindowPos().x + ImGui::GetScrollX());
    ImGui::PushItemWidth(innerW);
    NarrowContent(state, start.x + width - padX);
    return true;
}

void EndCollapsibleSectionCard() {
    EndSectionCard();
}

void AlertBanner(const char *id, const char *message, StatusKind kind, const char *title,
                 ComponentOptions options) {
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return;

    const auto &style = ImGui::GetStyle();
    const Theme *t = options.theme;
    const bool isDark = t ? (t->scheme == ColorScheme::Dark) : detail::CurrentIsDark();

    const ImVec4 tone = detail::StatusColor(kind, t);

    ImGui::PushID(id ? id : "##alert-banner");
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
    const float padX = std::max(10.f, style.FramePadding.x);
    const float padY = std::max(7.f, style.FramePadding.y);
    const float barW = 3.f;
    const float barX = start.x + std::max(6.f, style.FramePadding.x * .5f);
    const float textLeft = barX + barW + padX * .75f;
    const float textRight = start.x + width - padX;

    ImDrawList *draw = window->DrawList;
    SectionCardState &state = OpenCard(draw, start, width, padY, t);

    ImGui::SetCursorScreenPos({textLeft, start.y + padY});
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(std::max(textLeft + 16.f, textRight) - ImGui::GetWindowPos().x + ImGui::GetScrollX());

    const ImVec4 baseBg = (t && t->semantic.surface.w > 0.f) ? t->semantic.surface : style.Colors[ImGuiCol_WindowBg];
    const ImVec4 bg = detail::MixColor(baseBg, tone, isDark ? .14f : .10f);
    const ImVec4 textCol = detail::ReadableOn(tone, bg, style.Colors[ImGuiCol_Text]);
    if (title && *title) {
        const auto headSpec = ResolveTextSpec(TextRole::Body, true, options);
        detail::PushFontPixels(headSpec.font, headSpec.size);
        ImGui::PushStyleColor(ImGuiCol_Text, textCol);
        ImGui::TextWrapped("%s", title);
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    if (message && *message) {
        ImGui::PushStyleColor(ImGuiCol_Text, (title && *title) ? style.Colors[ImGuiCol_Text] : textCol);
        ImGui::TextWrapped("%s", message);
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();

    const float bottom = std::max(start.y + padY * 2.f + ImGui::GetTextLineHeight(),
                                  ImGui::GetItemRectMax().y + padY);
    const ImVec2 end{start.x + width, bottom};
    const float radius = std::max(4.f, style.FrameRounding);

    state.splitter.SetCurrentChannel(draw, 0);
    detail::AddSmoothRectFilled(draw, start, end, ImGui::GetColorU32(bg), radius);
    detail::AddSmoothRect(draw, start, end, ImGui::GetColorU32(detail::WithAlpha(tone, .32f)), radius, 1.f);
    draw->AddRectFilled({barX, start.y + padY}, {barX + barW, end.y - padY},
                        ImGui::GetColorU32(tone), 1.5f);
    state.splitter.Merge(draw);
    CloseCard();

    ImGui::SetCursorScreenPos(start);
    ImGui::Dummy({width, end.y - start.y});
    ImGui::PopID();
}
} // namespace imkit
