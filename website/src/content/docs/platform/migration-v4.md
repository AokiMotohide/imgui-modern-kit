---
title: "v3からの移行"
description: "3.3の見た目を保つには、テーマを作ったあとで旧い値を代入します。ResolveTheme は密度からmetricsを計算し直すので、metricsは最後に代入してください。"
---

**対象:** ImKit 3.xをリンクしているすべてのアプリです。ソースの修正は少なく済みます。ただし、再ビルドは必須で、旧い値を自分で指定しない限り、既定の見た目が変わります。

## 4つの手順

| 手順 | すること | 理由 |
| --- | --- | --- |
| 1 | アプリと、リンクする**すべての**ImKit静的ライブラリを、現在の4.xのヘッダーで再ビルドする。`find_package(imkit 4.3 CONFIG REQUIRED)` を使う。 | 公開構造体がいくつか拡張されたため。3.xのオブジェクトと4.xの構造体を混ぜると、配置の違いで誤読する。Dear ImGuiのrevisionは変わらない。 |
| 2 | 新しい既定値で、アプリを一度見る。そのまま使うか、下の表で旧い値に戻す。 | 角丸、影、動き、コントロールの高さが変わったため。 |
| 3 | コンパイラの警告が出たら、非推奨の綴りを置き換える。 | 4.0でもコンパイルできるが、`[[deprecated]]` が付いたため。 |
| 4 | `imkit::Combo`、`BeginCombo`、`RadioButton`、`Slider*` 系を呼んでいるなら、動作を確かめ直す。 | `ImGui::` への転送ではなく、ImKitのラッパーになったため。 |

## 既定のトークンの変更

| トークン | 3.3.0 | 4.0.0 |
| --- | --- | --- |
| `Radius` 小・コントロール・オーバーレイ | 2 / 4 / 6 | 4 / 8 / 12 |
| `Elevation` raised / overlay | 2 / 5 | 4 / 14（`offset`と`hard`を追加） |
| `Opacity::disabled` | 1 | 0.55 |
| `Metrics::controlHeight`（Comfortable） | 28 | 30 |
| `Metrics::horizontalPadding`（Comfortable） | 10 | 12 |
| `Motion` コントロール・オーバーレイの秒数 | 0.06 / 0.10 | 0.14 / 0.20 |

3.3の見た目を保つには、テーマを作ったあとで旧い値を代入します。`ResolveTheme` は密度からmetricsを計算し直すので、metricsは最後に代入してください。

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

色つきのプリセット（Graphite、Midnight、Ocean、Forest、Violet、Warm Sand、Rose、Solar）は、4つのブランド色から作る方式に変わりました。そのため、導かれる色は3.xと少し違います。Precision LightとPrecision Darkは、従来のパレットのままです。

## 非推奨になった綴り

| 非推奨 | 置き換え |
| --- | --- |
| `StatusBadge(text, kind, const Theme*)` | `StatusBadge(text, kind, ComponentOptions{&theme})` |
| `NotificationCard(n, now, const Theme*)` | `NotificationCard(n, now, ComponentOptions{&theme})` |
| `ValidationMessage(message, invalid, const Theme*)` | `ValidationMessage(message, invalid, ComponentOptions{&theme})` |
| `EmptyState(message)` | `EmptyState(id, StateView, options)` |
| `Progress(id, fraction, label)` | `Progress(id, ProgressView, ProgressPresentation, ...)` または `ProgressTrack` |
| `ToastRegion(span<Notification>)` | `ToastViewport` |

移行の間は、`IMKIT_DEPRECATED(message)` を空に定義すると、警告を消せます。

## そのほかの動作の変更

- `SemanticRole` に `Slider` と `Meter` が加わりました。`RangeSlider` は、支援技術に `Group` ではなく `Slider` ノードを公開します。
- シェブロン付きのコンボは、項目を編集済みとして記録しません。これまでどおり、戻り値を使ってください。
- `PtzState` の公開フィールドは `speed` だけです。
- `IMKIT_VERSION` は `4.0.0` を返します。3.1〜3.3では `3.0.0` のままでした。

## 確かめ方

- オブジェクトとヘッダーの版の不一致が出ず、`find_package(imkit 4.1)` が解決する。
- `imkit_gallery` の **Before / After** を、自分のアプリの画面と並べて見比べる。
- 自分のテストを非推奨警告つきで実行し、警告を1つずつ修正に変える。

