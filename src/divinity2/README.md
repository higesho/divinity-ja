# ディヴィニティII ディベロッパーズカット 日本語化パッチのソース

Steam 版 Divinity II: Developer's Cut の日本語化パッチ（`dinput8.dll`）のソースです。

- `main.c` dinput8.dll の代わりとして読み込まれ、本物の dinput8.dll へ処理を渡す。ゲームが `DKS_Patch.dv2` を開くときに、日本語のデータへ差し替える
- `archive.c` ゲームのデータと、DLL に埋め込んだ日本語の文章から、`%TEMP%\Divinity2JP\DKS_Patch.dv2` を作る
- `moviesub.c` ムービー（WMV）の字幕。ゲームの動画再生（DirectShow の自前レンダラー `CTextureRenderer` と `WMVVideoPlayer`）の仮想関数表を RTTI の名前から探して差し替え、コマを渡される直前に字幕を描き込む
- `d2jp.h`、`d2jp.rc` 共通の宣言とバージョン情報
- `build.sh` MSYS2 の mingw32（gcc、windres、zlib）で `dinput8.dll` を作る

日本語の文章のデータ（`jpdata.bin`）、ムービー字幕の表（`moviesub_data.h`）と字幕用フォント（`subfont.ttf`、BIZ UDPゴシックの必要な文字だけ）、原作のゲームファイルは入っていません。
