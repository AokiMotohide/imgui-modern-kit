---
title: "タイムライン編集"
description: "imkit::videoのタイムラインは、トラックとクリップを表示し、編集をイベントとして報告します。任意のTimelineEditingProviderを実装すると、クリップごとに独立したフェード、カットのトランジション、矩形選択、トラック間の検証つきの移動が使えます。"
---

`imkit::video`のタイムラインは、トラックとクリップを表示し、編集をイベントとして報告します。任意の`TimelineEditingProvider`を実装すると、クリップごとに独立したフェード、カットのトランジション、矩形選択、トラック間の検証つきの移動が使えます。プロバイダーがないときは、従来のトランジションの操作が残ります。プロバイダー、借用したビュー、クリップボード、Undoの履歴は、アプリが持ちます。

![Galleryのタイムライン。複数のトラックのクリップを、トリム、移動、分割で編集する](/imgui-modern-kit/docs-images/v4-timeline-poster.png)

[操作GIFを開く](https://raw.githubusercontent.com/AokiMotohide/imgui-modern-kit/main/docs/images/v4-timeline.gif)

## 入力

| 対象 | 操作 | 結果 |
| --- | --- | --- |
| フェード | クリップの上側のハンドルをドラッグ。長さ0からでもよい | フェードを作成または変更します。ハンドルを右クリックすると、長さの設定、Linear、Ease in、Ease outの選択、削除ができます |
| トランジション | `TransitionShelf`から、隣り合うカットへ、DissolveまたはCrossfadeをドラッグ | 挿入します。帯をドラッグして大きさを変え、コンテキストメニューで長さの設定や削除をします。Dissolveはビデオ用、Crossfadeはオーディオ用です。ビデオでは、Dip to black（`TransitionKind::Fade`）も選べます。最初の1秒の長さと、その後の編集は、プロバイダーが返す素材の余白の範囲に収まります |
| クリップの選択 | 何もない場所をドラッグ | 触れたクリップを選択します。Shiftで追加し、Ctrlで切り替えます |
| クリップの移動 | 選択したクリップをドラッグ | 選択を保ち、すべてのメンバーを同じトラックの差で動かします。移動先のコールバックが各メンバーを対応づけ、`canMove`が全体を検証します |
| トラックの選択 | トラック名をクリック | 行を選択します。Shiftで追加し、Ctrlで切り替えます |
| トラックの並べ替え | 選択した名前を、別の名前へドラッグ | 選択した行を、元の順序のまま、その前に挿入します。名前の上半分は行の前に、下半分は行の後ろに挿入します。`trackAfter`コールバックがあれば、最後の行の下半分は、末尾に追加します |
| トラックのメニュー | Tracksメニュー | トラックの追加、複製、削除を行います。空でないトラックの削除は、確認が出ます |
| ズーム | Ctrl + ホイール、または`+` / `-` | ポインターを中心に、キーの場合は表示の中央を中心に、ズームします |
| スクロール | ホイール、Shift + ホイール、中ボタンのドラッグ | 縦のスクロール、横のスクロール、横のパンです。操作の途中は、表示領域の端でもスクロールします |
| 表示の移動 | Fit、Fit selection、概要の範囲ハンドル | 表示範囲を、明示的に変える操作です |
| クリップボード | Edit clipsメニュー | Copy、Cut、Pasteの要求を送ります。Pasteは、再生ヘッドと有効なトラックを使い、相対的な時間とトラックの差を保ちます。InsertまたはOverwriteはアプリが実装し、合わない移動先は、まとめて拒否します |

## クリップの描き方

`TimelineOptions::clipBody`で、クリップの描き方を選びます。既定の`ClipBody::Fill`は、クリップをトラックの色で塗り、名前の下に`ClipView::thumbnail`を出します。`ClipBody::Filmstrip`は、テーマから取った暗い地に、16:9のコマを1pxの隙間で左から並べ、最後のコマはクリップの終わりで切ります。トラックの色は、上端の3pxの帯と1.5pxの枠だけに残ります。選択したクリップには、アクセント色の2pxの外枠が付きます。名前は左上の暗い札に、長さは右下の札に出ます。端のつまみと操作は`Fill`と同じです。

各コマは`ClipView::thumbnail`を繰り返します。コマごとに絵を出すときは、`TimelineProvider::thumbnailAt(user, track, clip, sourceSeconds)`を設定します。コマの中央の、クリップ内の素材時刻（`sourceIn`に、タイムライン上の位置の差と`speed`の積を足した値）を受け取ります。空のテクスチャを返すと`thumbnail`を使います。描くのは見えているコマだけで、呼び出しは1クリップ・1フレームあたり最大64回です。間のコマは、直前の絵を繰り返します。

## 表示の選択肢

| `TimelineOptions` のメンバー | 効果 |
| --- | --- |
| `showToolbar` | `false` でツールバーを隠します。`toolbar.leading`、`toolbar.trailing`、Fit selection も含みます |
| `visibleTrackControls` | トラックごとのボタンを選びます。`TrackControlBit` でマスクを作ります |
| `showWaveformOptions` | 設定のポップアップに、ステレオ波形とゲインを出します |
| `visibleSnapOptions` | 出す吸着の設定を選びます。ビット0はフレームグリッド、ビット1〜6はほかの吸着の種類です |
| `wheelZoomWithAlt` | Alt + ホイールと、ルーラー上のホイールでズームします |

`TimelineLabels` では、`fitSelection`、`overviewTooltip`、`stereoWaveforms`、`waveformGain` の文言も差し替えられます。Ctrl + ホイールは、トラックの上でもルーラーの上でもズームします。

## イベントの契約

| イベント | 対象とフィールド |
| --- | --- |
| `ClipFades` | 対象はクリップ。`first`と`last`は、イン、アウトの長さ（tick）。`x`と`y`は、`FadeCurve`の値 |
| `CutTransition` | 対象は左のクリップ。`parent`は右のクリップ、`first`は全体の長さ、`x`は`TransitionKind`。長さ0は、トランジションの削除 |
| `TrackEdit` | `offset`は`TrackAction`。`parent`は、その前に挿入するトラック（0なら末尾）。追加のときの`x`は`TrackKind` |
| `Clipboard` | `offset`は`ClipboardAction`、`first`は再生ヘッド、`parent`は移動先のトラック、`x`は`PlacementMode` |

カットのトランジションは、同じ、ロックされていないトラックの、隣り合うクリップに掛け、両側に十分な素材が必要です。`EvaluateFade`は、クリップ内のフェードのゲインを計算します。メディアのデコードや効果の適用はしません。

タイムラインは、描画と報告だけを行います。合成、メディアのデコード、保存、Undo/Redoは、アプリが担当します。

公開構造体には、末尾にフィールドが加わります。以前にコンパイルした構造体とのバイナリ互換性は、保証しないので、利用側をすべて再ビルドしてください。既存のenumの値と関数のシグネチャの意味は変わらず、バックエンドとDear ImGuiのバージョンも変わりません。

## 検証

Galleryの「Video」画面で、手で編集を試せます。`--verify-timeline-ui`は、公開IOを通して、ネイティブのOpenGLの確認を行います。フェードの作成、プレビューと確定、Undo、複数トラックの選択、追加と並べ替えが対象です。10万クリップの場合も、見えている行とクリップの問い合わせは、小さく保たれます（確認した1フレームあたり、64行未満、1,000クリップ未満）。

これらの確認では、ネイティブのOSとIMEの動作、実際のメディア処理、ほかのアプリへの統合は、確かめていません。実施した内容と、していない内容は、[検証記録](https://github.com/AokiMotohide/imgui-modern-kit/blob/main/docs/reference/検証記録.md)にあります。