## 4.0から4.1へ

4.1では、公開構造体にメンバーが加わり、ノードエディタの既定の見た目が変わります。ほかの既定値は変わりません。コントロールの寸法、色、動き、Showモジュールは4.0と同じに描かれ、新しいフィールドの既定値は、従来の動作のままです。

| 手順 | すること | 理由 |
| --- | --- | --- |
| 1 | アプリと、リンクする**すべての**ImKitスタティックライブラリを、4.1のヘッダーで再ビルドします。`find_package(imkit 4.1 CONFIG REQUIRED)` を指定してください。 | `Theme`、`ThemeScope`、`Metrics`、`PtzView`、`ProgressTrackView`、ノードエディタの構造体は、末尾にメンバーが加わりました。4.0でビルドしたオブジェクトと4.1の構造体を混ぜると、配置が合いません。`4.0` を指定した要求は、4.1にはマッチしなくなります。 |
| 2 | ノードエディタを使っているなら、一度見た目を確かめます。新しい見た目を使うか、下の値で元に戻します。 | 既定の見た目が変わりました。 |

ノードエディタの既定値の変更:

| 4.1の既定 | 4.0に戻すには |
| --- | --- |
| 配線は出力ソケットの型の色。型の色がなければアクセント | `style.linkColor = LinkColorSource::Accent` |
| 時間も進捗もない `Idle` のノードでは、ステータス行を隠す | `style.status = StatusDisplay::Always` |
| `NodeKind::Reroute` は16単位のノットで、2つのソケットを中心に置く | なし |
| 未接続の必須入力に印を付ける | なし |
| 配線のラベルはピルの中に描き、リサイズのつまみはズームに合わせて大きさが変わる | なし |

