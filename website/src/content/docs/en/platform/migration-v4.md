---
title: "Migrate from v3"
description: "To keep the 3.3 look, set the old values after you build the theme. ResolveTheme recomputes the metrics from the density, so assign them last:"
---

**Who needs this:** every application that links ImKit 3.x. Source changes are small. Rebuilding is mandatory, and the default look changes unless you set the old values yourself.

## Four steps

| Step | What to do | Why |
| --- | --- | --- |
| 1 | Rebuild your application and **every** ImKit static library with the current 4.x headers. Ask for `find_package(imkit 4.3 CONFIG REQUIRED)`. | Several public structs grew. A 3.x object next to a 4.x structure reads the wrong layout. The Dear ImGui revision is unchanged. |
| 2 | Look at the app once with the new defaults. Keep them, or restore the old tokens below. | Radii, shadows, motion and control height changed. |
| 3 | Replace deprecated spellings when the compiler warns. | They still compile in 4.0 but are marked `[[deprecated]]`. |
| 4 | If you call `imkit::Combo`, `BeginCombo`, `RadioButton` or the `Slider*` family, retest them. | They are now ImKit wrappers, not forwards to `ImGui::`. |

## Default tokens that changed

| Token | 3.3.0 | 4.0.0 |
| --- | --- | --- |
| `Radius` subtle / control / overlay | 2 / 4 / 6 | 4 / 8 / 12 |
| `Elevation` raised / overlay | 2 / 5 | 4 / 14, plus `offset` and `hard` |
| `Opacity::disabled` | 1 | 0.55 |
| `Metrics::controlHeight` (Comfortable) | 28 | 30 |
| `Metrics::horizontalPadding` (Comfortable) | 10 | 12 |
| `Motion` control / overlay seconds | 0.06 / 0.10 | 0.14 / 0.20 |

To keep the 3.3 look, set the old values after you build the theme. `ResolveTheme` recomputes the metrics from the density, so assign them last:

```cpp
auto theme = imkit::MakeTheme(imkit::ThemePreset::PrecisionLight);
theme.radius = {2, 4, 6};
theme.elevation.raised = 2;
theme.elevation.overlay = 5;
theme.opacity.disabled = 1.f;
theme.motion.controlSeconds = 0.06f;
theme.motion.overlaySeconds = 0.10f;
theme.metrics.controlHeight = 28;
theme.metrics.horizontalPadding = 10;
imkit::ApplyTheme(theme, 1.0f);
```

The coloured presets (Graphite, Midnight, Ocean, Forest, Violet, Warm Sand, Rose, Solar) are now built from four brand colours, so their derived colours differ slightly from 3.x. Precision Light and Precision Dark keep their own palettes.

## Deprecated spellings

| Deprecated | Use instead |
| --- | --- |
| `StatusBadge(text, kind, const Theme*)` | `StatusBadge(text, kind, ComponentOptions{&theme})` |
| `NotificationCard(n, now, const Theme*)` | `NotificationCard(n, now, ComponentOptions{&theme})` |
| `ValidationMessage(message, invalid, const Theme*)` | `ValidationMessage(message, invalid, ComponentOptions{&theme})` |
| `EmptyState(message)` | `EmptyState(id, StateView, options)` |
| `Progress(id, fraction, label)` | `Progress(id, ProgressView, ProgressPresentation, ...)` or `ProgressTrack` |
| `ToastRegion(span<Notification>)` | `ToastViewport` |

Define `IMKIT_DEPRECATED(message)` as nothing to silence the warnings while you migrate.

## Other behaviour changes

- `SemanticRole` gains `Slider` and `Meter`. `RangeSlider` publishes `Slider` nodes instead of `Group` to assistive technology.
- Chevron combos do not mark the item as edited; use the return value as before.
- `PtzState` keeps only `speed` public.
- `IMKIT_VERSION` now reports `4.0.0`. It stayed at `3.0.0` through 3.1 to 3.3.

## Check it worked

- The build reports no mismatch between object and header versions, and `find_package(imkit 4.1)` resolves.
- Open the app next to the Gallery (`imkit_gallery`) and compare **Before / After** with your own screens.
- Run your own tests with the deprecation warnings on, then turn them into fixes one at a time.

## Upgrading from 4.0 to 4.1

4.1 adds to the public structures and changes the default look of the node editor. Nothing else changes by default: control sizes, colours, motion and the show module draw as in 4.0, and every new field defaults to the previous behaviour.

| Step | What to do | Why |
| --- | --- | --- |
| 1 | Rebuild your application and **every** ImKit static library with the 4.1 headers. Ask for `find_package(imkit 4.1 CONFIG REQUIRED)`. | `Theme`, `ThemeScope`, `Metrics`, `PtzView`, `ProgressTrackView` and the node editor structures grew at their end. A 4.0 object next to a 4.1 structure reads the wrong layout. A request for `4.0` no longer matches 4.1. |
| 2 | If you use the node editor, look at it once. Keep the new look, or restore the old values below. | The default look changed. |

Node editor defaults that changed:

| 4.1 default | Restore 4.0 |
| --- | --- |
| Links take the output socket's type colour, or the accent without type colours | `style.linkColor = LinkColorSource::Accent` |
| The status line of an `Idle` node with no time or progress is hidden | `style.status = StatusDisplay::Always` |
| `NodeKind::Reroute` is a 16-unit knot with both sockets at its centre | None |
| An unconnected required input is marked | None |
| Link labels sit in a pill, and the resize grip scales with the zoom | None |

