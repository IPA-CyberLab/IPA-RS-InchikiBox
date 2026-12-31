# ブラウザーから試験デスクトップを操作する

Windows 標準の「リモート デスクトップ接続」を使う場合は [RDP の手順](rdp.md) を参照してください。

この手順は試験用の Linux アカウント、信頼できる端末、ホスト鍵を確認済みの SSH 接続を前提とします。自作した無害なメモだけで使用してください。端末用の `seat terminal` とブラウザーは、同じ 2 つの PE に交互に接続できます。

## 起動

1. サーバーでリポジトリのルートに移り、ビルド済みなら `tools/host` を省いて以下を実行します。表示されたディレクトリの絶対パスを控えてください。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/session.ibs"
build/seat serve "$dir" build/inchiki tests/buttons/{x86_64,aarch64}.exe \
    fonts/IB16.ibf --state "$dir/session.ibs" &
relay=$!
build/seat web "$dir" 8841
```

2. 手元の PC の別の端末で、`/workspace/repo/build/tmp/実際のディレクトリ` を控えたパス、`test-host` を接続先に置き換えます。SSH の [ローカルポートからリモートソケットへの転送](https://man.openbsd.org/ssh.1#L) が利用できる環境が必要です。使用中のポートは避け、変更する場合は両コマンドでそろえます。

```bash
ssh -N -o ExitOnForwardFailure=yes -L 127.0.0.1:8841:/workspace/repo/build/tmp/実際のディレクトリ/web test-host
```

3. 専用のブラウザープロファイルで `http://127.0.0.1:8841/` を開き、サーバーに表示された 32 桁の接続コードを入力します。端末の出力はログへ保存せず、他人に渡さないでください。接続コードは URL、Cookie、Web Storage には保存しません。外部インターフェースへの公開や、転送元の共有は不可です。

## 操作と終了

- 「手元の IME で確定した文字」欄に日本語を入力し、「そのまま送信」を選ぶと手元で確定した通りに入力できます。1 回 16 文字までで、補助平面の文字と制御文字を除きます。ゲストの変換中の文字は先に確定してください。
- 左のメモをクリックして半角で `nihongo` を入力し、Space と Enter の順に押します。「日本語」を確認して「保存」をクリックし、右で「読込」をクリックします。この方法では手元の IME を英数入力にします。
- 接続を切ってもサーバーで PE が動き続けます。同じコードで再接続できます。コードを更新したい場合は、サーバーの `seat web` に Enter を送り、同じコマンドで起動し直します。
- 終了時はブラウザーで切断し、SSH の転送を終了します。サーバーの `seat web` に Enter を送り、まだ動いている 2 本のメモを下のコマンドで終了します。変換中の場合、最初の Esc は取り消しに使われるため、未確定の文字は先に確定しておきます。

```bash
printf '0!\n1!\n' | build/seat terminal "$dir" >/dev/null
wait "$relay"
```

同じ `dir` で `serve` と `web` を再実行すると、保存済みの内容を「読込」で復元できます。保存ファイルはモード 0600 の平文で、保管時の暗号化は提供しません。

## 通信と検証範囲