全体の一覧は、[変更履歴](https://github.com/AokiMotohide/imgui-modern-kit/blob/main/CHANGELOG.md)と[4.1追加API](../../api/v4-1/)にあります。

## 4.1から4.2へ

4.2では、22種類の基本部品を連続曲率の滑らかな角丸（`PartStyle`・4層カスタマイズ基盤）で刷新し、OKLCHの面の役割とウィンドウ役割色、`DrawGlowFrame`、`ExternalControlIndicator`、`StepBand`、`TransferCurveEditor`、タイムラインのコマ表示（Filmstrip）、Dear ImGui 非依存の `imkit::motion` ターゲットを追加しました。2件の互換性のない変更を含み、公開構造体の末尾にメンバーが増えているため、アプリとリンクするすべてのImKitライブラリを4.2のヘッダーで再ビルドしてください。

| 手順 | すること | 理由 |
| --- | --- | --- |
| 1 | アプリと、リンクする**すべての**ImKitライブラリを、4.2のヘッダーで再ビルドします。`find_package(imkit 4.2 CONFIG REQUIRED)` を指定してください。 | `Theme`、`SurfaceZoneColors`、`Metrics`、`ToastView`、`TimelineOptions`、基本部品ヘッダーが拡張され、`imkit::motion` ターゲットが加わったためです。`4.1` の要求ではマッチしません。 |
| 2 | `DrawPlateMark` を直接呼んでいる箇所を更新します。 | `bool blocked` 引数が `PlateMarkDecor`（前提不足の点と3段階の `PlateGrowth`）に置き換わりました。 |
| 3 | `CornerStyle::Pill` とテーマテキストの `corner = pill` を `Round` に置き換えます。 | カプセル形のボタンは札と紛らわしくラベル幅も狭まるため削除しました。`Round` を使ってください。 |
| 4 | 新しい滑らかな角のまま使うか、4.1形状が必要なら `ThemePreset::Classic` を選びます。 | 22部品すべてが滑らかな角で描画されますが、`Classic` プリセットで4.1と同じDear ImGuiの形状に戻せます。 |

新しいヘッダー、4層カスタマイズ基盤（`imkit/part_style.h`）、所有の分担は[4.2追加API](../../api/v4-2/)を参照してください。

## 4.2から4.3へ

4.3では、入力欄とカードの部品を追加し、フラットな表面と `Track` 形のスライダーを既定にしました。ノードエディタの既定の一部を変え、タイムラインに表示の選択肢を加えています。公開構造体が大きくなったため、アプリとリンクするすべてのImKitライブラリを4.3のヘッダーで再ビルドしてください。

| 手順 | すること | 理由 |
| --- | --- | --- |
| 1 | アプリと、リンクする**すべての**ImKitライブラリを、4.3のヘッダーで再ビルドします。`find_package(imkit 4.3 CONFIG REQUIRED)` を指定してください。 | `Theme`、`ComponentOptions`、`SliderStyle`、`TimelineOptions`、`TimelineLabels`、`HierarchyRowView` が拡張されました。`4.2` の要求ではマッチしません。 |
| 2 | `TimelineOptions`、`TimelineLabels`、`Theme` を順番指定の集成体初期化で作っている箇所は、指示付き初期化かメンバーへの代入に直します。 | 新しいメンバーが途中に入ったため、順番指定の値は別のメンバーに入ります。 |
| 3 | `Segmented` の直後でアイテムを調べている箇所を確認します。 | 部品全体が1つのアイテムになりました。`GetItemRectMin/Max` と `IsItemHovered` は、最後の区切りではなく部品全体を指します。 |
| 4 | アプリの画面を一度確認します。新しい既定を使うか、次の値へ戻します。 | 既定の見た目が変わりました。 |

### 表面、スライダー、文字

| 4.3の既定 | 以前の値にする設定 |
| --- | --- |
| `Theme::surfaceStyle` は `Flat`。ボタンは押し込まれません | `theme.surfaceStyle = imkit::SurfaceStyle::Tactile;`（下の注意を参照） |
| `Theme::sliderLook` は `Track` で、値は欄の中に出ます | 4.2と同じ値はありません（下の注意を参照） |
| スライダーのレールの高さは6 | `theme.partOverrides.SetVar(imkit::Part::Slider, imkit::PartVar::TrackHeight, 4.f);` |
| `typography.heading` は16 | `theme.typography.heading = 15.f;` のあと `imkit::ResolveTheme(theme);` |
| `ActionButtonMinimumWidth()` は文字の高さの3倍 | ボタンの大きさに `ImVec2(ImGui::GetFontSize() * 4.f, 0)` を渡します |

```cpp
auto theme = imkit::MakeTheme(imkit::ThemePreset::PrecisionDark);
theme.typography.heading = 15.f;
imkit::ResolveTheme(theme);
theme.surfaceStyle = imkit::SurfaceStyle::Tactile;
theme.partOverrides.SetVar(imkit::Part::Slider, imkit::PartVar::TrackHeight, 4.f);
imkit::ApplyTheme(theme, 1.0f);
```

これらを設定しても、4.2の見た目には完全には戻りません。

- `Tactile` は1pxの押し込みを戻しますが、4.2になかったグラデーションと影も描きます。`Flat` には、4.2がボタンに引いていた上端の光の線がありません。
- 4.2のスライダーは、レールの横に値を文字で出していました。`Track` は値を欄に入れ、`Fill` は枠の中に出します。
- 小さいボタンは高くなり、チェックとラジオの縁は濃くなりました。ホバーと押下の色の作り方が変わり、ドラッグ入力の矢印はホバー中と操作中だけ出ます。
- `DrawFocusRing` は淡い光を描くようになり、引数 `gap` を使いません。

### ノードエディタ

| 4.3の既定 | 4.2へ戻す設定 |
| --- | --- |
| 見出しは色を混ぜる塗り（割合0.18） | `theme.node.headerFill = imkit::NodeHeaderFill::Strip; theme.node.headerTint = .16f;` |
| ソケットの台座は2.2 | `theme.node.pinSeat = 0.f;` |
| 接続された配線を強調 | `theme.node.highlightLinks = false;` |
| 未接続のソケットは輪郭だけ | `theme.node.hollowPins = false;` |

`MakeNodeStyle(theme)` より前に設定します。`NodeStyle` を自分で組み立てる場合は、`headerFill`、`headerTint`、`pinSeat`、`highlightConnectedLinks`、`hollowUnconnectedPins` を直接設定します。ピンの行の小数値は `Fill` 形のスライダーになり、長いノード名とピン名は末尾が `...` になります。

新しい呼び出しは[4.3追加API](../../api/v4-3/)にあります。