The full list is in the [changelog](https://github.com/AokiMotohide/imgui-modern-kit/blob/main/CHANGELOG.md) and the [4.1 additions](../../api/v4-1/).

## Upgrading from 4.1 to 4.2

4.2 rebuilds 22 standard controls with continuous-curvature smooth corners (`PartStyle` / 4 customisation layers), derives OKLCH surface zones and docked window roles, adds `DrawGlowFrame`, `ExternalControlIndicator`, `StepBand`, `TransferCurveEditor` and timeline filmstrips, and moves keyframe easing into Dear ImGui-free `imkit::motion`. Two breaking changes apply, and public structs grew at their end, so rebuild your application and every linked ImKit library with the 4.2 headers.

| Step | What to do | Why |
| --- | --- | --- |
| 1 | Rebuild your application and **every** ImKit library with the 4.2 headers. Request `find_package(imkit 4.2 CONFIG REQUIRED)`. | `Theme`, `SurfaceZoneColors`, `Metrics`, `ToastView`, `TimelineOptions` and widget headers grew or added targets (`imkit::motion`). Older `4.1` requests will not resolve. |
| 2 | Update any direct call to `imkit::workflow::DrawPlateMark`. | `bool blocked` was replaced with `PlateMarkDecor` (`blocked` dot and three-step `PlateGrowth`). |
| 3 | Replace `CornerStyle::Pill` and theme text `corner = pill` with `Round`. | Capsule buttons read as tags and squeeze labels; `Round` is the largest corner preset. |
| 4 | Keep the modern smooth-corner default or select `ThemePreset::Classic`. | All 22 controls now draw with smooth continuous corners by default; `Classic` keeps 4.1 Dear ImGui shapes. |

See [4.2 additions](../../api/v4-2/) for the new headers, four-layer customisation (`imkit/part_style.h`) and ownership contracts.

## Upgrading from 4.2 to 4.3

4.3 adds form and card components, makes flat surfaces and the track slider the default, changes several node editor defaults and adds timeline display options. Public structures grew, so rebuild your application and every linked ImKit library with the 4.3 headers.

| Step | What to do | Why |
| --- | --- | --- |
| 1 | Rebuild your application and **every** ImKit library with the 4.3 headers. Request `find_package(imkit 4.3 CONFIG REQUIRED)`. | `Theme`, `ComponentOptions`, `SliderStyle`, `TimelineOptions`, `TimelineLabels` and `HierarchyRowView` grew. A `4.2` request will not resolve. |
| 2 | Replace positional aggregate initialisation of `TimelineOptions`, `TimelineLabels` and `Theme` with designated initialisers or member assignment. | New members were inserted before existing ones, so positional values would move to other members. |
| 3 | Check code that reads the item after `Segmented`. | The control is now one item: `GetItemRectMin/Max` and `IsItemHovered` refer to the whole control, not to the last segment. |
| 4 | Look at the application once. Keep the new defaults or restore the values below. | The default look changed. |

### Surfaces, sliders and type

| 4.3 default | Set for the earlier value |
| --- | --- |
| `Theme::surfaceStyle` is `Flat`; buttons have no press depth | `theme.surfaceStyle = imkit::SurfaceStyle::Tactile;` (see below) |
| `Theme::sliderLook` is `Track`, with the value in a box | No value matches 4.2 (see below) |
| Slider rail height 6 | `theme.partOverrides.SetVar(imkit::Part::Slider, imkit::PartVar::TrackHeight, 4.f);` |
| `typography.heading` is 16 | `theme.typography.heading = 15.f;` then `imkit::ResolveTheme(theme);` |
| `ActionButtonMinimumWidth()` is three text heights | Pass `ImVec2(ImGui::GetFontSize() * 4.f, 0)` as the button size |

```cpp
auto theme = imkit::MakeTheme(imkit::ThemePreset::PrecisionDark);
theme.typography.heading = 15.f;
imkit::ResolveTheme(theme);
theme.surfaceStyle = imkit::SurfaceStyle::Tactile;
theme.partOverrides.SetVar(imkit::Part::Slider, imkit::PartVar::TrackHeight, 4.f);
imkit::ApplyTheme(theme, 1.0f);
```

The 4.2 look is not fully restored by these settings:

- `Tactile` restores the 1 px press depth, but it also draws gradients and shadows that 4.2 did not have. `Flat` lacks the top highlight line that 4.2 drew on buttons.
- 4.2 sliders showed the value as plain text beside the rail. `Track` draws it in a box, and `Fill` draws the value inside the frame.
- Small buttons are taller, check box and radio edges are stronger, hover and pressed colours are derived differently, and drag fields show their arrows only while hovered or active.
- `DrawFocusRing` now draws a soft glow and ignores its `gap` argument.

### Node editor

| 4.3 default | Restore 4.2 |
| --- | --- |
| Tinted headers, tint 0.18 | `theme.node.headerFill = imkit::NodeHeaderFill::Strip; theme.node.headerTint = .16f;` |
| Socket seat 2.2 | `theme.node.pinSeat = 0.f;` |
| Connected links highlighted | `theme.node.highlightLinks = false;` |
| Unconnected sockets hollow | `theme.node.hollowPins = false;` |

Set these before `MakeNodeStyle(theme)`. If you build `NodeStyle` yourself, set `headerFill`, `headerTint`, `pinSeat`, `highlightConnectedLinks` and `hollowUnconnectedPins` on it. Float values in pin rows now use the `Fill` slider, and long node titles and pin labels end in `...`.

See [4.3 additions](../../api/v4-3/) for the new calls.