2026-12-26 確認。[Linux man-pages 6.20 の getrandom](https://man7.org/linux/man-pages/man2/getrandom.2.html) で起動時と接続ごとに独立した 128 ビットを得ます。専用ディレクトリは所有者一致かつ 0700 に限定し、[Unix ソケットの SO_PEERCRED](https://man7.org/linux/man-pages/man7/unix.7.html) を照合します。表示プログラムは TCP ソケットを開きません。SSH 終端と同じ OS アカウント内の悪意あるプロセスに対する保護はありません。ゲストに転送用の記述子を渡しません。

- [RFC 9112、2022 年 6 月](https://www.rfc-editor.org/rfc/rfc9112.html) の HTTP/1.1 を対象に 1 接続 1 要求のみ。受信は 4096 バイトまで。固定の 4 個の公開ファイルだけを ELF から返します。認証が必要な画面・入力・切断の 3 操作は POST 限定で、Host と Origin、起動時コード、入力と切断には接続ごとの識別子も検査します。入力は一度に最大 64 バイト、全レコードを検査してから 1 回送ります。応答 204 は表示仲介への送出を表します。PE による処理完了は再描画や保存内容で別に確認します。
- [Fetch Standard 2026-12-21 の Origin](https://fetch.spec.whatwg.org/#origin-header)、[CSP Level 3](https://www.w3.org/TR/CSP3/) に従い、同一オリジンに限定し、外部スクリプトとフレームへの埋め込みを禁止します。Referrer-Policy は same-origin。no-referrer は同一オリジンの POST でも Origin が null になり得ます。
- [HTML Standard 2026-12-21 の Canvas](https://html.spec.whatwg.org/multipage/canvas.html) に 320 × 96 または 1024 × 384 の画素を表示します。ブラウザーは下記の可逆圧縮を使います。途中のフレームは表示しません。ローカルのクリップボードやファイルへの橋渡しは行いません。
- `tools/host && tools/unit && tests/browser` で実際のソケットと 2 本の PE を使い、埋め込みファイル、コード不一致、同時接続、分割入力、古い識別子、捕捉の取り消し、読込後の全画素を確認します。SSH、ブラウザーの互換性、外部ネットワーク上の遅延、複数顧客の認証・認可は別途実地検証が必要です。

## 画面転送

`POST /watch` はP6 を 1 画面 92,174 または 1,179,664 バイトで送ります。`POST /updates` は同じ認証と接続制限で、[自作の送信処理](../src/updates.h) と [ブラウザー側の復号](../web/screen.js) を使います。先頭は毎回その画面だけで復元でき、以前の接続で表示した内容を参照しません。送信中は次の画面を読み込まず、表示仲介に最新の完成画面を保持させます。旧接続からの入力は接続識別子で拒否します。

| ヘッダーのバイト位置 | 意味 |
|---|---|
| 0〜2 | ASCII の IB と形式番号 1（320×96）または 2（1024×384） |
| 3 | 0 は RGB24、1 は全画面の圧縮、2 は直前の画面に対する差分 |
| 4〜7 | データ長。リトルエンディアンで形式 1 は最大 92,160、形式 2 は最大 1,179,648 |
| 8〜11 | 接続内の通し番号。リトルエンディアンで 1 から開始 |

圧縮時は走査順に画素を並べます。16 ビットのリトルエンディアンの下位 14 ビットに画素数から 1 を引いた値を入れます。上位 2 ビットが 0 ならその数の RGB 画素、1 なら繰り返す RGB 1 色を続けます。2 は差分時のみ使え、前回の画素をそのまま残します。3 は不正です。圧縮後の方が大きくなる場合はその画面だけ RGB24 に切り替えます。受信側はサイズ、順序、全画素の充足を検査します。通信は認証済みの SSH 転送を前提とします。

`tools/host && tools/unit && tests/pointer && tests/updates && tests/browser` で、独立した C の受信処理による全画素比較と、無圧縮・差分・再接続を検査します。画面の内容によって送信量は異なります。追加のメモリは送信側で最大 2 画面分の領域で、片方は直前の画面、もう片方は圧縮済みデータです。

### 広い画面のプロトコル

`build/inchiki --desktop-wide LEFT.exe RIGHT.exe` は 512×384 のクライアント領域を 2 個使う。表示仲介の全コマンドでは `build/seat --wide serve` のようにコマンド名の前に指定する。両側の PE はこの寸法でウィンドウを作る必要がある。既定の 160×96 の PE は従来どおり起動する。ブラウザーは接続の先頭で形式を判別し、接続中の寸法変更を拒否する。端末では片側表示で縦横 4 画素ごと、全体表示で 8 画素ごとに標本を取る。

4 バイトのポインター入力は先頭が 0x80（左）または 0x81（右）。2 バイト目の下位 4 ビットが動作、ビット 4〜5 が X の上位、ビット 6〜7 が Y の上位。残る 2 バイトは順に X と Y の下位 8 ビット。画面内の座標だけを受け付ける。文字入力は独立した従来の形式を維持する。[入力テスト](../tests/input.c) は右下端から別領域にドラッグ中の捕捉を確認し、[領域テスト](../tests/dirty.c) は両サイズで矩形の加減算と画素ごとの結果を比較する。

### 日本語メモ「文机」

長文を入力するときは起動側で `build/seat --wide --interactive serve` を使います。ビューアーのコマンドは同じです。既定では通算 100 万命令が先に上限に達し得ます。対話指定では外部入力に応じて上限内で処理枠を補充し、仲介側の期限を 15 分にします。早めに保存してください。[通算上限](design.md#対話時の資源上限) を適用し、期限や CPU 制限で停止したセッションの自動再開はできません。

起動例の `tests/buttons` を `tests/folio` に置き換え、`build/seat` の全操作に `--wide` を付けます。左右とも [PE](../tests/folio/SHA256SUMS) が表示、文書管理と入力処理を行います。1 セッションに 1 個の仮想ディスクがあり、両側で「文机」フォルダーを共有します。

1. 左で「東京の予定」を入力します。Enter で改行できます。画面の入力欄を使う場合は確定後に「そのまま送信」を押します。
2. 左で「保存」を押すと「メモ01.txt」が両側の一覧に現れます。右でファイル名を押して開きます。「更新」で一覧を取り直せます。
3. 文字をドラッグして「コピー」を押し、反対側で挿入位置を押して「貼り付け」を選びます。選択なしのコピーでは全文が対象です。「元に戻す」は直前の編集 1 回分です。
4. 右で文書を編集し、保存します。左で編集してから保存すると内容の不一致を検出します。左のコピーを残したいときは全文をコピーし、「新規」で確認後に貼り付けて保存します。再読込はタイトルまたは F3 を押します。未保存の編集を破棄するには同じ操作を繰り返します。
5. 終了は両方の「終了」を選びます。変換や編集の途中は先に確定と保存をしてください。再起動時は `--create-state` を繰り返さず、前回のファイルを `--state` で開きます。

この試験アプリの本文は改行を含めて最大 960 文字、基本多言語面の一部です。ファイルは UTF-16LE、BOM あり、改行は CRLF。一覧はこのアプリの番号付き文書のみを対象に 8 件ずつ表示します。ディスク上限の 16 件にはディレクトリと他のファイルも含めます。ソフトラップ、縦方向のカーソル移動、途中でのサイズ変更、実 Windows のフォントと IME の組合せには追加の検証が必要です。

`tests/folio-ui` は Web 転送で順に入力して、直接の P6 出力から採取した[全画面ハッシュ](../tests/folio/frames.sha256)を照合します。画像は `build/folio-check` に残ります。[独立した検査](../tests/dirunit.c)で状態ファイル内の文書名と各バイトを比較します。転送データに認証情報を含むため、試験は専用の一時ディレクトリ内で起動ごとに新しいパイプを開きます。

### 表示仲介内の転送

`seat --wide serve` はブローカーから表示仲介までの専用パイプに [IBR1](../src/rows.h) を使う。直前に公開した左右の画面を別々に追跡し、送信元の領域に限り各行で先頭と末尾の変化の間を 16 バイト単位で送る。受信側は通し番号、所有側、長さ、行の順序、範囲を確認してから反映する。最大 591,376 バイト、変化なしは 16 バイト。片側が途中まで描いた内容は相手の更新で表示されない。

外部の `--desktop-wide`、`snapshot` と `attach` は従来どおり 1,179,664 バイトの P6 を返し、ブラウザー向けの画面転送にも変更はない。ブローカーと表示仲介は同じ版を使う。[受信テスト](../tests/rows.c) は破損した末尾で直前の画面が変化しないことも検査する。`tests/rowstream` で実際に流れたバイト数を取得できる。手元の x86-64 で「新規」の押下・解放はそれぞれ 5,952 バイトだった。ボタンとフォントに依存する値であり、全面更新や外部通信の帯域には適用できない。

## 2 本のパイプで離れた表示仲介につなぐ

Linux の管理端末で動く `seat import` は、標準入力から上記の IB 画像列を受け取り、専用の Unix ソケット `display` を公開します。表示用の `seat web` や `seat terminal` をそのまま接続できます。標準出力は入力レコード専用です。実行側の `seat export` は 2 本のパイプを逆向きに使い、1 画面目を単独で復元できる形で送ります。両端で同じ版と画面サイズを使います。

[Pod を開始](deploy.md#同じ-pod-で-2-種類の-pe-を操作する)し、ほかの端末を切断してから、管理端末の Bash で次のように接続します。`NS` と `pod` は起動に使ったものです。権限を確認した管理者が [kubectl exec v1.38](https://kubernetes.io/docs/reference/kubectl/generated/kubectl_exec/) を使用します。TTY を付けたり標準エラーを混ぜたりしないでください。

```bash
source tools/workspace-env || exit 1
set -euo pipefail
umask 077
dir=$(mktemp -d)
printf '%s\n' "$dir"
mkfifo "$dir/keys" "$dir/pixels"
kubectl -n "$NS" exec -i "$pod" -c runtime -- /seat --wide export /exchange/private \
    <"$dir/keys" >"$dir/pixels" &
transport=$!
build/seat --wide import "$dir" >"$dir/keys" <"$dir/pixels" &
receiver=$!
ready=
for _ in {1..300}; do
    if [[ -S $dir/display ]] && build/seat --wide ready "$dir" 2>/dev/null; then ready=yes; break; fi
    kill -0 "$transport" "$receiver"
    sleep 0.05
done
[[ $ready == yes ]]
build/seat --wide web "$dir" 8841
```

手元から管理端末の `$dir/web` に冒頭と同じ SSH 転送でつなぎます。管理端末だけで試す場合、`web` の行で `build/seat --wide terminal "$dir"` も使えます。閲覧を閉じても `import` と `export` は動き、再接続した人には最後の完成画面を返します。保存後に両方の PE を閉じてから `wait "$transport"` と `wait "$receiver"` で終了を確認します。通信だけを切る場合は起動した `kubectl` ジョブを終了し、Pod 側の接続解放を確認して、新しい専用ディレクトリから接続し直します。不要になった FIFO と専用ディレクトリは片付けてください。

- パイプ自体に認証・暗号化機能はありません。管理端末、API サーバー、転送路と端点を信頼する試験です。顧客に管理用の秘密情報や Pod への直接アクセスを渡しません。
- [受信処理](../src/restore.h)は長さ、解像度、連番、各レコードと総画素数を検証してから前の画面に反映します。入力の待ち行列は 1 レコードだけです。書き込み待ちにも画像受信を続けます。中継で [SIGPIPE をブロック](https://man7.org/linux/man-pages/man2/sigprocmask.2.html)し、[パイプ](https://man7.org/linux/man-pages/man7/pipe.7.html)のエラー時にソケットを片付けます。強制終了では残る場合があります。Linux v6.12 の [x86-64](https://github.com/torvalds/linux/blob/v6.12/arch/x86/entry/syscalls/syscall_64.tbl) と [asm-generic](https://github.com/torvalds/linux/blob/v6.12/include/uapi/asm-generic/unistd.h) の番号を確認しました。
- `tools/host && tools/unit && tests/tunnel && tests/folio-ui tunnel` で同じホスト上のパイプ、実プロセス、Unix ソケットを使います。切断時の編集中の画面、ポインタの解除、再接続と保存内容を検査します。実際の kubectl、SSH、ユーザーのブラウザーを通した動作と遅延は未検証です。

### キーボードで選択、移動、保存する

上記の文机を直接起動するとき、`tests/folio` の部分を `tests/shortcuts` に置き換えます。ゲストの [専用ビルド](../tests/shortcuts/SHA256SUMS) は `tools/folio-probe shortcuts` で生成しました。既存のインストーラーには従来版が入っています。画面内の左右どちらかを選び、手元の IME を英数にします。

| 入力 | 文机での動作 |
|---|---|
| Ctrl+Home、Ctrl+End | 文書の先頭と末尾に移動 |
| Shift+矢印、Home、End、PageUp、PageDown | 選択範囲を伸縮。Ctrl+Shift+Home と Ctrl+Shift+End は文書の端まで |
| Ctrl+A、Ctrl+C、Ctrl+X、Ctrl+V | 全選択、コピー、切り取り、貼り付け。切り取りは範囲を選択しコピーに成功したときのみ |
| Ctrl+S、Ctrl+Z、Ctrl+N | 保存、直前の編集を戻す、新規。ブラウザーが優先して処理する場合は画面上のボタンを使います |
| マウスホイール | ポインターのある側を 3 行ずつスクロール。選択範囲とカーソル位置は維持 |

クリップボードはセッション内の 2 本で共有します。手元の OS のクリップボードは読み書きしません。ブラウザーの入力欄や他のウィンドウにショートカットを送る機能はありません。

[UI Events、2026-02-21 作業草案](https://www.w3.org/TR/uievents/) の KeyboardEvent と WheelEvent を使います。画面にフォーカスがある間だけ、トラックパッドの縦移動を左右別に累積し、1 イベントで最大 1 目盛り送ります。ズーム操作中のホイールは転送しません。ポインターの動作 8 が上、9 が下です。キーの組み合わせは先頭を左 0xd0、右 0xd1 とし、2 バイト目は Shift が 1、Ctrl が 2 のビット和、3 バイト目が仮想キー、4 バイト目は 0 です。連続したマウス移動の間引きにキーは含めません。

`tools/host && tools/unit && tests/key-input && tests/folio-ui shortcuts` で再現できます。短い入力列を含む画面のハッシュに加え、14 行の文書をスクロールし、全選択して相手側に切り取りと貼り付けをした後のスクロールバーの画素を確認します。

### 重なる窓で文机を操作する

[起動](#起動) の手順 1 で次を使います。手順 2 と 3 は同じです。`serve` と `web` の両方に `--workspace` を指定します。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/session.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/panels/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/session.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 奥にある x64 の窓をクリックして手前に出します。見出しのアプリ名をドラッグして移動できます。見出しを右クリックすると初期位置に戻ります。ドラッグ中に切断した場合は操作開始時の位置に戻ります。
2. 日本語の本文を入力し、Ctrl+S で保存します。ARM64 の窓にある文書名をクリックするともう一方のプロセスで同じファイルが開きます。上記のキー操作も使えます。画面の拡大と入力先は独立です。
3. 終了時は各窓で保存してから「終了」を押します。接続を閉じたあとサーバー側で `wait "$relay"` を実行します。同じ保存先を再利用する場合は `--create-state` の行を省きます。文書は残り、窓の位置は初期値に戻ります。

[2 本の固定 PE](../tests/panels/SHA256SUMS) は `tools/folio-probe panels` で生成。表示接続の応答ヘッダー `X-Seat-Layout: workspace` でブラウザーに可動モードを通知します。左右の入力先ボタンは隠れ、最後にクリックした窓にキーと確定文字が届きます。実際の送信先は仲介側が判定します。

#### 可動モードの転送量

`seat --workspace serve` は内部で `--workspace-rows` を使い、1 行ずつ合成した画素を前回の表示と比較します。[IBR1](../src/rows.h) の領域値 2 は画面全幅です。1 行に 192 ブロックまで許し、1024×384 の全画面を 1 回で確定します。左右固定用の領域値 0、1 は可動モードで受け付けません。外部の `inchiki --workspace` と `seat --workspace snapshot` は通常の P6 を出力します。

手元の x86-64 で `tests/rowstream` を実行。比較する全画面 P6 は毎回 1,179,664 バイトです。表は仲介プロセス間のパイプに限った実測です。起動順や変更範囲で値が変わります。

| 操作 | 転送バイト数 |
|---|---:|
| 初回表示 | 1,181,200 |
| 空文書の先頭で Home | 16 |
| x64 の窓を手前に移す | 99,632 |
| その窓を右へ 460、下へ 51 画素移動 | 960,480 |
| A を 1 文字入力 | 23,528 |

### 文節ごとに変換候補を選ぶ

[可動ウィンドウの手順](#重なる窓で文机を操作する) の `tests/panels` を `tests/choices` に替えます。`tools/folio-probe choices` で作成した[共通の試験 PE](../tests/choices/SHA256SUMS) を使います。入力中の文書、候補の位置、押下状態と画面はゲストが管理します。

1. x64 の窓の本文をクリックし、半角で `kyouhatenki` を送ります。空白で「今日は天気」に変換すると、下線が付いた文節の読みと候補が出ます。
2. 「キョウ」をクリックし、右矢印を 2 回押して「天気」に移ります。数字の 3 で「てんき」を選びます。上下矢印でも候補を送れます。
3. Enter で「キョウはてんき」を確定します。Ctrl+S で保存し、ARM64 の窓で「メモ01.txt」を開きます。Esc は変換中の取り消しです。候補を押したまま切断すると、再接続時に押下が解除され、変換を続けられます。

候補の順位や読みは試験用の小さな辞書に依存します。端末の IME で確定済みの文字を入力したい場合は「そのまま送信」を使います。

### 「ことづて」で日本語の短文をやりとりする

[起動](#起動) の手順 1 を次のコマンドに替え、同じ手順で接続します。左右のプロセスは同じセッションに属します。両方の窓を操作できる一人用の試験です。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/postcard/{x86_64,aarch64}.exe fonts/IB16.ibf &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 左の入力欄をクリックします。半角の `nihon` をキー入力し、空白で「日本」に変換して Enter で確定します。端末の IME で「からおはよう」を追加する場合はビューアーから確定文字を送ります。
2. 「送信」を押し、右の窓に届くことを確認します。送信を押したまま窓の外へ移し、そこで離すと送信を取り消せます。
3. 右から返信します。変換中の文字がないときは Enter でも送信できます。2 通届いたら、左の入力欄にフォーカスを置いてホイールで前の 1 通と最新の 1 通を切り替えます。
4. Esc で両方を閉じます。本文は各 22 文字までで、サロゲートを含む短文には対応していません。切断中は同じプロセスが保持し、プロセス終了時に履歴は消えます。

`tools/host && tools/unit && tests/folio-ui postcard` で HTTP とローカルソケットを通した入力、再接続、画像の一致を再試験できます。

### 片方の「ことづて」で CP932 を使う

上の `tests/postcard/{x86_64,aarch64}.exe` を `tests/post932/x86_64.exe tests/postcard/aarch64.exe` に替えます。反対の組み合わせは `tests/post932/aarch64.exe tests/postcard/x86_64.exe` です。どちらも同じ Linux ホストで動かします。

[CP932 版](../tests/post932/bridge.h) では親ウィンドウの作成、メッセージループ、文字の計測と描画に ANSI API を使います。子の入力欄と、両プロセス間で取り決めた本文データは UTF-16 です。両者の受け渡しを確かめるため、変換候補の確定後と返信後に左右の表示を比較します。履歴の永続化はありません。

`tools/host && tools/unit && tests/folio-ui post932` は 2 配置で再接続を含む 19 画面ずつを検査します。両方 CP932 の試験は `tests/postcard-stream build/inchiki x86_64 post932 post932`。どちらも同梱済みの自作 PE を使い、再生成しません。実ブラウザーの挙動は別に確認します。

### 注文票で標準コントロールを操作する

[起動](#起動) の手順 1 で次のコマンドを使います。手順 2 と 3 は同じです。Ubuntu で 1 セッションを起動し、1 人で [東京店と大阪店](../tests/form/client.c) を操作します。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/orders.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/form/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/orders.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 左が東京店の x64 版、右が大阪店の ARM64 版です。東京店で品名をクリックし `nihon` をキー入力して空白、Enter の順で「日本」を確定します。「茶」はビューアーから確定文字として送信できます。
2. Tab で個数に移り、`4` を入力します。もう一度 Tab を押して右矢印で「配送」を選び、「至急」にチェックを入れます。「保存」または Ctrl+S で東京店の下書きを保存し、「送信」で大阪店へ渡します。
3. 左で「コピー」、右の品名をクリックして「貼り付け」を使います。文字を選択していない場合、このアプリのコピーボタンは品名全体を選択します。個数を `12` にし、大阪店でも「保存」「送信」を試します。右の下書きと左の下書きは別ファイルです。
4. 変換していない状態で Esc を押すと両方の窓が閉じます。端末の `web` を Enter で終了し、`wait "$relay"` で回収します。保存後は同じ `dir` で `serve` と `web` のみ再実行します。下書きが開き、受信欄は空から始まります。

品名は BMP の文字で最大 18 符号単位、個数は 1～99。実データを扱う注文システムではありません。自動試験は `tools/host && tools/unit && tests/folio-ui form` で実行し、再起動後に両方向へ送った画面を `build/folio-check/form-again.ppm` に保存します。

[キーボード操作を USER32 に任せる版](../tests/formnav) も試せます。上の `tests/form` を `tests/formnav` に替えます。Tab、矢印、Enter、Esc を処理する `IsDialogMessageW` がメッセージを消費したら、アプリ側で二度目の配送をしません。自動試験は `tools/host && tools/unit && tests/folio-ui formnav` で、元の版と同じ画像と保存データを検査します。

[PE のダイアログ定義を使う版](../tests/formdlg/app.rc) は窓の中に編集欄 2 個、ボタン 9 個、表示欄 4 個を作ります。上の 2 ファイルのパスをまとめて次のいずれかに替えて起動します。4 版は同じ保存形式で、対向の店の窓を検索して注文を渡します。左右に同じ版を指定してください。

| パス | メッセージ処理 | 動作確認 |
|---|---|---|
| `tests/formnav/{x86_64,aarch64}.exe` | アプリが窓を作り、キー処理を USER32 に依頼 | `tests/folio-ui formnav` |
| `tests/formdlg/{x86_64,aarch64}.exe` | CreateDialogParamW で窓を作り、アプリが入力を取得 | `tests/folio-ui formdlg` |
| `tests/formmodal/{x86_64,aarch64}.exe` | DialogBoxParamW が入力を取得。Esc で両店舗が EndDialog を呼ぶ | `tests/folio-ui formmodal` |
| `tests/formreview/{x86_64,aarch64}.exe` | 保存前に MessageBoxW で選択。キャンセルすると注文票の編集に戻る | `tests/folio-ui formreview` |

[保存確認版](../tests/formreview/review.h) は品名を入力して Ctrl+S または「保存」を押すと、店舗名と内容を表示します。最初は「キャンセル」が選択されています。「はい」でファイルを更新し、「いいえ」で今回の変更を破棄します。Esc は確認中なら編集に戻り、注文票の画面なら両店舗を閉じます。アプリは注文票と確認画面を順番に開きます。別の窓を所有したままのモーダル表示は未対応です。

`tests/review-tenants` は 2 セッションで「煎茶」と「抹茶」を別々に注文し、片方の選択を保持したままもう一方でキャンセルします。別セッションの接続情報で操作できないこと、切断と再接続、独立した 4 ファイルへの保存、起動順を変えた復元と送受信を確認します。

`tools/host && tools/unit && tests/form-tenants` で 2 つの注文票のセッションを同時に試せます。双方で同じアプリを操作し、コピーした品名、伝票の送受信、再起動後の内容が独立していることと、相手の資格情報で操作できないことを検査します。[試験範囲と結果](results.md#注文票を別セッションで同時使用)

同じ試験を別の版で走らせる場合は `tests/form-tenants tests/formnav`、`tests/form-tenants tests/formdlg`、`tests/form-tenants tests/formmodal` のいずれかを使います。許可した各版のハッシュ一覧をリポジトリから読み、別ディレクトリに置いた PE を渡す場合は従来版の一覧を維持します。

### 仕分け箱で文書を移動する

[起動](#起動) の手順 1 で次を使います。初回に `--prepare` で 8 件の UTF-16LE 文書を作ります。既存の保存先で再開するときは `dir` に前回のディレクトリを指定し、`build/seat` の行から実行してください。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/tray.ibs"
build/inchiki --state "$dir/tray.ibs" --dll tests/tray/x86_64/IBCatalog.dll \
  --args --prepare tests/tray/x86_64.exe
build/seat --workspace --interactive --dll tests/tray/x86_64/IBCatalog.dll \
  --peer-dll tests/tray/aarch64/IBCatalog.dll serve "$dir" build/inchiki \
  tests/tray/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/tray.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 接続後、左の「受信」で文書を選ぶと、ファイルから読み込んだ担当と内容が表示されます。End、Shift+↑ で 07 と 08 を選んで Enter を押します。
2. 右の「保管済み」に移動した 07 を選びます。いったん切断し、同じセッションに接続して内容を確認します。
3. 左の先頭から 3 件目までドラッグして「保管する」を押します。右の 02 を選んで「受信に戻す」を押します。再読込はボタンと F5 で行えます。
4. Esc で両方を閉じ、端末で Enter、`wait "$relay"` の順で終了します。再開後に左で 02、右で 03 を開くと、左に「営業部」、右に「広報室」が表示されます。

[アプリ](../tests/tray/client.c) は [専用 DLL](../tests/tray/catalog.c) が列挙する固定の 8 文書のみを扱います。複数選択の移動は各ファイル単位で、失敗した場合は一覧を読み直し、未移動がある旨を表示します。

### インストールした仕分け箱を再開する

次の例では x64 のセットアップが ARM64 の子を起動します。両方の EXE と DLL はセッションに保存します。毎回、同じ 4 ファイルを照合用に指定してください。[照合の範囲と制限](design.md#保存先に置いた-dll-の照合)。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
build/inchiki --create-state "$dir/tray.ibs"
build/inchiki --state "$dir/tray.ibs" --args --launch-arm64 \
  --peer-image-dir 仕分けARM --peer-dll tests/tray/aarch64/IBCatalog.dll \
  --volume-child tests/traysetup/x86_64.exe tests/tray/aarch64.exe
```

同じ端末で次を実行し、表示されたローカルの URL を開きます。文書を選んで移動する操作は上記と同じです。Esc で両方を閉じ、端末で Enter を押します。再開時にはこのブロックだけを再実行します。

```bash
build/seat --workspace --interactive --installed \
  --image-dir 仕分け64 --dll tests/tray/x86_64/IBCatalog.dll \
  --peer-image-dir 仕分けARM --peer-dll tests/tray/aarch64/IBCatalog.dll \
  serve "$dir" build/inchiki tests/tray/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/tray.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
wait "$relay"
```

終了後に `build/inchiki --state "$dir/tray.ibs" --args --verify tests/traysetup/aarch64.exe` で検査できます。削除するときは `--verify` を `--remove` に替えます。文書はボリュームに残ります。

### 配送手配で一覧から選ぶ

[起動](#起動) の手順 1 で次のコマンドを使い、手順 2 と 3 で接続します。2 店舗は同じセッション内でやりとりします。すべて架空の料金です。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/shipping.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/dispatch/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/shipping.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 左の東京店で配送先を「名古屋」にします。一覧で選ぶ前に一度切断して再接続すると、選択途中から操作を続けられます。
2. Tab で次の欄へ進み、F4 で一覧を開きます。矢印キーと Enter で「速達便」を選び、箱を「中箱」、時間を「午前中」にします。合計は 980 円です。Ctrl+S で保存して「送信」を押します。
3. 右の大阪店では「札幌」「冷蔵便」「大箱」「18～20時」を選び、「保存」「送信」を順に押します。反対側に届いた選択内容を確認します。受信しても自分の選択は変わりません。
4. 一覧を開いているときは Esc で閉じます。一覧が閉じた状態で Esc を押すと両方のアプリを終了します。端末の `web` を Enter で終了し、`wait "$relay"` で回収します。同じ `dir` で `serve` と `web` をもう一度起動すると店舗ごとに保存した配送票が開きます。

自動試験は `tools/host && tools/unit && tests/dispatch-files && tests/folio-ui dispatch` で実行します。双方が受信した画面は `build/folio-check/dispatch-reply.ppm` にあります。

`tools/host && tools/unit && tests/dispatch-tenants` では 2 セッションで同名の 2 店舗を開きます。[別の配送先と接続情報を取り違えないかの検査](results.md#配送先を別セッションで同時に選択) と [Kubernetes 用の生成手順](deploy.md#注文票とことづて) があります。

## 絵工房で小さな BMP を作る

[東京店の x64 と大阪店の ARM64](../tests/stamp) を一緒に起動する。空の専用ディレクトリを作り、最初の端末で次を実行する。呼び出し元の端末に表示される認証情報は共有しない。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
echo "$dir"
build/inchiki --create-state "$dir/atelier.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/stamp/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/atelier.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 東京店の色見本で黄色を選び、左上のマスをいくつか塗る。左端のクリーム色は仕上がり表示では透明になる。押したまま移動すると、受け取った各点が塗られる。速いドラッグで移動イベントがまとまると間のマスが抜けることがある。連続した線を補間する機能はない。
2. 「戻す」または Ctrl+Z で直前の操作を 1 回取り消す。「保存」または Ctrl+S で店名ごとの `絵.bmp` を保存する。保存時は編集枠やプレビューの背景は入らない。
3. 「送信」で大阪店に届ける。大阪店はプレビューを確認してから「取り込む」を押す。色を加え、保存して送信すると東京店にも届く。受信しただけでは編集内容は変わらない。
4. ブラウザーを閉じ、同じセッションに再接続する。Esc で両ウィンドウを閉じてから Web の中継を終了し、`wait "$relay"` で終了状態を確認する。もう一度、同じ `dir` を使って上の `serve`、`relay=$!`、`web` の 3 行を実行する。両店で個別の保存内容が戻り、受信箱と取り消し履歴は空になる。

`tools/unit && tests/stamp-files && tests/folio-ui stamp` で再現する。各店のファイルをそのまま Windows の別アプリで開く試験や、任意の BMP の持ち込みには対応していない。

## 回覧板で連絡をやり取りする

自作 [回覧板](../tests/courier) を専用のセッションで起動する。中継とブラウザーの接続方法はこの文書の冒頭を参照。認証情報を共有しない。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
echo "$dir"
build/inchiki --create-state "$dir/board.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/courier/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/board.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 東京店の下書き欄に「明日の打ち合わせ」と入力し、Ctrl+S で保存する。大阪店に「午前十時です」と入力しておく。各欄は改行なしの BMP 文字 20 字まで。
2. 東京店で「送信」を押すか Ctrl+Enter を使う。大阪店の下書きを残したまま受信欄に新着が出る。ブラウザーを閉じてつなぎ直すと同じ画面に戻る。
3. 大阪店の「確認」を押す。東京店の送信欄が「確認済」に変わる。大阪店から返信して東京店で確認する。
4. Esc で終了し、中継を停止して `wait "$relay"` で終了状態を確認する。同じディレクトリで `serve` から再実行すると、各店の最後の送受信、確認番号、下書きが戻る。

各店は一時ファイルに書き、フラッシュ後に `MoveFileExW` で置き換える。2 店間の更新は一括で確定しない。片方の異常終了時の再送や履歴、故障時の永続性は未対応。`tools/desktop-plan fixtures courier` で 2 本をまとめた ConfigMap を生成できる。

## 通信モニター

左の x64 と右の ARM64 で同じ Windows アプリを動かす。IPv4 は 127.0.0.1、IPv6 は ::1 のセッション内通信を使う。外部への疎通や VPN は試験しない。配布物からの操作は [RDP](rdp.md) を参照。ソースからブラウザー用に起動する例を示す。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
build/inchiki --create-state "$dir/net.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/traffic/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/net.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
wait "$relay"
```

左の「24 B」を押すと右の受信欄に 24 B が出る。右で IPv6 を選び「1 KiB」、左で「256 B」を押す。双方の「全体の送信量」が 1,304 B になり、直近 3 件の送受信の向きが左右で逆になる。ウィンドウにフォーカスがあるときは 4 / 6 キーで経路、1 / 2 / 3 キーで送信サイズを選べる。切断と再接続では履歴が残り、セッションを終了して起動し直すと履歴と通信量はゼロに戻る。保存領域への書き込みは行わない。

## 共有書庫で同じ文書を開く

[共有書庫](../tests/shelf) は東京店と大阪店が専用ボリューム上の同じ文書を開く。接続と認証の手順は冒頭と同じ。両店は一人の利用者のセッション内にある。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
echo "$dir"
build/inchiki --create-state "$dir/shelf.ibs"
build/seat --workspace --interactive serve "$dir" build/inchiki \
  tests/shelf/{x86_64,aarch64}.exe fonts/IB16.ibf --state "$dir/shelf.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 東京店で文書名に「予定」、Tab で本文に「来週の会議」と入力し、「保存」を押す。大阪店の一覧に「予定」が現れる。
2. 大阪店で行を選んで「午後三時から」に書き替え、保存せずに東京店へ移る。東京店で本文を「午前十時から」に変更し、「保存」を押す。大阪店には編集中の本文と「他の操作で変更あり」が表示される。この状態でブラウザーを閉じて再接続できる。
3. 大阪店の「保存」は競合を報告する。文書名を「控え」に変え「別名保存」を押す。「返信」に「改名」し、「保管」すると、東京店の「保管済」からも開ける。
4. Esc で両方を終了し、中継を止めて `wait "$relay"` で終了状態を確認する。同じ場所で `serve` から再開し、「保管済」で「返信」を選び「戻す」を押す。両店の「書庫」に予定と返信がそろう。

この試験 PE のキー割り当ては Ctrl+S で別名保存、Ctrl+Shift+S で保存。F5 は再読込、Ctrl+N は新規。編集中の再読込と新規はもう一度同じ操作をすると編集を破棄する。Esc は未保存の入力を破棄する。閲覧中の文書に外部の更新があれば、一覧だけを自動更新するので、本文は再読込で確認する。

書庫と保管済は各 6 件。文書名はかな、漢字の一部、英数字、ハイフン、下線の 8 文字まで。本文は改行を含まない基本多言語面の 13 文字まで。`共有書庫` とその下の `保管` フォルダーで、接頭辞 `文-` と拡張子 `.txt` を付けた UTF-16LE のファイルを使う。既存の任意ファイルの取り込みや定期バックアップは未対応。

## 仕事の流れ

[この試験アプリ](../tests/kanban/client.c) では、同じセッションに x64 版と ARM64 版を交互に並べます。用意するファイルは [2 本](../tests/kanban/SHA256SUMS) です。画面は 1024×384 で、1 つの窓は 236×344 です。ブラウザーの接続と認証は冒頭の手順に従います。

```bash
source tools/workspace-env || exit 1
tools/host
(cd tests/kanban && sha256sum -c SHA256SUMS)
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/work.ibs"
build/seat --workspace --interactive \
  --extra-window tests/kanban/x86_64.exe --extra-window tests/kanban/aarch64.exe \
  --process-args 1 1 --process-args 2 2 --process-args 3 3 --process-args 4 4 \
  serve "$dir" build/inchiki tests/kanban/{x86_64,aarch64}.exe \
  fonts/IB16.ibf --state "$dir/work.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

1. 「受付」の入力欄に「伝票の確認」と入力して Enter を押します。「急ぎ」で優先度を変え、「送る」で隣に渡します。
2. 「準備」でカードを選び、「送る」を押します。次に「確認」で「送る」を押すと「完了」に届きます。「戻す」で 1 工程戻せます。
3. 「準備」の入力欄で「東京店へ連絡」を入力し、追加する前にブラウザーを切断します。同じセッションに接続すると入力途中の文字が残ります。
4. 確定したカードを保存したまま終えるには Esc を押します。中継を終了して `wait "$relay"` で終了を確認します。同じ `dir` で `build/seat` から再開すると、確定した一覧と優先度が戻ります。未確定の入力と選択位置はプロセス終了で消えます。

各工程は 4 件、1 件は基本多言語面の 8 文字までです。↑↓ で行を選び、Ctrl+→ で次、Ctrl+← で前、Ctrl+U で「急ぎ」を切り替えます。削除は同じ項目で「削除」「確定」の順、または Ctrl+D を 2 回押します。入力欄横の「英字」でゲストのかな入力を切り替えます。

`--process-args` の最初の数字は起動順、続く文字列は PE 自身が解釈する引数です。`serve` に渡す 2 本の後ろに `--extra-window` の指定順で追加します。起動順と役割をまとめて反転する [テスト](../tests/kanban/exercise.sh) で、窓の位置が起動順に依存しないことを確認できます。

#### 保存先から同じ 4 窓を開く

空の専用ボリュームで [試験用インストーラー](../tests/deskpack/setup.c) を実行します。次の例では x64 版で作成し、ARM64 版で全ファイルを検査します。CPU の組み合わせを逆にしても同じ配置です。

```bash
source tools/workspace-env || exit 1
tools/host
for suite in deskpack kanban; do (cd "tests/$suite" && sha256sum -c SHA256SUMS); done
dir=$(mktemp -d)
build/inchiki --create-state "$dir/work.ibs"
build/inchiki --state "$dir/work.ibs" tests/deskpack/x86_64.exe
build/inchiki --state "$dir/work.ibs" --args --verify tests/deskpack/aarch64.exe
build/seat --workspace --interactive --installed \
  --extra-window tests/kanban/x86_64.exe --extra-window tests/kanban/aarch64.exe \
  --process-image-dir 1 仕事の流れ --process-image-dir 2 仕事の流れ \
  --process-image-dir 3 仕事の流れ --process-image-dir 4 仕事の流れ \
  --process-args 1 1 --process-args 2 2 --process-args 3 3 --process-args 4 4 \
  serve "$dir" build/inchiki tests/kanban/{x86_64,aarch64}.exe \
  fonts/IB16.ibf --state "$dir/work.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

上と同じ手順で終了し、次回は同じ `dir` で `build/seat` 以降を実行します。`--installed` では全プロセスについて保存された PE を引数の承認用ファイルと 1 バイトずつ照合します。別の保存先の PE や別の窓の DLL を自動で検索することはありません。

停止後に `build/inchiki --state "$dir/work.ibs" --args --remove tests/deskpack/aarch64.exe` を実行すると、インストーラー自身が 10 ファイルを確認してから削除します。確定済みのカードは HKCU に残ります。再インストールには元のボリュームを使い、`--create-state` を省きます。専用の 5 ディレクトリはアプリ用です。検査後に削除操作の途中で失敗した場合の原子的な復旧には未対応です。

### 隠れた窓を前に出す

`--workspace` の「次の窓」「前の窓」または Alt + PageDown・PageUp で、完全に重なった窓にも移れます。順序は起動順です。拡大していた場合は全体表示に戻ります。文字の変換中、ドラッグ中、キーの自動反復時はキーボードから切り替えません。固定区画ではこの操作を使えません。

手前の窓を「最小化」「最大化」「元に戻す」で操作します。最小化した窓は「前の窓」「次の窓」で選ぶと復元します。すべて最小化したら「元に戻す」で先頭の窓を開けます。最大化したまま最小化した窓は、復元直後も最大化されています。元の大きさに戻すにはもう一度「元に戻す」を押します。アプリが操作を受け付けなかった場合はその状態を保ちます。固定サイズ前提の試験アプリでは余白の描画が不完全な場合があります。

新しく 1 MiB の保存先を作る例は `build/inchiki --volume-kib 1024 --create-state "$dir/work.ibs"` です。以後も同じ容量を `build/inchiki --volume-kib 1024 --state ...`、`build/seat --workspace --volume-kib 1024 --interactive --installed ... serve ...` のように指定してください。閲覧側の `web` には不要です。既定は 64 KiB です。既存の保存先に違う設定を与えても容量は変わりません。

### 机の付箋

[付箋アプリ](../tests/sticky/client.c) を起動順に x64、ARM64、x64、ARM64 で開く例です。手元の試験用で、操作方法と閲覧側の資格情報の扱いは上記と同じです。

```bash
source tools/workspace-env || exit 1
tools/host
(cd tests/sticky && sha256sum -c SHA256SUMS)
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/notes.ibs"
build/seat --workspace --interactive \
  --extra-window tests/sticky/x86_64.exe --extra-window tests/sticky/aarch64.exe \
  --process-args 1 1 --process-args 2 2 --process-args 3 3 --process-args 4 4 \
  serve "$dir" build/inchiki tests/sticky/{x86_64,aarch64}.exe \
  fonts/IB16.ibf --state "$dir/notes.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

各付箋は 4 行、1 行につき基本多言語面の文字を 11 文字まで入力できます。Enter と Tab で次の行、Shift + Tab で前の行に移動します。「保存」または Ctrl + S で、付箋ごとに一時ファイルを書き終えてから保存先を置き換えます。Ctrl + D で重要印、Ctrl + N で「重ねる」と「並べる」を切り替えます。重ねたまま Alt + PageDown で次の窓、Alt + PageUp で前の窓に移れます。変更の途中で切断してもセッションが生きていれば編集を続けられます。Esc で全付箋を閉じると未保存分を破棄します。中継の終了後に `wait "$relay"` を実行し、次回は同じ `dir` で `build/seat` から再開します。

最大化すると「内容の確認」が右に現れます。行をクリックすると左の入力欄に移ります。Ctrl + N では最小化した付箋も戻して一緒に配置します。`tests/sticky-ui` は実際の中継と HTTP 接続で 19 種の画像を照合します。ブラウザーの DOM とクライアント OS のキー処理は別途確認が必要です。

### 冬の予定表

[自作の予定表](../tests/almanac/client.c) は 2026 年 12 月と 2027 年 1 月を並べます。各月は独立した Win64 プロセスです。日付をクリックするとその月の選択が変わり、もう一方に件数を送り、両方の下端で合計を更新します。選択はメモリ内だけに保持します。

```bash
source tools/workspace-env || exit 1
tools/host
(cd tests/almanac && sha256sum -c SHA256SUMS)
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/calendar.ibs"
build/seat --workspace --interactive \
  --process-args 1 1 --process-args 2 2 \
  serve "$dir" build/inchiki tests/almanac/{x86_64,aarch64}.exe \
  fonts/IB16.ibf --state "$dir/calendar.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

このページの冒頭と同様、ループバック限定のビューアーを使います。タイトルをドラッグして窓を移動し、外周の 4 辺と四隅をドラッグしてサイズを変更できます。最小サイズはアプリ指定の 316×292 です。タイトル右側のボタンで最小化、最大化、復元、終了を行います。最小化した窓はビューアーで次の窓に切り替えて復元できます。ドラッグ中に切断すると直前の配置に戻ります。Esc か閉じるボタンで両方とも終了します。

`tools/host && tools/unit && tests/almanac-ui` で起動順と担当月を別々に入れ替え、4 通りで画面を照合できます。`tests/almanac/frames.sha256` のうち 18 枚がこの操作、残りの 13 枚が窓メニューの表示回帰用です。Windows の画素一致は別途比較が必要です。

### 予定表と日別メモ

[接続手順](rdp.md) の Linux 側で `tools/rdp-start new diary` を実行します。冬の予定表の 2 窓に加え、12 月と 1 月のメモが最小化した状態で開きます。予定表で選んだ日付はメモに連動しません。

1. 画面下の「次の窓」を 2 回押すと 12 月のメモです。左の一覧か前日と翌日のボタンで日付を選びます。F6 と F7 でも移れます。
2. 1 日に 4 行、1 行に最大 15 文字の範囲で入力します。Enter で行を移り、Ctrl+S または「月を保存」でその月をまとめて保存します。「保存済み」を確認してください。最大化すると記入日の先頭行を日付順に 8 日分まで表示します。
3. 入力欄で Ctrl+A、Ctrl+C を押し、「次の窓」で 1 月に移って Ctrl+V を押します。12 月は ARM64、1 月は x64 です。コピー先は同じデスクトップ内だけです。1 月側でも保存します。
4. 再接続で未保存の編集に戻れます。プロセスの終了前には両方の月を保存してください。Esc で 4 窓を閉じます。起動時の `RESUME` に続くコマンドで、最後に保存した各月の日付とメモを読み直せます。

直接の確認は `tools/host && tools/unit && tests/daybook-ui` です。画面を開く手順は上の予定表と同じで、`serve` の前に `--extra-window tests/daybook/aarch64.exe --extra-window tests/daybook/x86_64.exe --process-args 3 1 --process-args 4 2` を加え、専用の新しい保存先を使います。

### タイトルから窓を操作する

冬の予定表を開き、窓の左上をクリックするか、タイトル部分を右クリックします。キーボードでは Alt + Space を使います。手元の OS がこのキーを受け取る場合は、ツールバーの「窓メニュー」で同じ操作ができます。

- 上下キーで項目を選び、Enter で決定します。元のサイズに戻す R、移動 M、サイズ変更 S、最小化 N、最大化 X、閉じる C も使えます。灰色の項目では処理を実行しません。
- 移動は矢印、サイズ変更は矢印で辺を選んでから同じ軸で伸縮します。別の軸を追加すると隅を操作します。Enter で確定し、Esc で操作前の配置に戻ります。切断時にも入力の追跡を解除します。
- `tests/almanac-ui menu` はアイコン、右クリック、キーボード、再接続、移動、サイズ変更と取り消しを 4 通りの配置で照合します。既存の `tests/almanac-ui` はメニューを使わない操作を検査します。

### 交換カード

[交換カード](../tests/indexcards/client.c) は、同じセッションの 2 つの窓で日本語をやりとりする自作の Win64 アプリです。各窓のメニューや入力欄はそれぞれの PE が作ります。顧客間の共有や接続の試験は含みません。

```bash
source tools/workspace-env || exit 1
tools/host
(cd tests/indexcards && sha256sum -c SHA256SUMS)
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/cards.ibs"
build/seat --workspace --interactive \
  --process-args 1 1 --process-args 2 2 \
  serve "$dir" build/inchiki tests/indexcards/{x86_64,aarch64}.exe \
  fonts/IB16.ibf --state "$dir/cards.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

冒頭の手順でループバック限定のビューアーを開きます。ブラウザーや OS が F10 を先に使う場合は、メニューを直接クリックしてください。

1. 左の「海」に「海辺の朝」と入力。F10、V、A の順に押して小豆色を選び、F10、V、I で重要印を付けます。もう一度「表示」を開くと、ラジオボタンとチェック印が付きます。
2. F10、D で保存して送ります。「山」に届いたら、海の入力欄を編集し、F10、F、R で最後に保存した文面に戻します。「編集」から選択とコピーもできます。
3. 「山」に「山の夕方」と入力して「送る」をクリック。「海」の「取り込む」で相手の文面を自分の入力欄に移せます。読み直すと自分が保存した「海辺の朝」に戻ります。
4. 片方の「文書」から「終了」を選ぶと両方のプロセスが終了します。保存済みの文面を逆の ISA で開くには、同じ `dir` で `serve` の行を含む `build/seat` の部分だけを再実行し、`{x86_64,aarch64}` を `{aarch64,x86_64}` に変えます。`--create-state` は初回だけです。

1 通は BMP の文字 25 個までです。保存先には `海の手紙.dat` と `山の手紙.dat` があり、本文、色、重要印を 1 通 64 バイトで記録します。[保存処理](../tests/indexcards/store.h) は一時ファイルに書き、フラッシュして閉じ、置換に成功してから相手に `WM_APP+6` を送ります。相手は自身のファイルハンドルで読み直します。通知の送信成功は相手の受信確認を意味しません。

`tools/host && tools/unit && tests/indexcards-ui` は [24 場面の画面](../tests/indexcards/frames.sha256) を照合します。先に起動する PE と「海」の担当を独立に選んだ 4 通りで、切断時のメニュー解除、クリップボード経由の貼り付け、返信、保存先を引き継ぐ再起動までを試します。

### キーと右クリックで手紙を送る

上の起動例にある 2 か所の `tests/indexcards` を、ショートカット版では `tests/cardkeys`、右クリック版では `tests/cardpopup` に置き換えます。どちらも同じ 2 本の PE を両ホストで使います。新しい保存先で始める場合は [作業ディレクトリの設定](../tools/workspace-env) を読み込んでから `mktemp -d` でディレクトリを作ります。

| 操作 | キー |
|---|---|
| 保存、最後の保存内容を読む | Ctrl+S、Ctrl+R。保存前は読み直せません |
| 色を選ぶ | F10、V、C、P の順に押し、小豆は A、青緑は B |
| 重要印を切り替える | F4 |
| 保存して相手に送る、届いた文面を下書きにする | F5、F6 |
| 右クリック版で色と印を選ぶ | 入力欄の外を右クリック、または F2。上下と Enter でも選択できます |
| 右クリック版で本文を選択 | F3、A の順に押します |

画面にフォーカスを移して操作します。ブラウザーや OS がキーを受け取る場合はメニューバーから選択できます。右端の窓から階層を開くと、子メニューは空きがある左側へ開きます。Esc はメニューを取り消します。メニューがないときの Esc はセッションを閉じるので、先に保存してください。

```bash
source tools/workspace-env
tools/host && tools/unit
tests/indexcards-ui resources
tests/indexcards-ui popup
```

前者は [22 場面](../tests/cardkeys/frames.sha256)、後者は [19 場面](../tests/cardpopup/frames.sha256) を照合します。対応する画面は `build/folio-check` の PPM です。

### 転送経路の単体確認

外部ユーザーのいない専用の Linux 試験機で `tools/host && tools/unit && timeout 90 tests/browser-bridge` を実行します。入力は試験用の「ことづて」だけです。試験用の転送器は [IPv4 ループバック](https://man7.org/linux/man-pages/man7/ip.7.html) の空きポートを使い、専用ディレクトリの `web` に接続します。接続コードはパイプで渡します。別の Host を拒否し、配信したファイル、ユーザー入力後の 19 画面、切断と再接続を比較します。既存のセッションや共用サーバーに試験用の転送器をつないではいけません。手元のブラウザーで実際に試すときは冒頭の SSH 手順を使います。

### 実ページの表示と日本語メモの交換

専用の試験端末で `tools/host && tools/unit && tests/client-check` を実行します。`timeout 90 tests/browser-bridge --folio` では自作のビューアーで、左の x64 版に「東京の予定」と「午後三時に出発」を入力し、ローマ字を「日本」に変換して保存します。切断して再接続し、右の ARM64 版で左の文書を読みます。再接続前後を含む 7 回の画面照合と、プロセス終了後の UTF-16LE のファイル検査を行います。

[照合済みの比較用イメージ](licenses.md#閲覧側の比較機と配布の範囲) で `timeout 120 tests/browser-bridge --browser` を実行すると、実際に配信する HTML、CSS と JavaScript をブラウザーで開きます。接続コードは専用プロセスのパイプから読みます。スクリプトが同じフォームに日本語を入力し、キーボードイベントを発生させ、実際の画面上の座標に対してマウス操作を送ります。手元の OS の日本語 IME、自宅からのネットワーク、実モニターの色や表示速度は試験に含みません。

- [ページ操作](../tests/browser-page.js) では画面バッファーの RGB を [自作参照画像の SHA-256](../tests/folio/frames.sha256) と比較し、切断後に入力欄と画面が消去されたことも確かめます。参照画像は同じ自作アプリを使った直接描画の結果です。
- ローカル転送用の TCP ポートとブラウザー操作用のポートを一時的に使います。他の利用者のいるホスト、本番の接続コード、既存の利用者プロファイルでは実施しません。専用 VM 内のループバックで運用し、終了時に作業用プロファイルを削除します。提供時の `seat web` は引き続き私有ディレクトリの Unix ソケットだけを使います。
- [Marionette のプロトコル](https://firefox-source-docs.mozilla.org/remote/marionette/Protocol.html) と [ポート設定](https://firefox-source-docs.mozilla.org/remote/marionette/Prefs.html)、[WebDriver](https://www.w3.org/TR/webdriver2/)、[Canvas](https://developer.mozilla.org/en-US/docs/Web/API/CanvasRenderingContext2D/getImageData) と [digest](https://developer.mozilla.org/en-US/docs/Web/API/SubtleCrypto/digest) を 2026-12-27 に確認。操作側の権限をブラウザー内部の特権領域に切り替えません。
- [Landlock ABI 4](https://docs.kernel.org/userspace-api/landlock.html) 以降で、試験ごとの作業ディレクトリと `/dev/null` の外への書き込み用オープン等を制限し、TCP の許可ポートを指定します。ポート指定は宛先 IP の制約にはなりません。追加の seccomp で IP データグラムソケット生成を拒否します。読み取り全般や全ホスト通信を遮断する仕組みではありません。ゲストのネットワーク拒否は別途ランタイム内で適用します。

## 文書を開いて別のアプリで編集する

前述の試験用 Linux アカウントで次のように起動します。新しく作ったディレクトリを 1 台の試験デスクトップ専用にしてください。

```bash
source tools/workspace-env || exit 1
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
(cd tests/letterbox && sha256sum -c SHA256SUMS) || exit 1
(cd tests/inkpad && sha256sum -c SHA256SUMS) || exit 1
cp tests/letterbox/x86_64.exe "$dir/Inbox.exe"
cp tests/inkpad/aarch64.exe "$dir/Note Pad.exe"
build/inchiki --state-scope letters/desk --create-state "$dir/desk.ibs" || exit 1
build/seat --workspace --interactive --defer-child --state-scope letters/desk \
    serve "$dir" build/inchiki "$dir/Inbox.exe" "$dir/Note Pad.exe" \
    fonts/IB16.ibf --state "$dir/desk.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

[起動手順の 2 と 3](#起動) のとおりに接続します。「文書を開く」を押すと、右側に別の PE が開きます。本文を選択し、日本語を確定して送信してください。「保存する」で左側のプレビューも変わります。本文は 1 行、1～21 文字の BMP 文字に限定しています。ブラウザーの切断ではセッションが残ります。

終了するときは Esc をゲストへ送り、中継を終了して `wait "$relay"` で確認します。再開には同じ `dir` と `desk.ibs` で `build/seat` からの部分を繰り返します。すべてのプロセスを閉じてから、上記の `cp` 2 行の CPU 名を入れ替えることもできます。起動時のファイル名と保存先の識別子は維持してください。`tests/inkpad-ui` はこれらの操作をローカルの Unix ソケットから行います。

### メモ帳を導入して本文を残す

空の専用領域に自作インストーラーを起動します。上の直接起動と別の領域を使ってください。`--install-x64` は一覧側の指定です。インストーラー自体はここでは ARM64 版を使います。

```bash
source tools/workspace-env || exit 1
tools/host || exit 1
for app in inksetup letterbox inkpad; do (cd "tests/$app" && sha256sum -c SHA256SUMS) || exit 1; done
dir=$(mktemp -d) || exit 1
printf '%s\n' "$dir"
cp tests/letterbox/x86_64.exe "$dir/Inbox.exe"
cp tests/inkpad/aarch64.exe "$dir/Note Pad.exe"
build/inchiki --state-scope letters/desk --create-state "$dir/desk.ibs" || exit 1
setup=(build/inchiki --state-scope letters/desk --state "$dir/desk.ibs" --args)
"${setup[@]}" --install-x64 tests/inksetup/aarch64.exe || exit 1
"${setup[@]}" --check tests/inksetup/x86_64.exe || exit 1
build/seat --workspace --interactive --defer-child --installed --state-scope letters/desk \
    serve "$dir" build/inchiki "$dir/Inbox.exe" "$dir/Note Pad.exe" \
    fonts/IB16.ibf --state "$dir/desk.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

画面と操作は直接起動と同じです。`cp` した 2 本は実行を許す内容の照合用です。ブローカーが渡す PE はゲストが保存したものです。通常の再開は確認の `--check` から繰り返してください。両アプリと中継を終了して `wait "$relay"` を確認した後、削除する場合だけ `"${setup[@]}" --remove tests/inksetup/x86_64.exe` を実行します。再導入時は `--create-state` を省きます。配置を入れ替えるときは、照合用の 2 本もそれぞれ逆の CPU にして `--install-arm64` を指定します。

試験用 PE は既存のものを使います。空のビルド先で生成過程を確認するには `tools/inksetup-probe && tools/class-probe inkobstacle` を 1 回実行します。どちらもリポジトリの SHA-256 と比較します。

## アプリ一覧から起動する

Windows の管理用端末で [起動手順](rdp.md#windows-から-linux-のアプリも起動する) の `-Desktop desk` を指定します。Linux から先に起動する場合は `tools/rdp-start new desk`、ソース版は `tools/rdp-notes new desk` です。SSH を通して標準の接続ファイルを開きます。標準 mstsc の対話確認は残っています。

画面中央の一覧でアイコンを押すか、数字、矢印と Enter で道具を選びます。初めて選ぶと一覧が左に寄り、選んだアプリの Windows PE が起動します。使用中の窓は一覧で「表示」を押すと前面に戻せます。

一覧で矢印キーを使って道具を選び、**F2** または画面下の「表示名」を押すと、表示名を変更できます。入力は UTF-16 で 7 符号単位までです。空欄や空白だけの名前は保存できません。Enter または「保存」で確定し、Esc または「取消」で元の名前に戻ります。一覧が左端にあるときは、そのタイトルバーを押してから F2 を使います。変更するのはショートカットの説明です。ファイル名と道具のウィンドウ名は変わりません。

| キー | 道具 | 操作 |
|---|---|---|
| 1 | メモ帳 | 1 行 22 文字までの 5 行。Enter で次の行に移動。Ctrl+S で `机のメモ.txt` に保存。F5 で再読込。未保存の行がある場合は再読込を止める |
| 2 | 電卓 | 9 桁の符号付き整数で入力順に計算。割り算は小数部を除く。AC で消去、戻すで 1 桁削除。Ctrl+C で複写、Ctrl+V で整数を入力 |
| 3 | カレンダー | 1900 年から 2099 年まで。矢印で前後の日や週へ、F6 と F7 で前月と翌月へ、Home で今日へ移動。Ctrl+C で `YYYY/MM/DD` を複写 |

1. メモ帳に `今日の計算` と入力し、Enter を押します。
2. 一覧から電卓を開き、`123+45=` を入力して Ctrl+C を押します。画面のキーも使えます。
3. 一覧でメモ帳を選び、Ctrl+V を押すと `168` が入ります。
4. 同様にカレンダーから日付を転記し、Ctrl+S で保存します。貼り付け先はこの机の中だけです。

道具の Ctrl+W または閉じるボタンはその窓を破棄します。アプリのプロセスは残り、一覧から再度選ぶと窓を作り直します。同じセッションのメモの下書きと計算の途中の状態はその間も保持します。カレンダーは再表示時に窓を新しく作れば今日に戻ります。最小化と再表示では選択を保ちます。

**表示名の編集中を除き、Esc で全アプリを終了します。一覧の閉じるボタンでも終了します。** 未保存の内容は失われます。接続を切るだけならクライアントを閉じ、起動用の端末は開いたままにします。再起動時は本人の `RESUME` に表示された保存先を使います。電卓、カレンダー、開いていた窓の位置は再起動後には復元しません。

### 名前を付けて保存し、別の ISA で読む

`tools/host && tools/unit && tests/fileselect-ui` で Linux 上の表示中継とローカルの HTTP 試験クライアントから確認できます。手で操作する場合は、次の例で東京の予定を既定の「日記.txt」に保存します。2 番目のスロットは画面を使わずに終了する自作のヒープ試験です。

```bash
source tools/workspace-env || exit 1
tools/host
for f in tests/{fileselect,ucrtheap} fonts; do (cd "$f" && sha256sum -c SHA256SUMS) || exit 1; done
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --state-scope tokyo/book --create-state "$dir/disk"
build/seat --state-scope tokyo/book --workspace --interactive \
  --process-args 1 'S 東京の予定' --process-args 2 + \
  serve "$dir" build/inchiki tests/fileselect/x86_64.exe tests/ucrtheap/aarch64.exe \
  fonts/IB16.ibf --state "$dir/disk" &
relay=$!
build/seat --workspace web "$dir" 8841
```

[起動](#起動) の手順で接続します。「保存」をクリックし「保存しました」が表示されたらブラウザーを切断し、同じ接続先に戻れることを確認します。OK を押すとアプリが終了します。端末の中継を Enter で終了し、同じシェルで次を実行します。

```bash
wait "$relay"
build/seat --state-scope tokyo/book --workspace --interactive \
  --process-args 1 O --process-args 2 + \
  serve "$dir" build/inchiki tests/fileselect/aarch64.exe tests/ucrtheap/x86_64.exe \
  fonts/IB16.ibf --state "$dir/disk" &
relay=$!
build/seat --workspace web "$dir" 8841
```

新しい接続コードで入り、「日記.txt」を選択して「開く」を押します。「東京の予定」が表示されます。自動試験では別の保存先に同名で「京都の予定」も記録します。`tests/fileselect-ui` は表示中継を二つ同時に起動して順に接続します。外部ネットワークやブラウザーの DOM、実際の入力装置を介した検証は別途必要です。

## 通知領域を操作する

[起動](#起動) の手順 1 で次を使います。受信箱と作業メモの試験用デスクトップです。

```bash
source tools/workspace-env || exit 1
tools/host
(cd tests/iconarea && sha256sum -c SHA256SUMS) || exit 1
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/session.ibs"
build/seat --workspace --interactive --process-args 1 1 --process-args 2 2 \
    serve "$dir" build/inchiki tests/iconarea/{x86_64,aarch64}.exe \
    fonts/IB16.ibf --state "$dir/session.ibs" &
relay=$!
build/seat --workspace web "$dir" 8841
```

「通知領域」を押すか、ゲスト画面を選んだ状態で Alt＋B を押します。右下の選択枠を左右キーで動かします。封筒では Enter または Space で加算し、Shift＋F10 でリセットします。メモの古い形式ではどちらもリセットします。Esc で窓の操作に戻ります。クリックでの操作は [RDP と共通](rdp.md#通知領域) です。

各窓の「通知を送る」を押すと、右下にその窓のお知らせが出ます。別の窓のお知らせは順番を待ちます。通知を押すと送り主の確認回数が増えます。取消や時間切れでは増えません。
