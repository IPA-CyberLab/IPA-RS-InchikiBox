# ブラウザーから試験デスクトップを操作する

この手順は試験用の Linux アカウント、信頼できる端末、ホスト鍵を確認済みの SSH 接続を前提とします。自作した無害なメモだけで使用してください。端末用の `seat terminal` とブラウザーは、同じ 2 つの PE に交互に接続できます。

## 起動

1. サーバーでリポジトリのルートに移り、ビルド済みなら `tools/host` を省いて以下を実行します。表示されたディレクトリの絶対パスを控えてください。

```bash
tools/host
dir=$(mktemp -d)
printf '%s\n' "$dir"
build/inchiki --create-state "$dir/session.ibs"
build/seat serve "$dir" build/inchiki tests/buttons/{x86_64,aarch64}.exe \
    fonts/IB16.ibf --state "$dir/session.ibs" &
relay=$!
build/seat web "$dir" 8841
```

2. 手元の PC の別の端末で、`/tmp/実際のディレクトリ` を控えたパス、`test-host` を接続先に置き換えます。SSH の [ローカルポートからリモートソケットへの転送](https://man.openbsd.org/ssh.1#L) が利用できる環境が必要です。使用中のポートは避け、変更する場合は両コマンドでそろえます。

```bash
ssh -N -o ExitOnForwardFailure=yes -L 127.0.0.1:8841:/tmp/実際のディレクトリ/web test-host
```

3. 専用のブラウザープロファイルで `http://127.0.0.1:8841/` を開き、サーバーに表示された 32 桁の接続コードを入力します。端末の出力はログへ保存せず、他人に渡さないでください。接続コードは URL、Cookie、Web Storage には保存しません。外部インターフェースへの公開や、転送元の共有は不可です。

## 操作と終了

- 左のメモをクリックして半角で `nihongo` を入力し、Space と Enter の順に押します。「日本語」を確認して「保存」をクリックし、右で「読込」をクリックします。手元の IME は英数入力にします。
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
- [HTML Standard 2026-12-21 の Canvas](https://html.spec.whatwg.org/multipage/canvas.html) に 320 × 96 の P6 画素を転送します。途中のフレームは表示しません。無圧縮で 1 画面 92,174 バイトです。ローカルのクリップボードやファイルへの橋渡しは行いません。
- `tools/host && tools/unit && tests/browser` で実際のソケットと 2 本の PE を使い、埋め込みファイル、コード不一致、同時接続、分割入力、古い識別子、捕捉の取り消し、読込後の全画素を確認します。SSH、ブラウザーの互換性、外部ネットワーク上の遅延、複数顧客の認証・認可は別途実地検証が必要です。
