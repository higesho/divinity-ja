# ディヴィニティ：ドラゴン・コマンダー 日本語化パッチのソース

Steam 版 Divinity: Dragon Commander の日本語化パッチ（`dinput8.dll`）のソースです。

- `main.c` dinput8.dll の代わりとして読み込まれ、本物の dinput8.dll へ処理を渡す。ゲームのファイルを開く関数（`CreateFileW`、MSVCR90 の `_wfopen` など）を差し替え、英語の文章・フォント・設定・地図の文字のファイルを、日本語のものへ振り向ける
- `text.c` ゲームの `english.xml` と `DragonCommander_JP\text_ja.txt`（contentuid と訳文）を合わせて、`%LOCALAPPDATA%\DragonCommanderJP\english.xml` を作る。初回だけムービーの字幕をオンにした `config.lsx` も作る
- `country.c` 戦略マップの国名・海の名前（Text3D の .lsb に英語のまま入っている）を日本語に置き換え、地図用のビットマップフォント（.fnt と .tga）に日本語の字形を足したものを作る
- `video.c` ムービー用の予備（いまは何もしない。字幕はゲーム自身の字幕表示を使う）
- `dcjp.h`、`dcjp.rc` 共通の宣言とバージョン情報
- `build.sh` MSYS2 の mingw32（gcc、windres）で `dinput8.dll` を作る

訳文（`text_ja.txt`）、地図用の字形（`country_glyphs.tga`、BIZ UDPゴシックから作成）、フォント、原作のゲームファイルは入っていません。訳文と字形は配布 zip に入っています。
