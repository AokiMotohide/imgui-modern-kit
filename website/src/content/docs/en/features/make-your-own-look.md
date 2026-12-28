---
title: "Make your own look"
description: "A look in ImKit is one value, imkit::Theme: colours, corners, outline, shadow, type sizes and an optional skin."
---

A look in ImKit is one value, `imkit::Theme`: colours, corners, outline, shadow, type sizes and an optional skin. Apply it once with `ApplyTheme` and both plain `ImGui::` widgets and ImKit components follow it. The five steps below go from shallow to deep. Start at the shallowest one that does what you need; each step builds on the one before.

![Theme Studio loading the blueprint, pastel-pop and sticker looks](/imgui-modern-kit/docs-images/v4-studio-poster.png)

[Open native GIF](https://raw.githubusercontent.com/AokiMotohide/imgui-modern-kit/main/docs/images/v4-studio.gif)

## The five steps

| Step | You write | You get |
|---|---|---|
| 1 | `MakeTheme(ThemePreset::…)` | One of the 14 presets (including `Classic` for 4.1 shapes) |
| 2 | `BrandPalette` with four colours, `SetCornerStyle` | A complete theme from your brand colours |
| 3 | A few `key = value` lines | Outline, shadow, density and any token, changed without rebuilding |
| 4 | Fields of `Theme` | Every token, directly |
| 5 | `Skin`, `DrawNineSlice`, `DrawBackdropPattern` | Your own drawing for frames and backgrounds |

## Step 2: four colours and a corner style

```cpp
imkit::BrandPalette brand;
brand.canvas  = ImVec4(1.00f, 0.91f, 0.66f, 1);   // window background
brand.surface = ImVec4(1.00f, 0.96f, 0.84f, 1);   // panels and cards
brand.text    = ImVec4(0.29f, 0.16f, 0.09f, 1);
brand.accent  = ImVec4(0.70f, 0.33f, 0.18f, 1);   // primary buttons, focus, selection
imkit::Theme theme = imkit::MakeBrandTheme(brand);
imkit::SetCornerStyle(theme, imkit::CornerStyle::Round);
imkit::ApplyTheme(theme, scale);                  // before ImGui::NewFrame()
```

`raised`, `border`, `textSecondary`, `success`, `warning` and `error` are optional; a colour left at alpha 0 is derived. Control states and selection follow from the four colours. Secondary text and the border are derived against every surface they sit on, so they keep their contrast. The light or dark scheme follows the canvas.

Check `ValidateContrast(theme)` after building a theme. A `false` is a warning: the theme still applies, and the host decides whether to show it. Typography, motion and density keep their defaults; change them on the returned value.

## Step 3: a theme file

`ParseTheme` reads `key = value` lines on top of a base theme. Only the keys that appear change, so a file can be a handful of lines.

```
# my.theme
preset = warm-sand
corner = round
stroke.border = 3
elevation.hard = true
elevation.offset = 0 3
semantic.shadow = #4a2a18
```

```cpp
const std::string text = ReadWholeFile("my.theme");     // the host reads the file
const imkit::ThemeParseResult result = imkit::ParseTheme(text, theme);
if (!result.warnings.empty()) Log(result.warnings);     // bad lines are skipped, never fatal
imkit::ApplyTheme(theme, scale);
```

Keys apply in this order: `preset` replaces the base (fonts and skin are kept), then the `brand.*` colours rebuild the colour tokens, then every other key from top to bottom. `corner = sharp | soft | round` is a shortcut for `SetCornerStyle`. A `#` starts a comment line; colours are `#RRGGBB` or `#RRGGBBAA`. `brand.*` needs `brand.canvas`, `brand.surface`, `brand.text` and `brand.accent`; with fewer, none of them is applied and a warning is returned.

ImKit reads and writes no files and watches nothing. For development, reload the file when its timestamp changes and call `ParseTheme` on a fresh base theme. For release, embed the text as a string literal. `SerializeTheme(theme)` writes every token the parser understands, which is the quickest way to start a file.

## Outlines, corners and shadows

- **Outline.** A border of 2 design pixels or more (`theme.stroke.border`) is an outline: it is drawn in the full-strength border colour on windows, popups, frames and every button variant. Below 2 it stays a soft hairline, exactly as before. Dividers, tree lines and table lines never exceed 1.
- **Components that follow the outline.** Besides windows and buttons: the ring of the spinner and of a loading toast (in the border colour, under the accent arc), progress bars, circular progress and the donut chart (a bordered track), stage markers and connectors, timeline clips, bar chart bars, step sequencer cells, schedule events, the range slider rail and the thin frames of the Show module. Where a component drew a 1 px line, it now draws the outline width in full strength.
- **Corners.** `SetCornerStyle` sets `radius.subtle`, `control` and `overlay` together: Sharp, Soft (the default) or Round; `CornerStyle::Pill` was removed in 4.2. Windows and images never use a radius larger than the overlay radius, so even a very large control radius does not turn them into capsules.
- **Button outline.** `stroke.button` gives buttons a heavier outline than other frames, for example 3 against 2 on cards. `stroke.dashedDisabled` draws the outline of a disabled ImKit button as dashes, so "not now" does not depend on colour alone. `stroke.primary` gives only the primary button its own outline width, drawn in `stroke.primaryColor` (alpha zero uses onAccent), so other buttons can keep a hairline.
- **Shadow.** `elevation.hard` replaces the blurred shadow with a solid copy of the shape moved by `elevation.offset`, in `semantic.shadow`. `DrawShadow` draws it for your own shapes and `OverlayDecoration` uses it for popups. Buttons that receive the theme draw it behind the frame and move down by the offset while pressed.

## Text roles and fonts

`PushTextRole(theme, TextRole::Heading)` pushes the size from `theme.typography` and, for headings and titles, the font from `theme.fonts.display` (then `emphasis`, then `regular`). Pair it with `PopTextRole()`. ImKit does not load fonts: put the glyphs into your atlas and pass the pointers in `theme.fonts`.

## Step 5: skins and backdrops

A `Skin` replaces the frame and background of ImKit components with your own drawing. The label, icon, focus ring, accessibility, tooltip, input and return value stay with the library.

```cpp
static bool DrawFrame(const imkit::SkinFrame& frame, void* user) {
    if (frame.part != imkit::SkinPart::Button)
        return false;                                  // anything else keeps the default look
    frame.draw->AddRectFilled(frame.min, frame.max, fill, frame.rounding);
    frame.draw->AddRect(frame.min, frame.max, ink, frame.rounding, 0, 3.f);
    return true;
}
imkit::Skin skin{&DrawFrame, nullptr};
theme.skin = &skin;                                    // non-owning, like theme.fonts
imkit::ActionButton("Go", imkit::ActionVariant::Primary, {}, {&theme});
```

`SkinFrame` carries the rectangle, rounding, part (`Button`, `Badge`, `Card`), variant or status, the interaction state and an eased `hover` value. `DrawNineSlice` stretches a picture you loaded over a rectangle while keeping its corners; `NineSliceQuads` gives the same split without drawing. `DrawBackdropPattern` fills a rectangle with `Dots`, `Stripes` or `Rays`. `BackdropStyle::phase` shifts the pattern origin in screen pixels and `BackdropStyle::scale` multiplies its spacing and size; pass a canvas pan offset and zoom to keep the pattern fixed to the world while the view moves. The defaults draw the unshifted pattern. Neither helper loads or owns a texture.

### Animated pictures and progress thumbs

`Sprite` plays a sheet of equally sized frames that you loaded into one texture. Describe the sheet with `SpriteSheet` (cell size, columns, frame count, fps, `Loop`, `Once` or `HoldLast`, and the `restFrame`), keep one `SpriteState` per sprite, and pass the host's monotonic time.

```cpp
imkit::SpriteSheet walk;
walk.texture = walkTexture;                       // the host loads and owns it
walk.sheetPixels = {1920, 640};
walk.cellPixels = {160, 128};
walk.columns = 12;
walk.frames = 36;
walk.fps = 24.f;
walk.restFrame = 0;                               // shown under reduced motion
static imkit::SpriteState state;
const bool animate = theme.motion.enabled && !theme.motion.reducedMotion;
imkit::Sprite("walk", walk, state, ImGui::GetTime(), {80, 64}, animate);
```

`SpriteFrameAt` and `SpriteFrameUV` give the frame number and texture coordinates without a Dear ImGui context; `DrawSprite` draws one frame into any rectangle. `DrawSpriteScatter` repeats one frame over a rectangle on a staggered grid, as a faint wallpaper: `SpriteScatterStyle` sets `spacing`, `size` (the longer side, keeping the cell's aspect), `tint` (its alpha sets how faint), `stagger` (shift per row as a fraction of the spacing, default .5), `phase` and `scale`. It clips to the rectangle and widens the spacing to stay under about 2000 sprites. `ProgressTrackView::thumb` lets you draw on the leading edge of a progress fill, for example a sprite that rides it. The callback receives the draw list, the track rectangle, the head position and the shown fraction; `thumbHeight` reserves layout height above the track so the picture does not cover the header.

### Keyframe motion and layered pictures

`imkit/motion.h` evaluates the common motion-file layout: a track is a list of `[time, value, curve]` keys, and each key names the curve used to arrive at it (`linear`, `in`, `out`, `inOut`, `sine`, `outBack`, `inBack`, `hold`, `spring`). ImKit reads no files; parse your format into `MotionKey` spans.

```cpp
const double t = imkit::WrapMotionTime(ImGui::GetTime() - start, 4.0);
imkit::LayerPose pose;
pose.offset.y = float(imkit::EvaluateMotionTrack(logoY, t));
pose.rotationDegrees = float(imkit::EvaluateMotionTrack(logoRotation, t));
imkit::DrawLayeredMotion(draw, layers, {&pose, 1}, stageOrigin, stageScale);
```

`MotionLayer` places a host-owned texture on the designer's stage with a pivot; `LayerPose` moves, scales, rotates and fades it like a CSS transform. `PoseLayerQuad` gives the corners without drawing. With reduced motion, pass the rest pose. `ApplyEasing` exposes the theme curves, including `OutBack`, `InBack` and `Spring`, shaped by `EasingShape`.

The curves and tracks need no Dear ImGui. `imkit/easing.h` (`Easing`, `EasingShape`, `ApplyEasing`) and `imkit/motion_curve.h` (`MotionEase`, `MotionKey`, `EvaluateMotionTrack`, `WrapMotionTime`) build into the `imkit::motion` target, so a renderer or a tool can evaluate the same tracks without linking the UI. `imkit::imkit` links it, and `imkit/motion.h` and `imkit/theme.h` include both headers, so existing code needs no change.

### Status badges on canvases, and illustrated messages

`DrawStatusBadge` draws the same badge as `StatusBadge` at a position on a draw list, for cards and overlays that do not
use layout. `StatusKind::Live` marks an output that is on air (a ring around the dot, in the destructive colour) and
`StatusKind::Active` a mode the user turned on (accent colour).

`DrawEmptyMessage` fills an empty area with a picture, a heading and a hint, and returns where one button fits.
`BeginResultCard` / `EndResultCard` show the result of a finished task with the picture moving for `motionSeconds` after
each new `signature`. The picture is an `IllustrationRef` to a host-owned `SpriteSheet`; without one, only the text is
drawn. The library ships no picture.

```cpp
imkit::IllustrationRef idle{&hostIdleSheet, 0.95f};
const ImVec2 button = imkit::DrawEmptyMessage(draw, minimum, maximum, idle, "No projectors yet",
                                              "Add one in Setup", ImGui::GetTime(), animate);
imkit::DrawStatusBadge(draw, {x, y}, "On air", imkit::StatusKind::Live);
```

### Glow frames

`DrawGlowFrame` lights the edge of any rectangle: a window, a panel or the whole viewport. Use it for a state that applies to everything inside, such as remote control, recording or a live output. Keep one `GlowFrameState` per frame and pass the host's monotonic time.

```cpp
imkit::GlowFrameStyle glow;
glow.color = theme.semantic.accent;
glow.motion = imkit::GlowMotion::Breathe;         // Steady, Breathe or Orbit
glow.placement = imkit::GlowPlacement::Inside;    // Inside, Outside or Centered
glow.period = 2.4f;                               // seconds per breath or lap
glow.spread = 28.f;                               // width of the soft light in pixels
static imkit::GlowFrameState state;
const bool animate = theme.motion.enabled && !theme.motion.reducedMotion;
if (commandArrived)
    state.Pulse();                                // one ripple from the edge
imkit::DrawGlowFrame(ImGui::GetWindowDrawList(), min, max, glow, state, ImGui::GetTime(), recording, animate);
```

| Group | Fields |
| --- | --- |
| Light | `color`, `intensity`, `spread`, `falloff`, `lineThickness`, `lineIntensity`, `rounding`, `placement` |
| Motion | `motion`, `period`, `minimumIntensity` (low point or track level), `orbitHeads`, `orbitLength`, `fadeSeconds` |
| Ripples | `rippleSeconds`, `rippleDistance`, `rippleInterval` (0 starts them only on `Pulse()`) |

The return value is true while the picture changes over time, so a host that sleeps between frames knows to draw another one. Under reduced motion the light is steady, ripples flash in place and nothing fades. `GlowFrameLevel` gives the brightness of a breath without a Dear ImGui context. [`ExternalControlIndicator`](../shell/#external-control-indicator) puts a glow frame around the viewport.

## What follows the theme on its own

`ApplyTheme` writes `ImGuiStyle`, so colours, corners and outlines reach plain `ImGui::` widgets and ImKit components called without options. Skins, the hard shadow on buttons and text roles need the theme itself: pass it as `ComponentOptions::theme` (`imkit::ComponentOptions{&theme}`) or to the function. ImKit keeps no global current theme. A host that calls components in many places usually wraps them once.

## Theme file keys

Colours are `#RRGGBB[AA]`, numbers are plain decimals, switches are `true` or `false`.

| Keys | Value |
|---|---|
| `preset` | A preset ID such as `warm-sand` |
| `corner` | `sharp`, `soft` or `round` |
| `surface.style`, `slider.look` | `flat` or `tactile`; `track` or `fill` |
| `scheme`, `contrast`, `density` | `light` or `dark`; `standard` or `high-contrast`; `compact`, `comfortable` or `touch` |
| `brand.canvas`, `brand.surface`, `brand.text`, `brand.accent` | Required together; colours |
| `brand.raised`, `brand.border`, `brand.text-secondary`, `brand.success`, `brand.warning`, `brand.error`, `brand.crown` | Optional colours (`brand.crown` is the top of the window: menu bar and step band) |
| `semantic.canvas`, `surface`, `surface-raised`, `overlay`, `text`, `text-secondary`, `text-disabled`, `border`, `accent`, `on-accent`, `success`, `warning`, `error`, `shadow` | Colours |
| `semantic.control.rest`, `hover`, `pressed`, `focused`, `selected`, `disabled` | Colours |
| `typography.caption`, `body`, `label`, `heading`, `title`, `monospace` | Sizes, 1 to 200 |
| `radius.subtle`, `control`, `overlay` | 0 to 1000 |
| `stroke.border`, `stroke.focus`, `stroke.button`, `stroke.primary` | 0 to 32 (`stroke.button` 0 uses `stroke.border`; `stroke.primary` 0 keeps `stroke.button`) |
| `stroke.primary-color` | Colour of the primary button's outline |
| `stroke.dashed-disabled` | `true` or `false` |
| `elevation.surface`, `raised`, `overlay` | 0 to 128 |
| `elevation.offset` | Two numbers, −64 to 64, such as `0 3` |
| `elevation.hard` | Switch |
| `opacity.disabled`, `opacity.scrim` | 0 to 1 |
| `motion.control-seconds`, `motion.overlay-seconds` | 0 to 10 |
| `motion.enabled`, `motion.reduced` | Switch |
| `motion.easing` | `linear`, `ease-out`, `ease-in-out`, `ease-in`, `out-back`, `in-back` or `spring` |
| `layout.control-height`, `spacing-x`, `spacing-y`, `horizontal-padding`, `window-padding-x`, `window-padding-y`, `cell-padding-y`, `indent`, `scrollbar`, `grab-min`, `separator-text-padding-y` | Optional lengths. Unset keeps the density; an unset line is not written |
| `layout.check-height-scale`, `toggle-height-scale` | Optional, 1 to 4. Checkbox and Toggle height as a multiple of the font size (defaults 1.45 and 1.75) |
| `layout.dialog-padding-scale`, `progress-bar-height-scale` | Optional multiples (defaults 1.3 and 0.2) |
| `layout.badge-extra-height`, `segmented-inset` | Optional pixels (defaults 8 and 3) |
| `node.header-fill` | `strip`, `tinted`, `flat`, `gradient` or `none` |
| `node.link-color` | `output-type`, `input-type`, `gradient` or `accent` |
| `node.link-arrow` | `middle`, `none` or `end` |
| `node.canvas`, `node.grid`, `node.header` | Colours; alpha zero follows the semantic colours |
| `node.header-tint` | Optional, 0 to 1 |
| `node.rounding`, `header-height`, `pin-radius`, `link-width`, `grid-size` | Optional; 0 to 64, 8 to 200, 1 to 32, 0.5 to 16, 4 to 400 |
| `node.pin-seat`, `node.flow-link-width` | Optional; 0 to 12, 0.5 to 16 |
| `node.hollow-pins`, `node.highlight-links` | Switch |

Unknown keys and values out of range are skipped with a warning. Key names are stable: they are never renamed or reused.

## Limits

- Skins and the button shadow reach only components that receive the theme, as described above.
- `editor` colours (clips, axes, markers) are not part of the theme file; `MakeBrandTheme` leaves the ones it does not derive at their Precision values.
- Fonts, textures, files and the lifetime of a skin belong to the host.
- A backdrop is redrawn every frame. For a large, fine halftone, bake a texture and draw it as an image.
