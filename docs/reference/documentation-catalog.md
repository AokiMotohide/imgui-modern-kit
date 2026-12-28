# Documentation catalog

[日本語](文書カタログ.md) · [Table of Contents](../README.md)

This catalog outlines all public ImKit documentation, their intended audiences, roles, and implementation mappings.
Every document is maintained as an English and Japanese pair.

## Overview

Documentation is organized into five structured categories based on development phase and intent:

1. **Getting Started (`getting-started/`)**: Setup, design philosophy, and core principles.
2. **Tutorials (`tutorials/`)**: Step-by-step guides for building real application screens.
3. **Architecture (`architecture/`)**: Internal design, design system tokens, and dependencies.
4. **Components (`components/`)**: Component specifications and host ownership contracts.
5. **Reference (`reference/`)**: Complete API listings, validation records, migration, and troubleshooting.

## Document catalog by category

### 1. Getting Started

| Document (EN / JA) | Audience & Focus | Headers / Source |
|---|---|---|
| [Getting Started](../getting-started/getting-started.md) / [JA](../getting-started/導入ガイド.md) | CMake integration and minimal initialization | `imkit/imkit.h` |
| [How it Works](../getting-started/how-it-works.md) / [JA](../getting-started/仕組みと設計思想.md) | Dear ImGui frame loop and host-ownership mental model | Overall architecture |
| [Guide](../getting-started/guide.md) / [JA](../getting-started/利用ガイド.md) | Theme application and core component usage | `imkit/imkit.h` |
| [Gallery Guide](../getting-started/gallery.md) / [JA](../getting-started/ギャラリーガイド.md) | Interactive sample gallery startup, usage, and verification | `examples/gallery/` |
| [Examples & Recipes](../getting-started/examples-recipes.md) / [JA](../getting-started/実例とレシピ.md) | Module-by-module real-world code recipes | Various modules |

### 2. Tutorials

| Document (EN / JA) | Audience & Focus | Headers / Source |
|---|---|---|
| [Build First App](../tutorials/build-first-app.md) / [JA](../tutorials/最初のアプリの作成.md) | Creating a minimal standalone ImKit application | `imkit/imkit.h` |
| [Build Settings Screen](../tutorials/build-settings-screen.md) / [JA](../tutorials/設定画面の作成.md) | Property grids, toggle rows, and toast notifications | `imkit/workflow.h` |
| [Build Node Editor](../tutorials/build-node-editor.md) / [JA](../tutorials/ノードエディタの作成.md) | Snapshot/request node graph editing | `imkit/node_editor.h` |
| [Build Timeline](../tutorials/build-timeline.md) / [JA](../tutorials/タイムラインの作成.md) | Multi-track timeline, trimming, and fade transitions | `imkit/video.h` |
| [Custom Component](../tutorials/custom-component.md) / [JA](../tutorials/カスタムコンポーネントの作成.md) | Building custom widgets with design tokens | `imkit/imkit.h` |

### 3. Architecture

| Document (EN / JA) | Audience & Focus | Headers / Source |
|---|---|---|
| [Architecture](../architecture/architecture.md) / [JA](../architecture/アーキテクチャ.md) | Layer structure, module dependencies, and state boundaries | Overall design |
| [Design System](../architecture/design-system.md) / [JA](../architecture/デザインシステム.md) | Color, spacing, typography tokens, and accessibility | `imkit/theme.h` |
| [Themes](../architecture/themes.md) / [JA](../architecture/テーマ.md) | 14 preset themes, ThemeScope, and custom palette | `imkit/theme.h` |
| [Make your own look](../architecture/make-your-own-look.md) / [JA](../architecture/世界観を作る.md) | Brand palette, theme file, outline, shadow, text roles, skins and backdrops | `imkit/theme.h`, `imkit/skin.h`, `imkit/decor.h` |
| [Icons](../architecture/icons.md) / [JA](../architecture/アイコン.md) | 321 icons, seven-size atlases, GPU upload and HiDPI drawing | `imkit/icons.h` |
| [Dependencies](../architecture/dependencies.md) / [JA](../architecture/依存関係.md) | Pinned Dear ImGui docking revision and CMake options | `CMakeLists.txt` |

### 4. Components

