# IPA-RS-InchikiBox

Linux上でWindows PE32+の一部を実行するMITライセンスの実験です。AMD64とAArch64の命令を自作のインタープリターで実行し、Windowsの入出力要求を別プロセスで仲介します。 起動には Linux の close_range、prctl、seccomp フィルタが必要です。[起動時の保護](docs/design.md#linux-の起動時に引き継ぐ資源)

**現在の実行対象はこのリポジトリの無害な試験PEだけです。** 顧客アプリや不明なバイナリを投入しないでください。対象は[日本語版 Windows 11 26H2、26300.10253](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) です。GUI では [重なる 2 つの窓](docs/remote.md#重なる窓で文机を操作する)で日本語メモを編集できます。対象ビルドとの一致と顧客隔離は未検証です。

[実測と合否](docs/results.md) · [設計・一次資料](docs/design.md) · [依存と配布](docs/licenses.md) · [OCIとKubernetes](docs/deploy.md) · [ブラウザーから操作](docs/remote.md) · [Windows 標準のリモート デスクトップ接続](docs/rdp.md)

[最初の要求全体と残項目](docs/goal.md) に、CPU 実行から実機隔離、RDP、ドライバーまでの実装・再現手順・未検証項目をまとめています。

**RDP の試験**　[配布物](docs/rdp.md#配布物から開始) は `tools/rdp-start new` で文書一覧、[`tools/rdp-start new desk`](docs/remote.md#アプリ一覧から起動する) でメモ帳・電卓・カレンダー、[`new calendar`、`new diary`、`new sticky`、`new tray`、`new stamp`、`new courier`](docs/rdp.md#起動するアプリを選ぶ) で予定表、[日別メモ](docs/remote.md#予定表と日別メモ)、付箋、仕分け箱、絵工房、回覧板を起動できます。ソース版は Linux で `tools/host && tools/rdp-node fetch && tools/rdp-client && tools/rdp-notes new desk` を実行し、[SSH 転送と証明書の確認](docs/rdp.md) を行います。Windows では標準の「リモート デスクトップ接続」で `InchikiBox.rdp` を開きます。[Windows 側から起動](docs/rdp.md#windows-から-linux-のアプリも起動する) すると、Linux でのアプリの開始、SSH 転送と標準クライアントの起動をまとめて行えます。接続コードは起動した端末に表示します。1024 × 432 の操作欄で窓と日本語入力を切り替えられます。広い画面で 13 行の日本語メモを編集する場合は `.\Start-InchikiBox.ps1 -Login $Login -Kit $Kit -Desktop desk720` で `InchikiBox-768.rdp`（1024 × 768）を開きます。標準クライアントでの操作画面到達は未確認です。[クライアント別の確認範囲](docs/results.md#rdp) を参照してください。

[InchikiBox 内への Tailscale 導入状況](docs/tailscale.md) · `--system-services` で自作の Windows サービス 5 件を起動し、小さな自作 MSI を仮想ディスクと読み取り専用媒体の両方から導入できます。`--msi-media` で公式 Tailscale MSI の製品・ファイル・サービス情報を照会できます。`--check-msi-media` では埋め込み CAB を最後まで検査します。私有の保存領域へ公式 x64 版 8 ファイルと ARM64 版 9 ファイルを展開し、再起動後に両 ISA から読み取りました。`--query-msi-media` では公式 MSI の既存製品検索、プロパティ設定、OS 版の検索を順番に処理し、337 番の DLL 呼び出しで停止します。自作 MSI では、[事前に許可した複数の DLL](docs/design.md#複数の即時実行-dll-と大きなモジュール) が CPU を照会し、結果を導入条件に渡します。公式版の導入、サービス起動、端末登録は未達です。

[通信モニター](docs/remote.md#通信モニター) は x64 版と ARM64 版のウィンドウを同時に開き、仮想ループバック上で IPv4・IPv6 の試験データをやり取りします。試験用 RDP 配布物では `tools/rdp-start new traffic` で起動できます。

## 最短の再現手順

リポジトリのルートで `source tools/workspace-env` を実行すると、このシェルの一時ファイルとビルド用キャッシュを `build/tmp` と `build/cache` に置けます。テスト用の作業場所を指定する設定です。ゲストの隔離は別に検査します。

Ubuntu 24.04のx86-64またはAArch64を使います。ビルド機には同ディストリビューションの `clang-18`、`lld-18`、`llvm-18` と関連ライブラリの版 `1:18.1.3-1ubuntu1` が必要です。Git、Bash、GNUの基本コマンドも使用します。変更前に[依存台帳](docs/licenses.md)を確認してください。rootや特権コンテナは不要です。

```bash
export PATH=/usr/lib/llvm-18/bin:$PATH
source tools/workspace-env
tools/check
```

[API セットと時刻の照合](docs/design.md#api-セット経由のインポート) だけを実行する場合は `tools/host && tests/native-entrypoints --contracts`。既存の 20 本の PE を使い、両 ISA でモジュールの別名、ファイル操作、東京の日付変更と夏時間の境界を比較します。

一時ファイルとキャッシュは作業ツリーの `build/tmp`、`build/cache` を使います。`tools/check` 自体も [同じ設定](tools/workspace-env) を読み込みます。個別に試験を実行するときも、リポジトリのルートで `source tools/workspace-env` を先に実行してください。

このコマンドはソース、ライセンスとELF、命令とハンドルの単体試験、両ゲスト、破損データ、IPC、DLL、並行利用、OCI生成を検査します。ネットワーク接続は不要です。CLI単体なら以下で再現できます。正常でもゲストの終了値が非ゼロになるため、シェルの `errexit` に注意してください。

```bash
tools/host
(cd tests/pe && sha256sum -c SHA256SUMS)
rc=0
printf ABC | build/inchiki tests/pe/aarch64-Oz.exe || rc=$?
printf '\nexit=%s\n' "$rc"    # stdout は 198、終了値も 198
rc=0
printf zzzz | build/inchiki tests/pe/x86_64-O0.exe || rc=$?
printf '\nexit=%s\n' "$rc"    # stdout は 488、終了値は 237
rc=0
build/inchiki tests/dll/aarch64/client.exe tests/dll/aarch64/math.dll || rc=$?
printf 'exit=%s\n' "$rc"      # 98
```

`build/inchiki` はこのマシン用の静的ELFへのリンクです。単独実行の引数はEXEと、必要なら明示した同じ ISA の DLL 最大 4 本です。CPU選択はPEヘッダーのMachineで行います。外部サービスへの転送やゲストの再コンパイルはありません。

`--args "引数の文字列"` を PE の前で指定すると、仮想ファイル名の後ろに Windows 用の起動引数を追加できます。複数プロセスのときは先頭の PE が受け取ります。各 PE に別々の文字列を渡すには `--process-args 番号 文字列` を使います。番号はコマンドで指定した順に 1 から始まります。[仕様と上限](docs/design.md)・[日本語の操作例](tests/postdocs)。

### 日本語メモ「文机」を左右で操作する

`--interactive` を付けると、外部入力に応じた [処理枠と 15 分の期限](docs/design.md#対話時の資源上限) を適用します。`tools/host && tools/unit && tests/sustain` で 2 つの 960 文字の文書を同時入力し、保存内容を検査できます。

[ブラウザー接続の手順](docs/remote.md) に従い、左に x64、右に ARM64 の [同じアプリ](tests/folio) を起動できます。検証だけなら `tools/host && tools/unit && tests/folio-ui` で左右を入れ替えた 2 配置を実行します。Web 接続で 48 種類の画像を照合し、終了前に保存した 2 文書を再起動後に別々の PE で開きます。次のコマンドは端末内で完結する操作例です。

```bash
source tools/workspace-env || exit 1
dir=$(mktemp -d)
build/inchiki --create-state "$dir/session.ibs"
build/seat --wide --interactive serve "$dir" build/inchiki tests/folio/{x86_64,aarch64}.exe \
    fonts/IB16.ibf --state "$dir/session.ibs" &
relay=$!
# 端末で 0:東京の予定 と入力して Enter。続いて 0@ で保存、q で切断。
build/seat --wide terminal "$dir"
build/seat --wide snapshot "$dir" >build/folio.ppm
```

上の例で両方の編集を保存して変換を確定したら、`printf '0!\n1!\n' | build/seat --wide terminal "$dir" >/dev/null` の後に `wait "$relay"` で終了します。SSH 転送する場合は `terminal` の代わりに `build/seat --wide web "$dir" 8841` を使います。同一 OS アカウントを共有する顧客同士の隔離は未検証です。試験中は専用のアカウントと無害なデータだけを使ってください。

Ctrl+S で保存し、Shift+矢印で選択する場合は、上の `tests/folio` の部分を `tests/shortcuts` に変更します。[キー操作とスクロールの試験](docs/remote.md#キーボードで選択移動保存する) は `tests/folio-ui shortcuts` で実行できます。

### 保存先に文机をインストールして使う

上と同じ画面をインストール先から起動できます。`--installed` を付けると、引数の各 PE を照合に使い、保存済みのファイルを読み込みます。2 本の PE を両方確認してから描画が始まります。試験は `tools/host && tools/unit && tests/install-folio && tests/folio-ui installed` で再現できます。

```bash
source tools/workspace-env || exit 1
dir=$(mktemp -d)
build/inchiki --create-state "$dir/session.ibs"
build/inchiki --state "$dir/session.ibs" tests/package/x86_64.exe
build/seat --wide --interactive --installed serve "$dir" build/inchiki \
    tests/folio/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/session.ibs" &
relay=$!
build/seat --wide terminal "$dir"
```

保存後は上の例と同じ手順で両方を終了します。再度使うときは `build/seat` から再開します。終了後に `build/inchiki --state "$dir/session.ibs" --args --remove tests/package/aarch64.exe` を実行すると、両ファイルの内容が一致したときだけアプリを削除し、文書を残します。

### ファイルの選択、保存、再起動を試す

`tools/host && tests/common-dialog` で、同じ [文書アプリ](tests/fileselect/client.c) の x64 版と ARM64 版を順に起動します。日本語の「日記.txt」を保存し、上書き確認をキャンセルしてから、もう一方の ISA でファイル一覧から開きます。逆方向も実行します。`build/fileselect-check` に保存前、上書き確認、再読込などの画面が PPM で残ります。[実装範囲](docs/design.md#共通ファイルダイアログ2026-12-30) は所有者なしの単一選択です。

同じ試験の [所有者付きダイアログ](tests/ownerbox/client.c) では、編集中の日本語を残して保存確認を開きます。背後の入力欄をクリックしてから「いいえ」を押す操作と、Enter で「はい」を選ぶ操作を両 ISA で確認します。

`tools/host && tests/owned-document` で [共有メモ](tests/ownerfile/client.c) を左右に並べ、片方で「東京の予定」を打ち、保存後にもう片方で開きます。x64 と ARM64 の左右を入れ替え、両プロセスを終了した後もそれぞれの PE で保存内容を再検査します。

### タイトルバーのある予定表を操作する

[冬の予定表](docs/remote.md#冬の予定表) は 2 本の Win64 PE で 2 か月分の日付を選び、画面下に選択日数の合計を表示します。窓の移動、8 方向のサイズ変更、最大化、最小化、復元、ドラッグ中の切断を `tools/host && tools/unit && tests/almanac-ui` で検査できます。[タイトルのメニュー](docs/remote.md#タイトルから窓を操作する) を使う場合は `tests/almanac-ui menu` も実行します。

### 交換カードで手紙を送る

[交換カード](docs/remote.md#交換カード) は x64 版と ARM64 版で手紙を書き、保存、送信、読み直しができる小さな自作アプリです。窓の上の「表示」から色や重要印を選び、「送る」を押すと相手の窓にも届きます。`tests/indexcards-ui` は再起動時に両方の CPU の担当を入れ替えて、保存した 2 通を読み直します。

[ショートカット版](docs/remote.md#キーと右クリックで手紙を送る) では Ctrl+S で保存、Ctrl+R で読み直し、F5 で送信、F6 で取り込みができます。右クリック版では本文の入力欄の外を右クリックすると色と重要印を選べます。自動試験は `tests/indexcards-ui resources` と `tests/indexcards-ui popup` です。

### 4 つの窓で仕事を受け渡す

[仕事の流れ](docs/remote.md#仕事の流れ) では「受付」「準備」「確認」「完了」を別プロセスで操作します。同じ x64 版と ARM64 版を各 2 回起動し、日本語のカードを移動します。変更内容はセッション専用の HKCU に保存されます。

```bash
tools/host && tools/unit
tests/group
tests/kanban-ui
tests/kanban-tenants
tests/install-deskpack
tests/kanban-ui installed
tools/profile --kanban
tools/profile --inkpad
tools/profile --worklog
```

[4 プロセスの試験](tests/quartet/client.c) は共有メモリ、アトミック更新、イベント待機、個別の起動引数を検査します。[画面の試験](tests/kanban-ui) は 20 種類の画像と 472 バイトの保存内容を照合します。端末を切断したままの待機と、全プロセス終了後の再読込も区別します。 [性能測定](tests/profile.c) はカードを 32 回移し、移動元と移動先の画面更新が揃うまでの時間と、1・2 セッションの CPU・メモリを記録します。

[インストーラーから起動する手順](docs/remote.md#保存先から同じ-4-窓を開く) では、両命令セット用の 8 個の EXE と 2 個の DLL を同じボリュームに配置します。4 窓が同じ 2 個の EXE を共有します。アプリを削除しても保存したカードが残ることを再インストール後に検査します。[Pod の生成とローカル試験](docs/deploy.md#アプリを配置してから-4-窓を起動する) も用意しています。

### 同じセッションで 2 本の PE を実行

```bash
build/inchiki --session tests/session/x86_64-writer.exe tests/session/aarch64-reader.exe
printf '\000B\001A\000\033\001\033' |
  build/inchiki --desktop tests/gui/x86_64-interactive.exe tests/gui/aarch64-interactive.exe >build/screens.ppm
tests/desktop
```

前者は名前付きイベントで同期し、セッション内の「連絡.bin」で「日本」を渡します。後者は左画面へ B、右へ A、最後に双方に Escape を送ります。標準入力は領域番号と仮想キーの 2 バイト単位、標準出力は 320×96 の P6 画像列です。1 枚 92,174 バイト、4 枚目が両方への入力を反映した状態です。ホストのファイルやネットワークにアクセスする API はゲストに公開していません。

### セル別の実行

各Linuxマシンで `tools/host && tools/unit` の後、該当する行の2コマンドを実行します。第1引数が実行環境と違う場合は停止します。共通のPEは [tests/pe](tests/pe) から変更せずに渡します。

| Linux | AMD64 PE | ARM64 PE |
|---|---|---|
| x86-64 | `tools/cell x86_64 x86_64` | `tools/cell x86_64 aarch64` |
| AArch64 | `tools/cell aarch64 x86_64` | `tools/cell aarch64 aarch64` |

各セルで `-O0`、`-Oz`、`-O2`、`-O3` の 4 本に共通入力 13 件と生成入力 9 件ずつを渡します。別途 `tests/sum-range` は最適化した後半 2 設定について両 ISA の全入力長を試します。表示された 256 桁の seed を第 1 引数にすると同じ 512 件を再生できます。\n
TSVを標準出力に書きます。`tools/check` はこれを `build/{x86_64,aarch64}.tsv` に保存します。入力の16進列を再生する例です。

```bash
input_hex=414243
printf '%b' "$(sed 's/../\\x&/g' <<<"$input_hex")" | build/inchiki tests/pe/x86_64-Oz.exe
```

### ゲストの生成元と参照試験

- 配布用の生成担当機1台に限り、空のビルド先で `tools/guests`（新規 2 設定だけを生成する場合は `tools/guests 2 3`）、`tools/dll` と各 `tools/*-probe` を各1回実行します。ソースは [sum.c](tests/sum.c)、[DLLとクライアント](tests/dll)、[ファイル試験](tests/file) ほか各 [tests](tests) 配下です。生成先は `build/` の各サブディレクトリで、固定したSHA-256と照合します。生成済みの試験PEはGit管理下にあり、各セルの試験とCIでは再生成しません。
- 版情報用の生成順は `tools/fileversion-probe`、`tools/versionbounds-probe`、`tools/versionedge-probe`、`tools/versionbytes-probe` です。後の 3 本は最初のビルドの `.res` を再利用します。OS の版は `tools/osversion-probe` で ISA ごとに同じオブジェクトから宣言の有無を変えた 2 構成を作ります。続けて `tools/vercheck-probe`、`tools/vermasks-probe`、`tools/verorder-probe`、`tools/vercondition-probe`、`tools/verlayout-probe` でサイズと比較条件を調べます。検査は `tests/versions` と `tests/native-entrypoints` です。
- `-ffreestanding -nostdinc`、`/nodefaultlib`、明示したエントリ、タイムスタンプ0を使用。自作の [定義ファイル](tests/kernel32.def) からリンク専用のインポートライブラリを一時生成します。Windows SDK、CRT、純正DLLのコピーは不要です。
- 正規の比較専用Windowsで、対応CPU上のPowerShell 7から `./tests/reference.ps1` を実行します。使い捨て環境でのプログラム別遮断規則の作成権限が必要です。設定に失敗したら停止し、作成した規則だけを後処理で削除します。版・UI・カルチャ・システムロケールが違うと中断します。GitHub Actions では push 時に分離した 2 ジョブで `-SmokeOnly` を明示します。これは対象外の版での補助確認です。
- 外部接続を使うのはソース取得や完了済みログの収集などの管理作業です。例として `tools/ci-log 52214545528 | tools/compare --archived build/report` で共通入力の結果を照合できます。ログの保持期間後も [保存済みTSV](docs/results.md) で確認できます。

### 端末から操作し、いったん切断する

Linux の管理者が制御している同じ UID のテスト端末 2 個を使います。最初の端末で表示の仲介プロセスを起動し、表示されたディレクトリ名を控えます。

```bash
source tools/workspace-env || exit 1
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/seat serve "$dir" build/inchiki tests/gui/x86_64-interactive.exe tests/gui/aarch64-interactive.exe
rmdir "$dir"
```

もう 1 個の端末で同じリポジトリから `build/seat terminal "$dir"` を実行します。既存の認証済み遠隔端末からもこのコマンドを使えます。UTF-8 と 24 ビットカラーに対応した端末が必要です。

- 各入力に続けて Enter を押します。`0B` で左、`1B` で右のオレンジ色の帯が消え、`0A` と `1A` で再表示します。
- `q` で切断し、同じコマンドで再接続できます。`0!` と `1!` でそれぞれ終了します。
- 切断中の画像を取得するには `build/seat snapshot "$dir" >build/latest.ppm` を使います。`build/seat attach "$dir"` は 2 バイトのキー入力、4 バイトのマウス入力と P6 出力用です。

制御ソケットは Linux のローカル用です。接続は同時に 1 個まで。異なる顧客の認証、資源分離、遠隔プロトコルの暗号化は提供しません。ネットワークへ直接公開しないでください。

[クリップボード試験](tests/clip) は `tests/shared` で両方向を確認できます。Windows では試験用のデスクトップの**クリップボードを消去**します。使い捨ての比較機に限り、`./tests/reference.ps1 -DisposableClipboard` を使ってください。通常の参照試験はクリップボードを変更しません。

`tools/host && tests/clipboard-formats` で形式登録、所有権、列挙、文字変換、バイナリの置換を検査します。`build/inchiki --session tests/clipwrite/x86_64.exe tests/clipview/aarch64.exe` で、日本語と独自の文書形式を同一セッション内で往復できます。Linux や接続元端末のクリップボードには出ません。

### 日本語のキーボード

`tools/host && tests/key-input && tests/caret-screen` で、x64 と ARM64 の両 PE からキー変換と編集欄の入力位置を確認できます。`build/inchiki --keyboard 106 tests/keypairs/aarch64.exe` は日本語 106 キーの数字と記号を調べます。省略時の配置は 101 キーです。どちらも入力言語は日本語です。設定は起動したセッション内だけで有効です。

### 日本語の描画

```bash
tools/host
tests/render
build/inchiki --font fonts/IB16.ibf --desktop tests/text/x86_64.exe tests/text/aarch64.exe |
    tail -c 92174 >build/japanese.ppm
```

[IB16](fonts/IB16.ibf) は SIL OFL 1.1 の派生フォントです。配布時は [原文](fonts/OFL.txt) を保持してください。Windows のフォントを用意する必要はありません。

### 日本語のメモを 2 つの PE で編集する

```bash
tools/host
tests/notepad
```

`build/editor-check/x86_64-file.ppm` に左の x64 版で「日本語」を保存し、右の ARM64 版で読み込んだ画面が残ります。`x86_64-reverse.ppm` は右から左へクリップボードで「東京」を渡した画面です。`aarch64-*.ppm` では左右の CPU を入れ替えています。かな入力、変換、確定と取り消しに対応します。[変換辞書の範囲](docs/design.md#日本語入力とメモの試験) は限定的です。

手で編集する場合は先の `serve` を次のコマンドに替え、もう一方の端末から `build/seat terminal "$dir"` で接続します。

```bash
build/seat serve "$dir" build/inchiki tests/editor/{x86_64,aarch64}.exe fonts/IB16.ibf
```

各行を Enter で送ります。行頭の `0` は左、`1` は右です。`l` または `r` だけを送ると片側を等倍表示します。160 列 × 50 行以上推奨です。`b` で全体に戻します。

| 入力 | 操作 |
|---|---|
| `0:日本語` | 手元で確定した文字を左へ送信。1 行 16 文字まで。英字の大小と記号も維持 |
| `0nihongo /` | 左でローマ字を入力し、空白で「日本語」に変換、`/` で確定 |
| `0@` → `1#` | 左で保存し、保存表示を確認してから右で読込 |
| `1*toukyou /$` → `0%` | 右を消去し、「東京」を入力して複写、左で貼付 |
| `0katakana&` → `0^` | カタカナに変換して、ひらがなに戻す |
| `0<` または `0!` | 左で1文字削除、または変換を取り消す。未変換の文字がなければ `!` は終了 |
| `q` | 変換中でも切断でき、接続し直して確定できる |

### 終了後にファイルを読み戻す

```bash
source tools/workspace-env || exit 1
dir=$(mktemp -d)
build/inchiki --create-state "$dir/session.ibs"
build/seat serve "$dir" build/inchiki tests/editor/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/session.ibs"
```

最初の起動で左に `0nihongo /@` を送り、保存表示を確認したら両方を閉じます。同じ `serve` 行だけを再実行し、接続し直して `1#` で読み戻せます。`--state` 省略時は終了とともにファイルも消えます。保存先は管理者が所有する専用ディレクトリに置いてください。形式、上限と未対応の保護は[設計書](docs/design.md#明示的なセッション保存先)に記載しています。自動試験は `tests/persistence` と `tests/reconnect` です。

### ユーザー設定の受け渡し

`tests/settings` は HKCU に保存した「東京」と名前なしの DWORD を別 PE から読み、アクセス拒否、削除、再起動後の状態を確認します。`build/inchiki --session tests/registry/{x86_64-writer,aarch64-reader}.exe` で1組を実行できます。

Windows の比較は、破棄できるプロファイルに限り `./tests/reference.ps1 -DisposableRegistry` を使います。`HKCU\Software\InchikiBox-F64A19D5` とその「設定」サブキーを書き換えるため、既存キーがある場合は参照試験を開始しません。

### スレッドの動作確認

`build/inchiki --session tests/threads/{x86_64,aarch64}.exe` で、両 PE が各 2 個のスレッドを作りイベントで同期します。共有カウンターが 1,026 になり、TLS、スレッド ID、終了コード、最終エラーの検査を通過すると終了コードが 0 になります。各プロセス内では順番に命令を実行します。

### 日本語の候補を選択する

`tests/folio-ui choices` は [候補表示版の文机](docs/remote.md#文節ごとに変換候補を選ぶ) を起動し、日本語の文節を変換、選択、保存して再起動後に読み直します。手動で試す場合は `build/inchiki --font fonts/IB16.ibf --workspace tests/choices/{x86_64,aarch64}.exe` が直接の PPM 出力です。ブラウザーで操作するにはリンク先の `seat` 手順を使います。

### x64 と ARM64 の間で短文を送る

`tests/folio-ui postcard` で [ことづて](docs/remote.md#ことづてで日本語の短文をやりとりする) を両方の順で起動し、孫の入力欄での日本語変換、切断中の押下取消、送信、返信、受信履歴を検査します。保存と再読込みは文机で試せます。

### 仮想サービスを操作する

`tools/host && tests/service-pause` は自作サービスを一時停止し、再開後にもう一度一時停止して終了します。制御側プロセスが遷移中の状態とプロセス ID を照会し、同居する別サービスの応答も確認します。仮想レジストリに「東京」「大阪」と書き込み、設定変更の通知の前後でサービスが保持する値も比較します。

`tools/host && tests/service-arguments` で、単独プロセスと共用プロセスへの起動引数を検査します。登録名のほかに最大 16 個、終端を含む UTF-16 で合計 2,048 バイトまでです。空文字も 1 個として数えます。

`tools/host && tests/install-start --arguments` は自作 MSI の `ServiceControl` から自作サービスを起動します。サービスが日本語を含む 3 引数を順に検査し、次の起動で登録名だけを受け取ることを確認します。対象は [固定したサービス PE と MSI](tests/msiargs) です。

`tools/host && tests/install-requirements --service-command` は自作 MSI の `ServiceInstall` で保存した引数を調べます。サービスは起動のたびに `--approve-service-args '--label "日本 Offline"'` で承認した文字列を受け取ります。起動時だけ渡る引数との区別、再起動後の日本語の照会、承認が異なる場合に保存内容が変わらないことも検査します。

RDP 配布物で `tools/rdp-start new panel` を選ぶと x64 サービスと ARM64 の操作画面、`tools/rdp-start new panelarm` を選ぶとその逆を起動します。Windows 接続用スクリプトでは `-Desktop panel` または `-Desktop panelarm` を指定します。

`tools/host && tools/unit && tests/install-service-panel` で、異なる CPU 向けの日本語画面と自作サービスを同時に動かします。F5 で応答を確認し、F2 で詳細を表示します。[画面操作と試験条件](docs/service-client.md) を参照してください。

`tools/host && tests/install-service-client` で、自作サービスと別 CPU 用の照会プログラムを一つの MSI から導入します。媒体を外し、保存した 2 本を起動して、稼働と停止を 2 回確かめます。[対象・実行方法と制約](docs/service-client.md) を参照してください。

`tools/host && tests/service-dispatch` は自作の制御プログラムと自作サービスを両形式で使います。ANSI 版の起動、登録名「日本語」の受け渡し、4 サービスを持つ共用プロセスでの個別の制御と停止を検査します。

`tools/host && tests/service-enumeration` で、セッションに登録したサービスを列挙できます。自作の停止中サービス 1 件と起動中の 5 件を合わせた一覧で、種類・状態による選択、バッファ不足からの再開、UTF-16 と CP932 の表示名を検査します。試験は Linux 上の互換環境内で実行します。

`tools/host && tests/install-requirements` は、4 つの仮想サービスを前提にする自作 MSI を使います。それぞれのサービスから依存しているジョブを逆引きし、導入前、停止中、再起動後の一覧と状態を確認します。

`tools/host && tests/install-requirements --localized` では、MSI のプロパティからサービス名、表示名、説明、依存先を展開します。保存した「日本 Offline」を別の Windows PE から UTF-16 と CP932 で読み、再起動後にも 4 サービスから依存関係をたどります。

`tools/host && tests/service-settings` は自作サービスの表示名と起動方法を変更します。停止中に起動を無効にした場合、再度有効にするまで開始要求は 1058 で失敗します。実行中に変更したサービスは動き続けます。別の ISA の制御プログラムで保存内容を確認し、自動起動を試してから削除します。

`tools/host && tests/service-names` は ANSI 版の API から自作サービスを登録し、日本語の表示名と説明を保存します。別の CPU 形式の PE がサービス名と表示名を相互に引き、起動・照会・停止します。試験専用のサービスとセッションを使います。Windows の実サービス管理には使わないでください。

```bash
tests/control
build/inchiki --service IBoxTest-F64A19D5 tests/services/x86_64/controller.exe tests/services/aarch64/job.exe
```

出力 `CDRIPSX` は制御側の開始、ディスパッチャー起動、実行準備、照会、停止要求、停止完了、ディスパッチャー終了の順を示します。[サービス試験](tests/services) はこの Linux セッションだけで実行します。実 Windows のサービス管理やホストの設定には接続しません。

[共有プロセス](docs/design.md#複数サービスを同じ-windows-pe-で実行する) の試験では、1 本の Windows サービスホストで 4 件を同時に動かします。出力 `dacbABCD2013X` は各サービスの起動、状態確認、停止、ホスト終了の順を表します。

```bash
tests/service-group
build/inchiki --service-group S1,S3,S2,S0 tests/scgroup/x86_64/controller.exe tests/scgroup/aarch64/job.exe
```

`tests/abandon` と `tests/abandon sharing` はそれぞれ、所有者終了後のミューテックス取得、名前付き共有メモリを使う 2 プロセスの協調動作を検査します。同じ名前を使うゲストの組み合わせ 4 通りを並列に起動します。1 組を再現する場合は `build/inchiki --session tests/sharing/{x86_64,aarch64}.exe` で、共有変数が 128 になったことを PE が検査して `AB`、終了コード 0 を返します。

`tests/abandon atomicpair` は同じ 4 組で 128 ビットの比較交換と小さい幅の加算を検査します。単独の組は `build/inchiki --session tests/atomicpair/{x86_64,aarch64}.exe` です。比較用 Windows では追加の 2 本に CX16 または Armv8.1 のアトミック命令が必要です。

`tests/diskviews` では同じ仮想ファイルを別々のプロセスでメモリに割り当て、データの変更と保存、再起動後の再読込を検査します。

### イベントログを読み書きする

`tools/host && tests/event-logs` で、片方の PE が Application ログに記録した日本語の文字列と添付データを、もう片方の PE が読み出します。各セッションのログはメモリ上に直近 16 件を保ち、終了時に破棄します。実ホストのログへは接続しません。通知の試験では `SignalObjectAndWait` で待ち始めた読み手に、書き手が 17 回に分けて 1 バイトずつ届けます。待機前に届いた通知を後で受け取ることはできません。

`tests/service-reasons` で、自作サービスの停止理由を System ログから読み戻せます。例えば `build/inchiki --args A --service S0 tests/screason/x86_64.exe tests/scpause/aarch64.exe` では制御側が CP932 で「東京」を渡します。記録と終了状態が合えば `TRIsX`、終了コード 0 です。

### PE から子プロセスを起動する

`build/inchiki --child tests/launch/x86_64/family.exe tests/launch/aarch64/family.exe` は x64 の親が ARM64 の子を `CreateProcessW` で作り、日本語の引数を渡して再開します。プロセス、スレッド、イベントをまとめて待ち、子が返した 32 ビット値を親が検査します。成功時は無出力で親が 0 を返します。`tests/processes` で両方向と同一 ISA、許可していない名前の拒否を試せます。セッション外のプログラムを起動する機能はありません。

`--defer-children --session` と `--defer-children --workspace` では、先頭の PE が管理者指定の残り 2 本または 3 本を選んで起動できます。各 1 回です。`tests/launch-set` で親と子の 16 通りの CPU の組合せ、環境とハンドルの分離、個別再開、文書の関連付けによる起動を試せます。[設計と制約](docs/design.md#複数の子プロセスを選んで起動する)

`tests/redirected` では自作の親が子の標準入出力に匿名パイプを渡します。子は元の合計計算用 PE を `sum.exe` としてバイト一致を確認してから起動します。親子の ISA 4 組、最適化 2 種、固定・未知の入力 5 種を試します。 `tests/redirected filechild` では同じ子に日本語名のファイルを渡し、複製・継承先の読み書き位置と削除までを検査します。

### 自作の仮想装置を試す

`build/inchiki --device tests/device/x86_64/client.exe tests/device/aarch64/journal.sys` はメモリ内の試験装置に日本語を書き込み、先頭 2 文字を入れ替え、再度開いて確認します。成功時は無出力で終了 0。`tests/devices` で両 PE の 4 組と不正な組み込みの拒否を検証します。実装範囲は [ドライバーの試験条件](docs/design.md#仮想装置への同期-io) にあります。試験専用の SYS は実機にインストールせず、Windows の比較ジョブにも渡して実行しません。

`build/inchiki --device tests/buffered/aarch64/client.exe tests/buffered/x86_64/volume.sys` はメモリ上の仮想ページへの読み書きと制御要求を試します。自動・手動リセットのイベントが完了時に通知されるかも確認します。管理者権限や実機へのドライバー登録は使いません。

`build/inchiki --pnp-device tests/pnp/x86_64/client.exe tests/pnp/aarch64/pad.sys` は、仮想装置を起動し、アプリから一覧を取得して開きます。`tests/pnp-devices` でアプリと SYS の両 ISA、装置の追加・起動・取り外し、排他使用、再度開いた後の日本語データの一致を試します。ホストにはドライバーを登録しません。[専用モードの範囲](docs/design.md#仮想装置の追加と取り外し) を参照してください。

`build/inchiki --pnp-device tests/setupdev/aarch64.exe tests/pnp/x86_64/pad.sys` では SetupAPI と構成マネージャーで同じ装置を探します。

`build/inchiki --pnp-device tests/devprops/aarch64.exe tests/propdriver/x86_64.sys` では、自作 SYS が接続時に読む 9 項目と、自作アプリが起動後に読む 12 項目を検査します。日本語の装置名、複数の互換 ID、クラス GUID、バッファ不足、未登録の値を含みます。ホストには装置を登録しません。

`build/inchiki --pnp-device tests/ifacekeys/x86_64.exe tests/pnp/aarch64/pad.sys` では [有効なデバイスインターフェイスの属性](docs/design.md#デバイスインターフェイスの属性) を SetupAPI と構成マネージャーの両方で調べます。

`tests/pnp-devices` で 5 種の自作アプリをそれぞれ x64 と ARM64 にし、自作 SYS の 2 形式と組み合わせます。`--measure` を付けると各ホストで 20 通りを個別に計測します。事前に `tools/unit` でホスト用の計測プログラムを生成してください。[以前の 2 種、3 環境の 24 件](docs/devices-91f9a158.tsv) は `tests/device-records` で照合できます。

`tests/driver-service` では仮想サービスを介して装置を 2 回起動・停止します。1 組の実行例です。

```bash
build/inchiki --driver-service IBoxTest-F64A19D5 \
    tests/driversvc/aarch64/controller.exe tests/driversvc/x86_64/page.sys
```

成功時の出力は `CRISRIS`、終了値は 0 です。管理側で指定した自作 SYS だけを同じ隔離プロセス内で再初期化します。[実装範囲と制限](docs/design.md#仮想ドライバーサービス) を参照してください。

### インストール、再起動、削除

`tests/install` で 2 組の独立した保存先を使った試験ができます。手作業では、次の例の `--installed` が 2 回目の起動を表す終了コード 42 を返します。指定した承認用 PE と一致した場合だけ、保存先の PE を読み込んで実行します。

```bash
source tools/workspace-env || exit 1
dir=$(mktemp -d)
pkg=tests/installer/aarch64
build/inchiki --create-state "$dir/state"
build/inchiki --state "$dir/state" --volume-child "$pkg/setup.exe" "$pkg/viewer.exe"
code=0
build/inchiki --state "$dir/state" --installed "$pkg/viewer.exe" || code=$?
test "$code" = 42
build/inchiki --state "$dir/state" "$pkg/remove.exe"
```

### ボタンとマウスを試す

`tests/pointer` は x64 版と ARM64 版の位置を入れ替えつつ、[同じメモのボタン付き版](tests/buttons) に入力します。保存、読込、複写、貼付、ドラッグによる取り消しを確認できます。結果は `build/buttons-check/` の PPM です。`tests/reconnect` はボタンを押した途中で切断してから新しい接続で再開します。

`serve` で `tests/buttons/{x86_64,aarch64}.exe` と `fonts/IB16.ibf` を指定します。`attach` と `--desktop` の入力は先頭が 0 か 1 なら次に仮想キーを 1 バイト、0x80 か 0x81 なら動作・横位置・縦位置を各 1 バイト送ります。下位ビットが 0 なら左、1 なら右。動作番号は順に 1 が移動、2 と 3 が左押下と解放、4 と 5 が右押下と解放、6 が取消です。横位置は 0〜159、縦位置は 0〜95 です。たとえば次の入力で左の保存ボタンをクリックできます。

```bash
printf '\x80\x02\x14\x50\x80\x03\x14\x50' | build/seat attach "$dir" >/dev/null
build/seat snapshot "$dir" >build/after.ppm
```

### 名前付きパイプで別の PE と通信する

`tests/named` は自作メッセージパイプの観測値を比較し、4 組の送受信を同時に実行します。片方の方向だけなら次のコマンドを使えます。両方の PE が相手の PID と日本語メッセージ、部分受信のバイト数とエラーを照合し、すべて一致すれば終了 0 です。

```bash
build/inchiki --session tests/duplex/x86_64-writer.exe tests/duplex/aarch64-reader.exe
```

[非同期の名前付きパイプ](docs/design.md#非同期の名前付きパイプ) では、左側が完了ポート、右側が通知可能な待機と完了関数を使います。4 バイトの入力と「日本語」を送信し、入力と「語本日」が 32 回返ると、最初の 4 バイトを出力して終了します。`tests/named` では、同名のパイプと異なる入力を使う 4 セッションを並行して試します。

```bash
printf ABCD | build/inchiki --session tests/asrequest/x86_64.exe tests/asreply/aarch64.exe
```

`tests/deskmail` では同一・異種 ISA の全 4 組で、相手のウィンドウを探して日本語を送受信し、描画の順序を照合します。1 組だけを画面出力なしで試す場合は `build/inchiki --session tests/copydata/x86_64.exe tests/copydata/aarch64.exe` を使えます。両プロセスとも無出力で終了コード 0 が期待値です。[実装範囲](docs/design.md#同じデスクトップ内のウィンドウ間通信)

自作 DLL から別の DLL を呼ぶ場合は依存先も引数に含めます。次の例では各スレッドで独立した TLS を使い、`relay.dll` から `ibhelper.dll` を呼びます。`tests/chains` が両 ISA で通知順と終了値を照合します。

```bash
build/inchiki tests/modules/aarch64/{visits.exe,relay.dll,ibhelper.dll}
```

`build/inchiki tests/resolver/x86_64.exe` と `build/inchiki tests/resolver/aarch64.exe` は [動的な関数検索](docs/design.md#システムモジュールの検索とエクスポート) を試します。組み込み API の公開表をゲスト内で読み、名前と序数で取得した関数を呼び、成功時は無出力で終了コード 0 を返します。

実行中に初めて必要になる DLL は `--dynamic` で候補を列挙します。引数に含めないファイルは EXE の隣にあっても検索しません。[制限と通知順](docs/design.md#実行中の-dll-の読み込みと解放)

```bash
build/inchiki --dynamic tests/dynamic/aarch64/{client.exe,IBInk.dll,IBPage.dll,IBRefuse.dll}
tests/runtime-libs
```

[遅延読み込み](docs/design.md#初回呼び出しでの-dll-の読み込み) では、PE 自身が初回の呼び出しで関数を解決します。以下は 8 個の整数引数と 5 個の浮動小数点引数を別々の関数に渡し、解放後にもう一度読み込みます。両方とも出力は `shAnrconnnhnD-hAnrconnnhnDe`、終了値は 0 です。

```bash
build/inchiki --dynamic tests/delay/x86_64/{replay.exe,IBNotes.dll}
build/inchiki --dynamic tests/delay/aarch64/{replay.exe,IBNotes.dll}
tests/delay-imports
```

親子や同時起動するアプリには個別の DLL を指定できます。`--dll` は先の EXE、`--peer-dll` は後の EXE に各 4 本まで指定します。`--session`、`--child`、デスクトップ、サービスと `seat ... serve` で使えます。各 EXE と対応する DLL の ISA をそろえてください。[在庫の試験](tests/stock) は同名の DLL を親子がそれぞれ読み込み、親の在庫数と子の終了値を検査します。

```bash
build/inchiki --dll tests/stock/x86_64/IBStock.dll --peer-dll tests/stock/aarch64/IBStock.dll \
  --child tests/stock/x86_64/depot.exe tests/stock/aarch64/depot.exe
build/inchiki --dll tests/modules/x86_64/ibhelper.dll --peer-dll tests/modules/aarch64/ibhelper.dll \
  --session tests/modules/x86_64/client.exe tests/modules/aarch64/client.exe
tests/process-libs
```

### 数値演算とプロセス環境の試験

`tests/counting` は [両 ISA のビット操作](docs/design.md#ビット位置個数と並び替え) を固定値とビルド後の乱数で検査します。

`tests/condition-flags` は [桁上がり・借りとスレッド切り替え](docs/results.md#桁上がり借りスレッド切り替え) を両 ISA で実行します。

[反復とベクトル転送](docs/results.md#反復とベクトル転送) では、両 ISA の PE が共有ビュー間で 64 バイトをコピーし、ページ保護の例外から復帰します。

`tools/host` の後に `tests/reals` を実行すると、スカラー・ベクトル演算、スレッドと例外による丸め設定の変化を Windows の両 ISA の補助観測値と比較します。`tests/varmatrix` は x64 と ARM64 の親子を全 4 組で起動し、環境変数の継承、UTF-16 と ANSI の明示指定を検査します。Linux 側の環境変数はゲストに渡しません。

### 日本語のフォルダーと保存形式

`tools/host && tools/unit && tests/dirwalk` で、フォルダーの作成、コピーと移動、検索、時刻の設定、別の PE からの読み直し、削除を確認できます。ファイルとフォルダーを合わせて 16 件、ファイルの合計 64 KiB が上限です。**時刻を保存したボリュームは旧実装で読めません。** [形式と互換範囲](docs/design.md#作業ディレクトリファイル列挙時刻) を参照してください。

### メモリ上の画像

`tools/host && tests/bitmaps` で両 ISA の自作 PE を実行します。Windows 補助機の [64 項目の記録](tests/raster/observed.txt) と、メモリ DC の選択、DIB の上下方向、重なる領域のコピー、画素の論理演算、削除の結果を照合します。PE の生成元は [tests/raster](tests/raster) と `tools/raster-probe` です。[範囲と制約](docs/design.md#画面外のビットマップ) も参照してください。

`tools/host && tools/unit && tests/native-entrypoints` は拡大縮小、透明色、アルファ合成、グラデーションを含む [自作 PE の 120 組](docs/results.md#画像の転送と補間) も比較します。Windows 補助機の記録と 115 組で一致し、HALFTONE の 5 組では各 1 画素の差を記録しています。

### Kubernetes で同じデスクトップを試す

顧客ごとの試験には [専用の名前空間と保存先](docs/deploy.md#専用の名前空間と保存先) を使える。`tools/tenant-plan tea desk` は保存先の作成と再開の両方に `--state-scope tea/desk` を渡し、ラベルの異なる保存先を拒否する。ラベル付きの保存先にはシンボリックリンクや親への移動を含まないパスを指定する。保存ファイルを標準入出力に重ねる指定も拒否する。[実際のファイル記述子を使った検査](docs/design.md#ファイルと通信路の権限検査) は接続認証や顧客の認可を含まない。

[Pod の起動、操作と保存先の再利用](docs/deploy.md#同じ-pod-で-2-種類の-pe-を操作する)を参照。`tools/desktop-plan` は 2 本の PE を共通の ConfigMap として用意し、専用のセッション用に Pod 定義を出力する。実クラスタでの検証と利用者認証は未実施。管理者による自作 PE の試験に限る。

### スレッドに通知を届ける

[通常のユーザー APC](docs/design.md#同一プロセス内のユーザー-apc) を同じ PE のスレッド間で使えます。`tools/host && tools/unit && tests/native-entrypoints` で [登録順、イベントとの順序、通知中の待機と終了](docs/results.md#スレッドごとの通知) を確認します。ホストや他プロセスのスレッドは対象外です。

[通常ファイルの完了通知](docs/design.md#通常ファイルの完了通知) は、明示位置の転送、イベント、発行スレッドの完了関数、結果の取得を扱います。[試験の記録](docs/results.md#通常ファイルの完了通知) にはアクセス拒否とファイル末尾の違いも含めました。

[I/O 完了ポート](docs/design.md#io-完了ポート) では、別スレッドでの受信、複数件の取り出しと通知の抑制を試せます。`tools/host && tools/unit && tests/native-entrypoints` で [通知順とファイルの寿命](docs/results.md#io-完了ポート) まで確認できます。

### NT のファイル・同期と複数ページの文書

`tools/host && tools/unit` の後で `tests/native-entrypoints`、`tests/stream-io`、`tests/large-files` を実行します。Win32 と NT の同じハンドルへの操作、大きな標準入出力、CPU の異なる PE での再読込を検査します。[4 KiB を超える文書の形式と上限](docs/design.md#4-kib-を超える文書)を確認してください。大きなファイルを含む状態は旧版では読み込めません。

### 仮想メモリを NT と Win32 の両方から操作する

`tools/host && tests/native-entrypoints` で [ntmem](tests/ntmem) の x64 版と ARM64 版を実行できます。現在のプロセスで予約、ページ境界をまたぐ確保、保護変更、解放を両 API 系で交互に実行します。[対象と制限](docs/design.md#nt-と-win32-で共有する仮想メモリ) と [補助 Windows の記録](tests/ntmem/observed.txt) は別に確認できます。

同じコマンドで [ntviews](tests/ntviews) も実行します。NT で作ったセクションを Win32 と NT から同時にマップし、ハンドルを閉じた後の見え方、読み取り専用の制限、ファイルへの書き戻しを調べます。

[システム情報試験](tests/platform) も `tests/native-entrypoints` に含みます。ゲストの ISA、ページサイズ、現在のスレッドとプロセス、PEB、CPU グループを検査します。[ゲストの CPU 構成と制限](docs/design.md#システム情報とプロセスの識別) はホストによらず共通です。

### PE の中の日本語を取り出す

`tools/host && tests/native-entrypoints && tests/negative` で、[同じ 7 件のリソースを持つ PE](tests/resources) を検査します。数値と名前での検索、言語別の取得、文字列の切り詰め、列挙の中断、壊れたテーブルを扱います。[実装範囲](docs/design.md#pe-に含まれるリソース)

### ドキュメントに保存して別の CPU で読み戻す

`tools/host` の後に次を実行します。保存先は試験専用の仮想ボリュームです。`tests/shell-state` は両方向で再起動を挟みます。`tests/launch-arguments` は日本語と空の引数をそれぞれのプロセスに渡します。

```bash
tests/shell-state
tests/launch-arguments
tests/native-entrypoints --shell
tests/native-entrypoints --arguments
```

実装した範囲は [既知フォルダーの照会、作成とタスクメモリー](docs/design.md#既知のフォルダーと-com-のメモリー)、[引数の解析](src/argv.h) です。デスクトップシェル、COM、MSI の対応範囲は [設計書](docs/design.md) に記載しています。試験用 PE の再生成は空のビルド先で次を 1 回実行します。

```bash
tools/class-probe taskmem shellpath shellbad shelltree shellset shellstart shellopen
tools/class-probe argvfirst argvquoted argvslash argvenv argvlocal winnameedge winfqdn temppad topoedge
```

### 親から子への起動情報

`tools/host && tests/startup-info` は、起動時のタイトル、表示指定、標準入出力を検査します。起動元と子の実行形式を入れ替え、[事前指定した 1 本の子](docs/design.md#親から子への起動情報) に同じ PE を使います。対話用デスクトップや新しいコンソールの作成は含みません。空のビルド先での PE 再生成は `tools/class-probe startinfo startwide startansi startdesk tempempty` です。

### シェルから子を起動する

`tools/host && tests/startup-info --execute` で、[ShellExecute と ShellExecuteEx](docs/design.md#シェルからの起動) の W 版と A 版を親子 4 組で試せます。`--child` で事前指定した実行ファイルだけが対象です。空白を含む名前、日本語の引数と作業ディレクトリ、終了待ち、拒否時のハンドル数を検査します。試験 PE の生成は空のビルド先で `tools/class-probe execwide execansi execlocal execplain` を 1 回だけ実行します。

### 文書の関連付けと再起動

`tools/host && tests/associations` は、2 種類の CPU の親子で日本語名の文書を作り、[関連付けたプログラム](docs/design.md#文書の関連付け) の EDIT で追記します。プロセスをすべて終了し、再び同じ保存先で関連付けと本文を読み直します。リモート入力を使わずに再現できます。空のビルド先での試験用 PE の生成は `tools/class-probe assocwide assocansi assocedit assocread assoccheck assocfind assocwa assocaw assocquery assocprobe assocsmall assocclip assocnone findcross findfirst` です。

同じ試験で [AssocQueryStringW/A](docs/design.md#ファイルを開く前の関連付け照会) による登録の照会も行います。文書の種類、表示名、起動コマンド、実行ファイル名を調べた後、変更された登録先の拒否と元に戻した後の起動を確認します。

### 文書一覧からメモ帳を開く

`tools/host && tools/unit && tests/inkpad-ui` で、[文書一覧](tests/letterbox) だけを表示してから、関連付けた [メモ帳](tests/inkpad) を同じ画面に起動します。親と子の CPU を入れ替えながら、編集、再接続、保存、全プロセス終了後の読み直しを確認します。空のビルド先での PE 生成は `tools/class-probe letterbox inkpad` です。[手元からの操作](docs/remote.md#文書を開いて別のアプリで編集する) と [2 セッション用の Pod 定義](docs/deploy.md#文書の関連付けと-2-つのデスクトップ) を用意しています。

一覧とメモ帳をゲスト自身が導入する場合、`tests/inksetup-matrix`、`tests/inksetup-pins`、`tests/inkpad-ui --installed` で、衝突時の後始末、起動する PE の検査、編集から削除・再導入までを再現できます。[操作手順](docs/remote.md#メモ帳を導入して本文を残す) と [サーバー側の手順](docs/deploy.md#メモ帳の初回導入と再開) を分けています。

### プロセス情報

`tools/host && tests/native-entrypoints --images` は、[プロセスの実行ファイル名](src/imagequery.h)、PE の要求バージョン、開いたハンドル数を調べます。停止した状態で作成した子の情報、終了後とハンドルを閉じた後の違い、日本語名と NT パスも確認します。空のビルド先での再生成は `tools/class-probe imgpath imgsizes imgerrors imgnative imgcounts imgpipe imgorder imgchild imglocal` です。

### EXE の種類とウィンドウの初回表示

`tools/host && tests/native-entrypoints --binary` で、実行中の PE と仮想ドライブに置いた検査専用データの形式を調べます。`tests/startup-display` は同じ入力をコンソール用と GUI 用の 2 種類に渡して、初回、再表示、既定表示、非表示を比較します。空のビルド先での生成は `tools/class-probe binquery binlocal startdetail showcon showgui` です。32 ビットのヘッダーの識別は実行試験には含めません。

### 仮想コンピューター名と論理 CPU

`tools/host` の後に `tests/guest-profile` を実行すると、同じ保存先の再開、異なる保存先、両形式の同時実行を確認できます。`tests/native-entrypoints --profile` は利用者名、コンピューター名、Windows フォルダーを、`tests/native-entrypoints --topology` は CPU とキャッシュの列挙、NUMA ノード、親和性マスクを検査します。実行器はホストと独立した 1 CPU を返します。名前は認証情報に使えません。

試験 PE を空のビルド先で再現する場合は、[既存のコンパイラーの版](docs/licenses.md) を使い、次の各コマンドを 1 回実行してください。両 Linux ホストでの実行には同じ保存済みの PE を使います。

```bash
tools/end-probe
tools/class-probe windirs winprofile winphysical winlabels tempdir tempnames tempcreate tempwide temprange topocpu topolegacy toponuma topolocal
```

### ゲストの一時ファイル

`tools/host && tests/native-entrypoints --temporary` は、環境変数からの保存先選択、日本語名、ファイルを作らない名前の指定、自動作成と削除を検査します。既定の保存先はゲストの `C:\Inchiki\` です。Linux の一時ディレクトリには接続しません。[範囲と制限](docs/design.md#ゲスト内の一時パスとファイル)

### CPU 機能とカウンター

`tools/host && tests/cpu-features` は同じ [試験 PE](tests/cpucaps) を 2 回ずつ実行します。Windows から見える機能、経過時間、API と命令の関係を検査します。ホストの CPU 型番や実クロックはゲストに渡しません。[実装範囲](docs/design.md#ゲストの-cpu-機能と時刻命令)

### 日本語入力と変換の境界

`tools/host && tests/font-check && tests/ime-query` で、x64 と ARM64 で並べたウィンドウの文字、変換中の書体とキャレットの大きさを試せます。対応範囲は [GDI の論理フォント](docs/design.md#gdi-の論理フォントと画面への転送2027-01-01) と [入力コンテキストの書体](docs/design.md#入力コンテキストごとの変換中の書体2027-01-01) を参照。指定された名称をもとにホストの書体を開くことはありません。

`tools/host && tests/native-entrypoints` は、[文字コード](tests/pageinfo)、[文字移動](tests/charstep)、[短い出力](tests/defchars) など 12 組の共通 PE を両 ISA で照合します。CP932 と UTF-8 に対応し、既定の ANSI と OEM は 932 です。[近似変換、未対応文字、対象範囲](docs/design.md#日本語コードページとカーソル移動) を確認してください。

### UTF-16 の正規化

`tools/host && tests/normalization` で x64 と ARM64 の自作 PE を使います。`Normaliz.dll` の `NormalizeString` と `IsNormalizedString` に対し、濁点、半角カナ、補助文字、短いバッファ、エラーを検査します。Unicode 17.0.0 の数値表は両 CPU で共通です。[台帳](docs/licenses.md) にある 5 ファイルを保管した環境では `tests/unicode-conformance /path/to/ucd17` で全例をオフライン照合できます。

### 日本語のロケール名、全角と半角、かなの変換

`tools/host && tests/native-entrypoints` では [ロケール](tests/localeid)、[濁点](tests/lcvoice)、[かな](tests/lckana)、[検索](tests/ordfind) も検査します。`tools/unit && tools/nls-usage` で [同じ入力](tests/nlsload) による一時領域の比較を実行できます。[実装の範囲](docs/design.md#日本語のロケールと文字列検索) と [比較の結果](docs/results.md#ロケール名とかなの変換) を参照してください。

### NT の文字列と日本語の変換

`tools/host && tests/native-entrypoints` で NTDLL の文字列と整数、UTF-8 の変換を含む試験を実行します。`for cpu in x86_64 aarch64; do build/inchiki "tests/rtljp/$cpu.exe"; done` で日本語 CP932 を使った割り当てと解放を確認できます。[変換の対象](docs/design.md#nt-の文字列と数値変換) と [比較の結果](docs/results.md#nt-文字列整数utf-8-と日本語)

### レジストリに日本語の値を保存する

`tools/host && tests/native-entrypoints && tests/settings && tests/key-storage && tests/key-storage keytimes` で、別の CPU 用のアプリから設定を開き、更新後に再起動して表記を確認できます。[キーと値の制限](docs/design.md#nt-と-win32-のレジストリ) と [比較結果](docs/results.md#nt-のキーと値の列挙) を参照してください。Windows 参照試験では使い捨てのプロファイルで `-DisposableRegistry` を指定したときに限り、専用の HKCU キーを作成します。

### ゲストのファイル検索

`tools/host && tests/native-entrypoints --paths` で [検索順とファイル名](docs/design.md#仮想ドライブ内のファイル検索) を確認します。両 ISA で同名ファイルの選択、CP932 の「表」、拡張子の補完、削除後のエラーを検査します。

`tools/host && tests/native-entrypoints --shell-paths` で [SHLWAPI のパス操作](docs/design.md#shlwapi-の名前拡張子ディレクトリ) を試せます。名前と番号、返るポインターの位置、引用符、拡張子、空フォルダー、CP932 の区切りを両 ISA で照合します。

`tools/host && tests/native-entrypoints --pathcch` で [長さを指定するパス処理](docs/design.md#長さ指定のある-pathcch) を試せます。拡張子とルートの判定、正規化、フォルダー名の連結、確保と解放を含む 22 関数を調べます。長い名前の処理は文字列上の試験です。

### ファイルの属性と ID

`tools/host && tests/native-entrypoints && tests/file-identity` で [ファイル情報](docs/design.md#ファイルの属性と識別子) を検査します。同じ仮想ボリュームを使って x64 と ARM64 の PE を順に起動し、保存したファイル ID、属性、ボリューム番号を再読込してから削除します。

### ディレクトリの列挙

`tests/native-entrypoints` は Win32 と NT で同じディレクトリを順に読み、[検索条件、複製したハンドルの位置、短い領域、相対名](docs/design.md#ディレクトリを開いて順に読む) を確認します。

### ウィンドウクラスと手続きの交換

`tools/host && tests/native-entrypoints` で、同一プロセスに複数の [クラス](tests/classes) を登録して順に窓を作る試験、[手続きの交換](tests/subclass)、[生成中断と通知順](tests/wincreate) も両 PE で検査します。[実装範囲](docs/design.md#ウィンドウクラスと手続きの切替) と [比較結果](docs/results.md#クラスの登録とプロシージャ)。

同じ手順で [子ウィンドウの親子関係](tests/childtree)、[列挙途中の作成と破棄](tests/childenum)、[日本語タイトルと ID による操作](tests/childtext) も比較します。[階層の制限](docs/design.md#子ウィンドウの階層と通知) と [試験結果](docs/results.md#子ウィンドウの比較)。

[入力先の変更](tests/childfocus) と [親子 3 個の描画先を開く試験](tests/areatwin) も同じコマンドに含まれます。画面内外の [比較結果](docs/results.md#子の表示と描画の比較) と [描画の制限](docs/design.md#子のフォーカスと描画範囲)。

### Windows の標準コントロール

上と同じ `tools/host && tests/native-entrypoints` で [標準ボタン](tests/btnclass)、[クリック中のメッセージ](tests/btnsub)、[ラジオボタン](tests/btnradio)、[ラベルの通知](tests/staticnotify)、[移動順](tests/btntab)、[日本語を含む整数](tests/dlgdigits) を試せます。試験の大半は画面外に窓を置き、API の値や通知を比較します。[対象範囲](docs/design.md#標準ボタンとラベル) と [比較結果](docs/results.md#ボタンとラベルの通知) を参照してください。

同じコマンドで [単一行 EDIT](tests/editmeta) の文字入力、選択、取消、読み取り専用、パスワードと [クリップボード](tests/editclip) を比較します。Windows 側は使い捨ての参照環境で `-DisposableClipboard` を指定した場合に限り、クリップボードを書き換える試験も実行します。[範囲と上限](docs/design.md#単一行の入力欄) を参照してください。

[注文票](docs/remote.md#注文票で標準コントロールを操作する) では x64 と ARM64 の 2 プロセスが同じデスクトップで標準の EDIT、BUTTON、STATIC を使います。`tools/host && tools/unit && tests/folio-ui form` で入力、確定、選択、コピー、送受信、保存と再起動を両方の起動順で確認できます。再起動後の画面は `build/folio-check/form-again.ppm` です。

[注文票のダイアログ版](docs/remote.md#注文票で標準コントロールを操作する) では、キー処理を USER32 に任せる版、PE の定義から窓を作る版、入力待ちもランタイムに任せるモーダル版を比較できます。`tests/folio-ui formmodal` は日本語入力から再起動後の注文の送受信までを両方の起動順で検査します。

[保存確認版](tests/formreview) は「はい」「いいえ」「キャンセル」を選べます。`tests/folio-ui formreview` でキーボードとポインターを使った操作、`tests/review-tenants` で 2 セッションの同時操作を確認できます。

[仕分け箱](docs/remote.md#仕分け箱で文書を移動する) は標準 LISTBOX から複数の日本語文書を選び、自作 DLL で受信と保管を行き来させる例です。`tools/host && tools/unit && tests/tray-files && tests/folio-ui tray` で個別起動、同時操作、再接続、再起動後の 8 件の内容を確認できます。両方のプロセスが保存先を表示する画面は `build/folio-check/tray-saved.ppm` です。[リストの対応範囲](docs/design.md#文字列の一覧と選択) と [比較結果](docs/results.md#仕分け箱とリストの比較)。

[仕分け箱をインストールして再開](docs/remote.md#インストールした仕分け箱を再開する) する例もあります。`tools/host && tools/unit && tests/install-tray && tests/folio-ui tray-installed` で、自作セットアップ、両 CPU 向けの EXE と DLL の照合、文書の移動、再起動とアプリ削除後の文書を検査できます。[Pod 定義を生成する手順](docs/deploy.md#dll-と仕分け箱を同じボリュームで使う)。

`tools/profile --tray` は、インストール済みの仕分け箱で同じ文書を 16 往復させます。1 セッションと 2 セッションの起動、接続待機、操作、切断待機、再接続を別々に記録します。事前に `tools/host && tools/unit` を実行してください。[ハンドルの寿命](docs/design.md#閉じたハンドルと開いたままのオブジェクト) も反復して検査します。

[配送手配](docs/remote.md#配送手配で一覧から選ぶ) では COMBOBOX の 4 項目を選び、日本語の配送票を相互に送れます。`tools/host && tools/unit && tests/native-entrypoints && tests/dispatch-files && tests/folio-ui dispatch` で、標準コントロール、別 CPU 版での再読込、一覧表示中の再接続と再起動を確認します。[実装範囲](docs/design.md#選択式コンボボックスと一時表示) と [比較結果](docs/results.md#配送手配と選択式コンボボックス)。

[絵工房](docs/remote.md#絵工房で小さな-bmp-を作る) は、左右のウィンドウで 16 × 12 画素の絵を描き、送受信して BMP に保存する自作アプリです。`tools/host && tools/unit && tests/stamp-files && tests/folio-ui stamp && tests/stamp-tenants` で [別 CPU 版での再読込と同時利用](docs/results.md#絵工房) を試せます。

[回覧板](docs/remote.md#回覧板で連絡をやり取りする) では、一方が書きかけのときに他方から連絡し、受信の確認を返せます。`tools/host && tools/unit && tests/folio-ui courier && tests/courier-tenants` で [保存と再起動、2 セッションでの同時利用](docs/results.md#回覧板) を検査できます。

[フォルダーの変更通知](docs/design.md#ディレクトリ変更通知) で別プロセスの保存と改名を検出できます。`tools/host && tools/unit && tests/native-entrypoints && tests/watch-pairs` で [Windows との比較と両方向のファイル受け渡し](docs/results.md#メッセージの既読状態と変更通知) を確認できます。

[共有書庫](docs/remote.md#共有書庫で同じ文書を開く) では x64 と ARM64 のウィンドウで同じ文書を開けます。`tools/host && tools/unit && tests/shelf-files && tests/folio-ui shelf && tests/shelf-tenants` で [競合、改名、保管と復元](docs/results.md#共有書庫) を確認できます。`build/folio-check/shelf-refused.ppm` は編集中の内容が残ったまま上書きを拒否した場面です。

### 画像処理と整数 SIMD

`tools/host && tools/unit && tests/pixels` で、両 CPU 用の [画像処理 PE](tests/pixelmix) を実行します。257 画素、9 種類の演算を行い、固定入力と実行時に生成した 8 組の入力を別の計算と照合します。[停止した命令と修正](docs/design.md#画素演算の整数-simd)。

[レジストリの変更通知](docs/design.md#レジストリの変更通知と複製したイベント) を使って別プロセスが書いた値を読めます。`tools/host && tools/unit && tests/native-entrypoints && tests/watch-pairs registry` で [日本語のキー、同期と非同期の待機、起動順を入れ替えた受け渡し](docs/results.md#仮想-hkcu-とディレクトリの変更通知) を検査します。

[個別の DLL とインストール先](docs/design.md#同じ保存先を使う複数のプロセスと窓の検索) は `--process-dll 3 FILE`、`--process-image-dir 3 NAME` のように起動順で指定します。`tools/host && tools/unit && tests/process-libs && tests/installed-group` で、3・4 番目の DLL ロード、重なった窓を順に閉じる操作とファイル照合の失敗を確認できます。

[重なった窓の選択](docs/remote.md#隠れた窓を前に出す) は Alt + PageUp・PageDown または画面のボタンで行います。`tools/host && tests/kanban-ui installed && tests/capacity` で、インストール後の切替と再接続、両 ISA による 64 KiB～1 MiB の保存先の読み書きを確認できます。

[机の付箋](docs/remote.md#机の付箋) は 4 枚を重ねて切り替え、最大化して内容を確認し、付箋ごとに日本語のメモを保存できます。`tools/host && tools/unit && tests/sticky-ui && tests/monitor` で再現できます。後半の [仮想画面の試験](docs/design.md#仮想画面と描画メモリ) は配信を伴わず、最大 1,920×1,080 で描画の境界と窓の復元を検査します。

`tools/profile --inkpad` はインストール済みの文書一覧とメモ帳を 1 組、2 組で測定します。起動して文書を開き、待機、日本語の選択置換と保存を各組 32 回、切断中の待機、再接続の順に進みます。一覧とメモ帳の両方の更新を検査します。画面の測定点は Linux 内の `seat` で、SSH と RDP クライアントの遅延は含みません。

`tools/host && tests/multiline-edit` で x64 と ARM64 の自作 PE が複数行 EDIT を操作します。日本語、空行、行をまたぐ選択と置換、取り消し、スクロール、書式矩形の変更、入力上限、半角記号の折り返し、文字幅とクリック位置を調べます。[処理範囲と残る仕様差](docs/design.md#複数行-edit-の行と文字位置2026-12-30) も参照してください。

[RDP の共有日記](docs/rdp.md#共有日記) は `tools/rdp-start new journal` で起動します。手元では `tools/host && tests/owned-document --journal` が同じ 2 個の PE で改行、空行、保存、もう一方からの読込と再起動を調べます。

`tools/host && tests/installer-inspect` で、自作 PE から版・言語と MSI ファイルを照会します。同じ長さのファイルへの上書き、共有制限と繰返し照会も検査します。`tests/install-long --large` は別に、約 26 MB の自作サービスを導入し、保存した状態から起動して停止します。両試験の[対象と制限](docs/design.md#msi-の版とパッケージの検査2026-12-30)を参照してください。

`tools/host && tests/install-clients && tests/install-selected-client` で自作パッケージを導入し、別プロセスから製品、機能と親子関係、コンポーネント、ファイルの登録先と現在の有無を調べます。保存したボリュームを両 ISA で再度開き、隣のセッションで登録が見えないことも検査します。

`tools/host && tests/install-choice-dll` では、自作 MSI 内の DLL で追加機能を切り替えます。保存後に別の PE で製品、ファイルとサービスを確認します。取消と未対応の削除を含む場合は、書き込み前後のディスク全体を照合します。手順と限界は[試験結果](docs/results.md#自作-dll-から追加機能を切り替える)に記載しています。

`tools/host && tests/file-ranges` は同じセッションで 2 個の自作 PE が通常ファイルを別々に開き、排他と共有、競合時の読み書き、開いたままの名前変更、解除と再読込みを検査します。待機する要求では、名前変更後に相手が取得し、最後のハンドルを閉じてから元の側が再取得できることも検査します。x64 同士、ARM64 同士と異種 ISA の両方向を別の 4 セッションで同時に実行します。[範囲ロックの実装と制限](docs/design.md#通常ファイルのバイト範囲ロック2026-12-30) も参照してください。

`tools/host && tests/install-cache && tests/install-cache --limit` は、導入媒体を取り外してから同じ製品を x64 と ARM64 の両方から開きます。自作のサービス MSI だけを使い、上限は 256 MiB です。`MSI reopen` に PE と媒体のハッシュ、照会実行時の経過時間、CPU 時間、ピークメモリを記録します。`MSI cache` は導入時の計測です。

[作業記録](docs/rdp.md#作業記録) は x64 の入力画面と ARM64 の履歴画面を同じデスクトップで動かします。`tools/rdp-start new worklog` で開き、短い日本語の本文を Enter で送信します。右で Ctrl+S を押すと直近 16 件までを保存できます。開発時の `tests/worklog-ui` は起動順と両 PE の役割も交換して、再起動後に保存した履歴を検査します。

`tools/profile --worklog` は作業記録の起動から再接続までを 1 組と 2 組で計測します。2 組目では入力と履歴の CPU を交換します。1 組 32 回、日本語 8 文字を送って両窓の更新を待ち、再接続後に保存した 16 件を照合します。操作の計測区間は同一 Linux ホスト上の表示クライアントから画面を受け取るまでです。

`tools/host && tests/service-notices && tests/service-catalog && tests/install-requirements` で、ゲストのサービス状態、登録と最終削除の通知、自作 MSI の確定と取消を検査します。すべて個別の試験セッションで実行します。

[通知領域](docs/rdp.md#通知領域) は `tools/rdp-start new iconarea` で試せます。右下の封筒とメモは別々の Windows PE が登録します。RDP に `Win＋B` を送ると、左右キーで選べます。両方の「通知を送る」を押すと、日本語の通知が順番に出ます。通知の選択、取消、時間切れ、ツールチップ、キーボード操作、左右クリック、非表示と再表示、削除と再登録、押下中の切断を `tools/host && tools/unit && tests/notification-ui` で検査できます。

`tools/host && tests/install-badge` は自作サービスとショートカット 2 件、画像専用 PE 1 本を含む MSI を導入します。元の媒体を外して、保存した画像と MSI 全体の SHA-256、リンク先、登録したサービスの起動と停止を確かめます。画像はデータとして読みます。計測する場合は `tools/unit` の後で `tests/install-badge --measure` を実行してください。

自作のサービスなし MSI を試すには `tools/host && tests/install-application` を実行します。アプリと親プロセスの CPU を入れ替え、日本語名の PE をリンクから開き、保存、終了、別のリンクからの再読込を確認します。`tools/unit` を先に実行すると `tests/install-application --measure` で各コマンドの時間とメモリも記録できます。[対応範囲と起動条件](docs/design.md#サービスを持たないアプリの導入と起動)を参照してください。

ウィンドウから操作する場合の自動試験は `tools/host && tools/unit && tests/install-application-ui` です。自作 MSI の登録内容を起動元の画面で読み、別プロセスの [メモ帳](docs/design.md#インストール済みメモ帳の起動) で日本語を入力します。保存と再起動を含む画面と、終了後のファイル内容を別々に検査します。

RDP の [導入済みのメモ帳](docs/rdp.md#導入済みのメモ帳) は Linux 配布物で `tools/rdp-start new paper`、Windows 接続用スクリプトで `-Desktop paper` を選びます。保存して終了した後は表示された `resume` コマンドで再開できます。

[MSI から導入したメモ帳を 2 セッションで開く](docs/deploy.md#msi-から導入したメモ帳を-2-セッションで開く) には `tests/pod-paper` と `tests/pod-paper --rdp` を使用します。Pod の定義から生成された起動引数と、セッションごとのファイルと画面をローカルで検査します。

[サービスの応答と画像付きメモ帳の同時利用](docs/deploy.md#サービス画面と画像付きメモ帳の-2-セッション試験) は `tests/pod-paper --panel` または `tests/pod-paper --notebook` で試せます。末尾に `--rdp` を追加すると RDP 経由で検査します。

自作 DLL を使う MSI の試験は `tools/host && tests/install-application-dll` です。別々の Windows PE としてビルド済みの起動元と子を使い、[同梱 DLL で計算した結果](docs/design.md#インストールした-exe-と-dll-の同時検査)を 4 通りのプロセス構成で確認します。

`tools/host && tests/install-application-path` では新規プロセスが `SearchPathW` で [MSI が追加した場所](docs/design.md#msi-が追加した場所からアプリを起動する) を探し、`CreateProcessW` で自作 DLL 付きのアプリを起動します。起動元、アプリとも x64 と ARM64 の同じ PE を使い回します。

自作 MSI を削除して文書を残す試験は `tools/host && tests/remove-application` です。テスト専用ボリューム上で導入、保存、削除、再導入、再読込を行います。[削除できる製品と検査条件](docs/design.md#導入したアプリの削除と再導入) を限定しています。

`tools/host && tests/install-badge && tests/install-shortcuts` で、自作 MSI が保存した [画像専用 PE と ICO の読み取り](docs/results.md#導入済み画像の抽出と破棄) を検査します。両 ISA から `ExtractIconExW/A` を呼び、メモリ上の描画結果を照合します。

自作の画像付きメモ帳は `tools/host && tools/unit && tests/install-application-ui --icon` で検査できます。ショートカットの画像を表示して日本語を入力し、削除・再導入後の文書を照合します。[実測と Windows との比較](docs/results.md#画像参照とメモ帳の削除後の再読込) を記録しています。

[画像付きメモ帳をリモートで開く](docs/rdp.md#導入済みのメモ帳) には Linux 用の試験配布物で `tools/rdp-start new notebook`、Windows 接続用スクリプトで `-Desktop notebook` を使います。Linux ホストの CPU にかかわらず ARM64 の起動元で x64 のメモ帳を開きます。

`tools/host && tools/unit && tests/pnp-devices --measure` で自作アプリとドライバーを 4 通りに組み合わせ、[仮想装置の 15 属性](docs/results.md#仮想装置の-15-属性) を検査します。ドライバーはランタイム内で解釈します。

仮想装置を画面から操作する試験は `tools/host && tools/unit && tests/device-meter` です。x64 版と ARM64 版の [日本語の操作画面](tests/devmeter/client.c) から、別の ISA の自作 SYS に値を書き込みます。左右キーで変更、F2 で仮想ディスクに保存、F3 で保存値を装置に戻し、F5 で現在値を再確認します。[再接続と再起動の違い](docs/results.md#仮想デバイスの操作画面) も確認できます。

RDP では `tools/rdp-start new meter` または `tools/rdp-start new meterarm` を使います。[仮想デバイスの操作方法](docs/rdp.md#仮想デバイスを操作する) を参照してください。自作の SYS は Linux 側の互換ランタイム内で実行します。

仮想デバイスの設定を保存する試験は `tools/host && tools/unit && tests/pnp-volume --measure` です。[保存、値の変更、削除、別セッションの拒否](docs/results.md#仮想デバイスの設定を-isa-をまたいで保存) と、再起動を挟んだアプリ・自作 SYS の CPU 形式の入れ替えを確認します。`tests/pnp-devices --measure` では [一覧内の選択や削除](docs/results.md#デバイス情報一覧の寿命) も確認できます。

[デバイスの管理](docs/rdp.md#デバイスの管理) では、仮想装置を選んで管理番号を登録できます。`tools/host && tools/unit && tests/device-inventory` で入力、切断、別 ISA での再起動、削除の取り消しと確定を試せます。RDP キットからは `tools/rdp-start new inventory` か `tools/rdp-start new inventoryarm` で開きます。

[管理番号の保存と再開](docs/deploy.md#管理番号の保存と再開) では、2 人の利用者がそれぞれ保存した番号を、アプリと仮想装置の ISA を入れ替えて再表示します。`tests/pod-inventory --rdp` でローカル試験を再現できます。

[丸めと内積](docs/design.md#横方向の加減算と内積)、[CRC32C](docs/design.md#crc32-系命令と機能照会)、[文字列比較](docs/design.md#文字列の-simd-比較) は `tools/host && tools/unit && tests/pixels --measure` で検査できます。固定入力の記録は `tests/vector-records` で、配布済みの両 PE と入力・出力に照らして確認できます。

### リモート接続をアプリとサービスで確認する

[セッションの識別と照会](docs/design.md#ローカルのセッション識別) は `tools/host && tests/terminal-services` で試せます。`timeout 20 tests/session-change` は異なる CPU 向けの自作ウィンドウ 2 枚を並べ、接続、切断、再接続の通知が登録解除後に止まることを [6 画面](tests/wtswatch/frames.sha256) で検査します。

`timeout 80 tests/service-sessions` は自作 MSI を専用の仮想ディスクに導入します。x64 のサービスと ARM64 の管理画面、その逆の組を用意し、各ディスクを 2 回開いて [通知と応答](docs/results.md#サービスと対話アプリへの接続通知) を確認します。事前に `tools/rdp-node fetch` で試験用ツールを準備すると、`timeout 40 tests/rdp-session` と `timeout 80 tests/service-sessions --rdp` で専用ソケット上の RDP 再接続も試せます。各試験は自作 PE 専用です。

[仮想画面の設定と GDI](docs/design.md#仮想画面の機器表示設定と-gdi) は `tools/host && tests/display-modes` で確認できます。例えば `build/inchiki --monitor 1366x768 --work-area 1280x720 tests/modetest/aarch64.exe` は、デスクトップを外部に表示せずに画面の大きさ `1366x768` を取得します。RDP の転送色数はこの仮想画面の色設定と独立です。