| Document (EN / JA) | Audience & Focus | Headers / Source |
|---|---|---|
| [Basic Components](../components/components.md) / [JA](../components/基本コンポーネント.md) | Buttons, badges, segments, switches, and core widgets | `imkit/imkit.h` |
| [Node Editor](../components/node-editor.md) / [JA](../components/ノードエディタ.md) | Node canvas, pins, links, selection, and gesture contracts | `imkit/node_editor.h` |
| [Timeline Editing](../components/timeline-editing.md) / [JA](../components/タイムライン編集.md) | Clip placement, ripple trims, roll, and slide editing | `imkit/video.h` |
| [Editor Suite](../components/editor-suite.md) / [JA](../components/エディタスイート.md) | 3D viewports, transform gizmos, outliners, and UV editor | `imkit/cg.h`, `imkit/preview.h` |
| [Workflow Components](../components/workflow-components.md) / [JA](../components/ワークフローコンポーネント.md) | Wizards, breadcrumbs, inspector cards, and side panels | `imkit/workflow.h` |
| [Toasts](../components/toasts.md) / [JA](../components/トースト.md) | Colored notification cards, positions, actions, timing and progress | `imkit/toast.h` |
| [Charts](../components/charts.md) / [JA](../components/チャート.md) | Donut, bar, gauge and sparkline charts with a colour-blind-safe palette | `imkit/charts.h` |
| [PTZ and range slider](../components/ptz.md) / [JA](../components/PTZ操作と範囲スライダー.md) | PTZ camera control, two-handle range slider, fill sliders and chevron combos | `imkit/ptz.h`, `imkit/range_slider.h` |
| [Show module](../components/show.md) / [JA](../components/ショーモジュール.md) | Live, rule, schedule, beat, script, control-surface, picture-button and LED components for media servers and show control | `imkit/show.h` |
| [Shell Components](../components/shell-components.md) / [JA](../components/シェルコンポーネント.md) | App bars, workspace headers, action bars, and drawers | `imkit/shell.h` |
| [Window Frame](../components/gallery-window-frame.md) / [JA](../components/ウィンドウフレーム.md) | Custom title bars, snap layouts, and OS window adapters | `imkit/window_frame.h` |

### 5. Reference

| Document (EN / JA) | Audience & Focus | Headers / Source |
|---|---|---|
| [Public API Coverage](api-coverage.md) / [JA](公開API一覧.md) | Full table of wrapped Dear ImGui and ImKit public functions | `imkit/imkit.h` |
| [Editor API](editor-api.md) / [JA](エディタAPI.md) | Editor Suite public types, signatures, and provider contracts | `imkit/editor_core.h` |
| [Widget Inventory](widget-inventory.md) / [JA](ウィジェット一覧.md) | Component inventory and design audit decision logs | All modules |
| [Documentation Catalog](documentation-catalog.md) / [JA](文書カタログ.md) | This document (comprehensive documentation index) | - |
| [Validation](validation.md) / [JA](検証記録.md) | Platform, CI, and GPU smoke test verification records | Test suite |
| [4.3 additions](v4.3-api.md) / [JA](4.3追加API.md) | Form and card components, surface and slider looks, timeline display options | `imkit/components.h`, `imkit/theme.h`, `imkit/part_style.h`, `imkit/video.h`, `imkit/workflow.h` |
| [4.2 additions](v4.2-api.md) / [JA](4.2追加API.md) | Four-layer customisation, 22 parts, OKLCH zones, glow frames, external control, curves and `imkit::motion` | `imkit/part_style.h`, `imkit/theme.h`, `imkit/decor.h`, `imkit/shell.h`, `imkit/transfer_curve.h`, `imkit/motion.h` |
| [4.1 additions](v4.1-api.md) / [JA](4.1追加API.md) | Tile map, layout tokens, sprites, progress thumbs, PTZ capabilities and the node editor look | `imkit/show/led.h`, `imkit/theme.h`, `imkit/decor.h`, `imkit/ptz.h`, `imkit/node_editor.h` |
| [4.0 additions](v4.0-api.md) / [JA](4.0追加API.md) | Brand themes, skins, charts, PTZ, range sliders and the show module | `imkit/theme.h`, `imkit/charts.h` |
| [Migration to 4.x](migration-v4.md) / [JA](v4移行ガイド.md) | Rebuild, changed default tokens, 4.3/4.2/4.1 notes and deprecated spellings | - |
| [Migration v3](migration-v3.md) / [JA](v3移行ガイド.md) | Step-by-step upgrade guide from v2 | - |
| [Troubleshooting](troubleshooting.md) / [JA](トラブルシューティング.md) | Solutions for common build issues and rendering anomalies | - |

## Images and diagrams

| Location | Content |
|---|---|
| `docs/images/` | Captures of the native Gallery and the Node Editor companion only |
| `docs/diagrams/` | Drawn diagrams (ownership and module map), one SVG per language |

## Archive and historical notes

Historical design proposals and audit notes are preserved in `docs/archive/`. They represent rationale from past milestones rather than active public API promises.
