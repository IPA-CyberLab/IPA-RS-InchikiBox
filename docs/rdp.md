# Windows 標準の「リモート デスクトップ接続」で試す

メモ帳、電卓、カレンダー、予定表、日別メモ、付箋、仕分け箱、絵工房、回覧板、通信モニター、共有日記、作業記録を操作する実験です。標準の設定は 1024 × 432 で、アプリ部分が 1024 × 384、下の 48 行は窓の操作欄です。手元の Windows には `mstsc.exe` と、文末の転送形式に対応する OpenSSH クライアントを使います。接続先は、本人だけが使う Linux の検証用アカウントです。Windows のパスワードや組織の資格情報は入力しないでください。自作クライアントで再現した範囲と標準クライアントでの試験状況を [結果](results.md#rdp) に分けています。

標準 mstsc で操作画面に到達することはまだ確認できていません。比較環境では直接起動で TLS 確立後に切断され、設定ファイルからの起動では接続を観測できませんでした。[FreeRDP による独立した確認](rdp-comparison.md) では操作欄からの日本語変換、編集、保存までを照合しています。

## 配布物から開始

Linux 側の CPU に合う `InchikiBox-Linux-x86_64.tar.gz` または `InchikiBox-Linux-aarch64.tar.gz` だけを展開します。信頼できる経路で SHA-256 を確認し、所有者以外がアクセスできない短いパスを使います。アーカイブを展開したディレクトリで `tools/rdp-start new` を実行します。コンパイラは不要です。初回だけ取得が必要な Node.js の検証を含みます。Windows 側の接続設定は Linux 用にも、`InchikiBox-Windows.tar.gz` にも同じ内容で入っています。任意の起動スクリプトは Windows 用のアーカイブに入っています。Windows では `tar.exe -xf .\InchikiBox-Windows.tar.gz` で取り出せます。

再生成はレビュー済みのコミットで `tools/rdp-package` を実行します。出力は `build/rdp-release/` です。ビルド環境で `tools/rdp-node fetch && tests/rdp-package` を実行すると、3 つのアーカイブを展開し、PE とホストの CPU、両 ISA の自作 DLL と MSI、Windows 用の設定を検査します。手元と同じ CPU の配布物で下の 16 種類の画面を操作します。

## 起動するアプリを選ぶ

Linux で次のうち 1 つを実行します。ソース版は `tools/rdp-start` を `tools/rdp-notes` に置き換えます。`desk720` は `InchikiBox-768.rdp`、ほかは `InchikiBox.rdp` を使います。

| Linux で実行するコマンド | 画面 | 操作例 |
|---|---|---|
| `tools/rdp-start new` | 文書一覧とメモ帳 | Ctrl+O で開く、Ctrl+S で保存 |
| `tools/rdp-start new desk` | [アプリ一覧](remote.md#アプリ一覧から起動する) | 1 メモ帳、2 電卓、3 カレンダー。F2 で表示名変更。Ctrl+C と Ctrl+V で転記、Ctrl+S で保存 |
| `tools/rdp-start new paper` | [導入済みのメモ帳](#導入済みのメモ帳) | Enter で開き Ctrl+S で保存、F5 で製品一覧を再取得 |
| `tools/rdp-start new notebook` | [画像付きメモ帳](#導入済みのメモ帳) | ARM64 の起動元で x64 のメモ帳を開きます。Ctrl+S で保存します。|
| `tools/rdp-start new panel` | [x64 サービスと ARM64 操作画面](service-client.md#rdp-からの操作) | F5 で応答を確認、F2 で詳細を表示 |
| `tools/rdp-start new panelarm` | [ARM64 サービスと x64 操作画面](service-client.md#rdp-からの操作) | Enter かボタンでも操作可能 |
| `tools/rdp-start new desk720` | 1024 × 768 のアプリ一覧 | 13 行のメモ帳、電卓、カレンダー。保存先は通常の `desk` と別です。 |
| `tools/rdp-start new calendar` | [左右の予定表](remote.md#冬の予定表) | 日付を選び、タイトルをドラッグ。左上のアイコンでメニュー |
| `tools/rdp-start new diary` | [予定表と日別メモ](remote.md#予定表と日別メモ) | 「次の窓」を 2 回、日付を選んで記入。Ctrl+S でその月を保存 |
| `tools/rdp-start new journal` | [共有日記](#共有日記) | 左で複数行を編集して Ctrl+S、右の「開く」で同じ文書を読み込み |
| `tools/rdp-start new worklog` | [作業記録](#作業記録) | 左で入力して Enter、右で種類を選んで確認。Ctrl+S で全種類を保存 |
| `tools/rdp-start new iconarea` | [通知領域](#通知領域) | 右下の封筒とメモを左クリック。各窓の表示切り替えと右クリックでのリセットも試せます |
| `tools/rdp-start new sticky` | [4 枚の付箋](remote.md#机の付箋) | 文字を入力、Enter で次の欄、Ctrl+S で保存、Ctrl+N で重ねる |
| `tools/rdp-start new tray` | [仕分け箱](remote.md) | 左で文書を複数選び「保管する」、右で選び「受信に戻す」 |
| `tools/rdp-start new stamp` | [絵工房](remote.md#絵工房で小さな-bmp-を作る) | 色を選びマスを塗る。Ctrl+Z で戻す。左から送信して右で取り込む |
| `tools/rdp-start new traffic` | [通信モニター](remote.md#通信モニター) | 左右で IPv4 / IPv6 と送信サイズを選ぶ。再接続して送受信の履歴を確認 |
| `tools/rdp-start new courier` | [回覧板](remote.md#回覧板で連絡をやり取りする) | 下書きを Ctrl+S で保存。Ctrl+Enter で送り、相手側で確認・返信 |

起動ごとに保存先を分けます。アプリ一覧のメモ帳、文書一覧とメモ帳、日別メモ、付箋、仕分け箱、絵工房、回覧板は次回も起動時に表示された `RESUME` の後ろを実行して再開できます。予定表は接続を切っても Linux のプロセスが動いている間だけ選択状態を維持します。Linux の管理者が指定した組の中でアプリを選択できます。RDP から任意の実行ファイルの指定はできません。

## Linux 側でソースから開始

リポジトリ直下で、[ビルド環境](../README.md) と SSH ログインを用意します。初回に外部から取得するのは、版とハッシュを固定した任意のホスト用 Node.js です。PE はリポジトリのものをそのまま使います。実行中に取得や外部接続は行いません。

```bash
source tools/workspace-env || exit 1
tools/host && tools/rdp-node fetch && tools/rdp-client && tools/rdp-notes new
```

端末は開いたままにします。`RESUME` の後ろは同じ文書を再び開くコマンドです。`TLS SHA-256` は証明書の指紋、`RDP` の後ろはソケットの絶対パス、`CODE` はこの起動だけの秘密の接続コードです。ほかの利用者が読めるログ、シェル引数や接続ファイルにコードを書かないでください。

## Windows 側で接続

どちらの方法でも、自分が管理する SSH サーバーでリモートの Unix ソケットへの転送が許可され、Windows の OpenSSH がこの形式を扱えることが前提です。ローカルポートを開けても転送先が拒否する場合があります。[手元の SSH 試験](rdp-comparison.md) を参照してください。

### Windows から Linux のアプリも起動する

Linux 用と Windows 用の配布物をそれぞれの端末で検証して展開した後の手順です。Linux の自分専用のディレクトリに書き込める管理者用 SSH アカウントを使います。SSH は既知のホスト鍵と対話不要の鍵認証、リモートコマンド実行と Unix ソケットへの転送が必要です。接続ファイルと秘密のコードを確認できる本人だけの端末で実行してください。管理用の SSH 権限を顧客に渡す運用は対象外です。

64 ビット Windows PowerShell で `InchikiBox-Windows` ディレクトリを開き、2 行の変数を自分の環境に合わせます。下の例では Linux x86-64 の広いアプリ一覧が開きます。ARM64 なら展開済みの `InchikiBox-Linux-aarch64` を指定します。

```powershell
$Login = 'user@linux.example'
$Kit = '/home/user/InchikiBox-Linux-x86_64'
Get-Content .\InchikiBox-768.rdp
.\Start-InchikiBox.ps1 -CheckOnly -Login $Login -Kit $Kit -Desktop desk720
.\Start-InchikiBox.ps1 -Login $Login -Kit $Kit -Desktop desk720
```

- `-CheckOnly` はローカルのファイルと引数を確認します。SSH 接続、Linux での起動、RDP の起動は行いません。
- `-CheckTls` は転送先が正しいかを調べる追加試験です。SSH から受け取った起動ごとの証明書の SHA-256 を使って、転送先に対して TLS 1.2 または 1.3 の接続を 1 回行います。失敗時は mstsc を起動しません。標準クライアントは別の接続になるので、**標準クライアントの画面でも指紋を照合してください**。
- `-Kit` は Linux で `pwd -P` が表示する短い絶対パスです。各要素は半角英数字、ハイフン、アンダースコアと先頭以外のピリオドが使えます。シンボリックリンク、空白や `~` を含むパスは使えません。最初の起動時は Linux に Node.js の取得経路が必要です。準備を先に済ませる場合は展開したディレクトリで `tools/rdp-node fetch` を実行します。
- `-Desktop` を省略するとメモ帳です。[アプリ一覧](#起動するアプリを選ぶ) の `new` に続く名前を選べます。`-SshPort`、`-LocalPort`、`-TraceClient` は下の接続手順と共通です。
- [起動スクリプト](../deploy/Start-InchikiBox.ps1) は 1 本目の SSH で Linux のアプリを起動し、2 本目で転送を開始します。PowerShell に表示される指紋を [接続時の手順](#配布物からまとめて起動) に従い照合します。コードはリモート画面の日本語の入力欄だけに入れます。警告を無効化したり Windows のパスワードを入力したりしません。
- 再接続するときは PowerShell をそのままにして同じ接続ファイルを開きます。終了するときはアプリ内で保存し、リモート画面を閉じてから PowerShell で Enter を押します。転送を閉じ、起動中の Linux に標準入力の終了を通知します。次に開くときは表示された保存名で `-Resume` を指定します。

```powershell
.\Start-InchikiBox.ps1 -Login $Login -Kit $Kit -Resume 'build/desk720.XXXXXXXX'
```

すでに Linux の端末で起動しているときは次の `Open-InchikiBox.ps1` を使います。`desk720` で転送だけを始める場合は下の `Open-InchikiBox.ps1` に `-Tall` を追加します。手動で SSH 転送を開始する場合は転送後に `mstsc.exe .\InchikiBox-768.rdp` を実行します。どちらの方法でも標準クライアントで画面に到達するかは未検証です。組織のポリシーでスクリプトが禁止されている場合は、許可された範囲で手動の転送手順を使います。

### 配布物からまとめて起動

64 ビット Windows PowerShell で、展開した `InchikiBox-Windows` に移ります。まず設定と接続先を確認します。次の 2 つの変数を自分の値に置き換えます。SSH の既知ホストと鍵認証は事前に確認してください。

```powershell
$Login = 'user@linux.example'
$Socket = '/absolute/path/to/build/rdp.XXXXXXXX/rdp'
Get-Content .\InchikiBox.rdp
.\Open-InchikiBox.ps1 -CheckOnly -Login $Login -Socket $Socket
.\Open-InchikiBox.ps1 -Login $Login -Socket $Socket
```

[スクリプト](../deploy/Open-InchikiBox.ps1) は `-CheckOnly` 付きでは引数と設定のハッシュを確認するだけです。通常の起動では Windows 標準の OpenSSH を IPv4、個別設定なしで使います。自分が起動した SSH だけが 127.0.0.1 の指定ポート（既定は 13389 番）で待ち受けていることを確かめます。さらに資格情報を含まない短い確認要求を転送し、TLS なしの接続を拒否する応答と切断が返ることを検査してから、標準のリモート デスクトップ接続を `/public` で開きます。以下の手順 4、5 で設定と証明書を確認します。切断後は PowerShell で Enter を押すと転送を終了します。スクリプトが許可されないときは実行ポリシーを変更せず、許可された手動操作を使います。

### SSH のポートを変える、または 2 つの画面を開く

SSH が 22 番以外なら、実際の番号を `-SshPort` に指定します。例えば 2222 番であれば、ホスト鍵はそのポートのものを事前に確認してください。Windows の待受番号は `-LocalPort`（1024〜65535）で指定します。SSH 側と Windows 側の番号は別々に選べます。

すでにメモ帳を 13389 番で開いていて、別の Linux 端末で `tools/rdp-start new calendar` を起動した場合、Windows でもう 1 つ PowerShell を開きます。2 つ目の RDP 行に表示されたパスを設定して実行します。SSH が 22 番のときはこの例から `-SshPort 2222` を外します。

```powershell
$Login = 'user@linux.example'
$Calendar = '/absolute/path/to/build/rdp.YYYYYYYY/rdp'
.\Open-InchikiBox.ps1 -CheckOnly -Login $Login -Socket $Calendar -LocalPort 13390 -SshPort 2222
.\Open-InchikiBox.ps1 -Login $Login -Socket $Calendar -LocalPort 13390 -SshPort 2222
```

この例では接続先の表示は `127.0.0.1:13390` です。証明書とコードは必ず予定表側の端末と照合します。既定以外の待受番号では、同梱設定を検査してからポート番号だけを変えたファイルを、スクリプトと同じ書き込み可能なフォルダーに作ります。再接続には表示されたそのファイルを使います。転送を終了すると削除されます。異常終了で残ったファイルは次回使わないでください。標準ファイルの内容は変わりません。秘密のコードや SSH の接続先はどちらのファイルにも書き込みません。

### 手動で起動

1. 自分が管理する Linux の SSH ホスト鍵を先に確認します。Linux で生成した `build/rdp-client/InchikiBox.rdp` を信頼できる経路で Windows にコピーします。[設定の原文](../deploy/InchikiBox.rdp) と値は同じです。改行は CRLF です。
2. PowerShell で次の 2 つの値を置き換えて SSH を起動します。リモート側の Unix ソケットへの転送が許可されていることが必要です。ホスト鍵が未登録・不一致の場合や、ポートが使用中の場合はここで止めます。

```powershell
$Login = 'user@linux.example'
$Socket = '/absolute/path/to/build/rdp.XXXXXXXX/rdp'
ssh.exe -NT -o StrictHostKeyChecking=yes -o ExitOnForwardFailure=yes -L "127.0.0.1:13389:$Socket" $Login
```

3. 別の PowerShell でファイルを置いたフォルダーに移り、設定と SHA-256 を確認します。`tools/rdp-client` が出した値と一致したものだけを開いてください。ダブルクリックでも開けます。

```powershell
Get-Content .\InchikiBox.rdp
Get-FileHash .\InchikiBox.rdp -Algorithm SHA256
mstsc.exe .\InchikiBox.rdp
```

4. 設定ファイルは未署名です。[2026 年 4 月の更新以降の警告](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remotepc/understanding-security-warnings) は接続先の証明書の確認とは別です。初回の説明やファイルを開くたびの確認が表示されている間は、接続がまだ始まらない場合があります。手動の例の接続先は `127.0.0.1:13389` です。スクリプトで別の待受番号を指定したときは、その番号と 127.0.0.1 が表示されていることを確認します。クリップボード、ドライブ、プリンター、マイクなどはすべてオフのままにします。見覚えのない要求や資格情報の入力欄が出たら中止します。組織で NLA が必須の場合や未署名ファイルが禁止されている場合は利用できません。ポリシーは変更しません。
5. 接続先の証明書は起動ごとに作る自己署名のサーバー証明書です。証明書を表示し、SSH 端末の `TLS SHA-256` と照合します。SHA-256 が表示されない場合、公開証明書だけを **DER エンコードのバイナリ X.509** で保存し、`Get-FileHash .\station.cer -Algorithm SHA256` で確認できます。コロンを除いた 64 桁が一致しない場合、確認できない場合は接続しません。信頼ストアへの追加や警告の恒久的な無効化は不要です。
6. 日本語の接続画面で `CODE` の 32 桁を半角英数で入力し、Enter を押します。Backspace で 1 桁、Esc で入力全体を消せます。連続 3 回失敗すると該当の受付を終了します。接続開始後の TLS と画面準備、コード入力には各 120 秒の上限があります。

## 接続できない場合

管理者用に展開した Windows キットの `Start-InchikiBox.ps1` に `-CheckTls` と `-TraceClient` を付けると、転送先の照合と、その後に起動する標準クライアントの診断を分けて行えます。個別に転送する `Open-InchikiBox.ps1` では `-TlsSha256` に、信頼できる Linux 端末で表示した `TLS SHA-256` の後ろの値（大文字、コロン区切り）を指定します。4d441dfc 以前の配布物にはこの照合機能はありません。

`Forwarded TLS SHA-256 matched` が出た場合は検査用の接続で Linux が示した証明書と一致しています。検査は画面の初期設定を送らず終了するので、その接続に限り Linux に `client closed before attachment` が出ることがあります。標準クライアントの試験はその次の接続です。`TLS SHA-256 mismatch` の場合は接続を中止し、SSH のホスト鍵、転送先、起動時の指紋を確認します。証明書の登録や確認設定の変更は不要です。

起動スクリプトの末尾に `-TraceClient` を付けると、リモート デスクトップ接続を閉じ、転送終了の Enter を押した時に、その起動で作ったプロセスについてイベント番号と一部の数値が出ます。記録がない場合や権限がない場合は読み取りを終了します。設定の変更や管理者権限の追加は不要です。

```powershell
.\Open-InchikiBox.ps1 -Login $Login -Socket $Socket -TraceClient
```

| Linux に最後に出た行の一部 | 確認できたこと | 次の確認 |
|---|---|---|
| `TLSv1.2` または `TLSv1.3 established` | サーバー側で TLS を確立 | 証明書を確認できるか。資格情報を求められたら中止 |
| `connect: client closed` または `connect: TLS transport error` | クライアントの初期設定を受け取る前に切断 | Windows 側のイベント番号を確認。原因はこの行からは判定できない |
| `client settings received` | 初期設定を受信 | 続く段階で対応できない形式がなかったか |
| `waiting for session code` | コード画面の送信準備が完了 | 日本語のコード画面が見えるか |
| `seat attached` | コード認証に成功し、表示の中継を起動 | アプリが動いているか |
| `fast-path bitmap output selected` | クライアントが画像更新の短い形式を通知 | 画面が実際に届いたか |
| `short RLE rectangles selected` | 圧縮矩形のヘッダーを短縮できる | 無圧縮画像も正しく表示されるか |
| `fast-path input received` | 最初に Fast-Path 入力を解釈 | この行だけではコードの受理や操作成功は判定できない |
| `first desktop update queued` | アプリの初回画像の送信をキューに追加 | Windows に実際に表示され、操作できるか |

転送確認が失敗したら、既に別の接続がないか、SSH がその Unix ソケットへの転送を許しているか、接続先が今回のパスかを確認してください。共有する場合は上の段階名と数値だけにしてください。起動端末には秘密の接続コードが含まれます。

## 操作と終了

接続後の下端にある「前の窓」「次の窓」は、同じデスクトップ内の窓を起動順に選びます。最小化した窓も対象です。選んだ窓に対し「最小化」「最大化」「元に戻す」「メニュー」を使えます。窓の種類によって対応する操作が異なります。「かな切替」はメモ帳の入力欄など、変換できる欄にカーソルを置いてから押してください。ローカルの IME を英数入力にして半角で `nihongo`、Space、Enter と打つと、リモート側で「日本語」を試せます。戻すときはもう一度「かな切替」を押します。

この操作欄は Windows のタスクバーとは別に接続口が描きます。古い 1024 × 384 設定や異なる寸法を要求する接続では表示されません。キーボードの操作は同じです。

- 文書一覧の「開く」か Ctrl+O で、左の x64 プロセスから右の ARM64 プロセスを起動します。Ctrl+A で選択して編集し、Ctrl+S で保存します。確認用にはまず半角英数を使ってください。RDP の Unicode 入力と日本語の描画を試験しています。
- リモート側で試しに「日本語」と入れるには、メモ帳の入力欄で Ctrl+A、日本語キーボードの半角／全角、`nihongo`、Space、Enter の順に押します。英語配列の切替は Alt と数字の 1 の左のキーです。もう一度切替キーを押すと英数に戻ります。変換中にオフにすると未確定分が消えます。独自の小さな変換辞書を使います。手元の Windows が切替キーを先に処理する場合や、IME の未確定文字や候補の転送は未検証です。
- RDP のウィンドウを閉じても Linux のアプリは残ります。SSH 転送を維持したまま同じファイルを開き、同じコードで再接続します。閲覧者は一度に 1 人です。
- 終了するときは保存してから切断し、Linux の端末で Enter を押します。転送用の SSH も Ctrl+C で閉じます。実験用デスクトップには起動から 900 秒、プロセスごとに CPU 30 秒などの制限があります。秘密鍵はメモリ内で生成し、公開証明書とソケットは終了時に片付け、文書は `build/notes.XXXXXXXX/session` に残します。
- 保存した領域から起動するには、先ほどの `RESUME` の後ろを実行します。例は `tools/rdp-notes resume build/notes.XXXXXXXX` です。次回のパス、指紋、コードはすべて新しいものを使います。保存前の編集内容はプロセスの終了をまたいで残りません。

### 窓が隠れたとき

リモートの画面にフォーカスを置き、Alt＋PageUp、Alt＋PageDown で順方向、逆方向に選択します。サーバーでは起動順をたどります。予定表の最小化した窓も切り替えると復帰します。標準クライアントが Alt＋Tab、Alt＋Shift＋Tab に変換して渡す場合と、直接ページキーが届く場合を扱います。キーの取り扱いはクライアントと表示モードにも依存します。

## 実装と試験

```bash
tools/host && tools/unit && tools/rdp-audit && tools/rdp-node fetch && tests/rdp-check
```

[接続処理](../rdp/connection.cjs) はアクセス権 0600 の AF_UNIX ソケットで受け、TLS 1.2 / 1.3 のみを選択します。SSH トンネルのローカル端はループバック限定です。Linux 側に TCP の待受、公開 Service、RDP 用のファイアウォール例外はありません。別 UID でのホスト運用、セッションへの接続認可と監査、顧客間の完全な隔離は未検証です。同じ Linux UID のプロセスからは秘密を保護できません。本番環境や未知の PE には使わないでください。

[ホスト側の起動処理](../src/seat.c) は確認した Node.js のファイル記述子だけを標準入出力のほかに残し、実行時にそれも閉じます。標準入出力がソケットなら AF_UNIX に限ります。[追加の seccomp フィルター](../src/localsockets.h) は証明書の生成と RDP の受け付けの両方で、子プロセスを含めて AF_UNIX 以外のソケットの生成を拒否します。設定や自己試験に失敗したら起動を中断します。ゲストと仲介プロセスの個別の許可リストは従来どおりです。

ホストの同じ利用者がアクセスできる別のローカルサービス、ファイルや SSH 転送先はこの制限の範囲外です。第三者のセッションとアカウントやホームを共用しないでください。Node.js の初回取得と Windows からの SSH 接続はこのプロセスの外で行います。

[自作試験クライアント](../tests/rdp/client.cjs) はサーバーの符号化処理を共有せず、分割されたビットマップを画面に復元し、直接取得した各段階の SHA-256 と照合します。`build/rdp-saved.ppm` には保存直後の画面が残ります。[実際のコマンドの試験](../tests/rdp/launch.cjs) ではプロセスを再起動してファイルの検査も行います。サーバー本体から PE の選択、パス、引数を変更できません。

RDP の測定は `tools/rdp-profile | tee build/rdp-profile.tsv` と `tests/rdp-records` で実行します。新しい領域を使い、TLS 接続、コード入力、メモ帳を開くところまでを起動に含めます。846d9808 までの測定では 1024 × 384 を要求しました。その後は配布物と同じ 1024 × 432 を要求し、初回接続と再接続の両方で 48 行の操作欄が認証の前後で正しく描かれることも確認します。各組で 2 回の予備保存後、日本語 8 文字の選択置換と保存を 32 回実施します。測定の終点は試験クライアントが、一覧とメモ帳の両方が更新された 1024 × 384 全画素を復元した時点です。ホスト内の Unix ソケットを使い、SSH や実画面の描画時間は含みません。接続・切断それぞれ 500 ms の待機を測ります。`tools/ci-log RUN_ID | tools/rdp-records ci` は完了した両ホストの測定だけを取り出せます。

標準の接続ファイルは従来の色設定のままです。32 ビットを要求するクライアントには、対応ビットを確認してから RDP 6.0 の可逆圧縮を使用します。透明度がすべて不透明でも、相手が省略を許可しなければアルファ面も送ります。[自作クライアントでの画面と転送量の試験](results.md#rdp-の-32-ビット色) を参照してください。Windows 標準クライアントでの 32 ビット接続は未確認です。

表示サイズは接続時に固定します。今は 16 / 24 / 32 ビット、Fast-Path と低速パスの入力と画像更新、差分描画、対応クライアントへのビットマップ RLE、出力停止と再表示に対応します。CredSSP、NLA、音声、ファイル、クリップボードや機器の転送、動的解像度、マルチモニター、UDP は未対応です。接続に失敗したら Linux の `RDP` に続く段階とエラーのみを確認し、`CODE` や入力文字列を含む端末全体を公開しないでください。

[手元の記録](rdp-local.tsv) と [両 CPU の CI 記録](rdp-ci.tsv) は同じコミットの計測です。列の順序、セッション数、操作回数、時間の大小関係、プロセス数を `tools/verify-records` で再検査できます。CI ログは `tools/rdp-records ci` に標準入力から渡し、ホストに対応するジョブ名と ID も照合します。手元と同じコミットで新しく測る場合だけ、`build/rdp-profile.tsv` を置いた状態で `tools/collect` を使います。

## 一次資料

2026-12-28、Linux 6.8 の [seccomp フィルター](https://docs.kernel.org/6.8/userspace-api/seccomp_filter.html)、[x86-64 の番号表](https://github.com/torvalds/linux/blob/v6.8/arch/x86/entry/syscalls/syscall_64.tbl)、[AArch64 用の共通番号](https://github.com/torvalds/linux/blob/v6.8/include/uapi/asm-generic/unistd.h) と Linux man-pages の [seccomp](https://man7.org/linux/man-pages/man2/seccomp.2.html)、[close_range](https://man7.org/linux/man-pages/man2/close_range.2.html)、[execve](https://man7.org/linux/man-pages/man2/execve.2.html)、[SO_DOMAIN](https://man7.org/linux/man-pages/man7/socket.7.html) を参照しました。ABI を確かめ、x32 の番号を含む 512 以上は拒否します。[SCM_RIGHTS](https://man7.org/linux/man-pages/man7/unix.7.html) の受信と [pidfd_getfd](https://man7.org/linux/man-pages/man2/pidfd_getfd.2.html)、io_uring、bpf、ptrace も拒否します。[試験](../tests/boundary.c) では拒否時の EPERM と、許可されたローカルのバイト列の往復を確認します。

2026-12-28 確認。Windows の [リモート デスクトップのショートカット](https://learn.microsoft.com/en-us/windows/win32/termserv/terminal-services-shortcut-keys) と [MS-RDPBCGR の TS_KEYBOARD_EVENT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/7acaec9f-c8a6-4ee9-87d6-d9b89cf56489) を基に、Alt の組み合わせを内部の切替・メニューイベントへ変換する。入力経路が異なる複数のキーを受理するためで、Windows のタスク切替画面自体との一致は未確認。

2026-12-28 確認。[mstsc の起動引数](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/mstsc)、[RDP ファイルの設定](https://learn.microsoft.com/en-us/azure/virtual-desktop/rdp-properties)、[Windows の警告と発行元](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remotepc/understanding-security-warnings)、[Windows の OpenSSH](https://learn.microsoft.com/en-us/windows-server/administration/openssh/openssh-overview)、[ssh のローカルポートからリモートソケットへの転送](https://man.openbsd.org/ssh.1)。Windows 11 の更新や管理ポリシーによる表示差を含め、確認した組み合わせだけを [結果](results.md#rdp) に記録します。

2026-12-28 確認。管理端末での起動は Windows PowerShell 5.1 と .NET Framework 4.8.1 の [ProcessStartInfo.Arguments](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.processstartinfo.arguments?view=netframework-4.8.1)、[標準出力の転送](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.processstartinfo.redirectstandardoutput?view=netframework-4.8.1)、[非同期読み取り](https://learn.microsoft.com/en-us/dotnet/api/system.io.stream.readasync?view=netframework-4.8.1)、[標準入力](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.process.standardinput?view=netframework-4.8.1)、[WaitForExit](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.process.waitforexit?view=netframework-4.8.1)、OpenBSD 7.4 の [ssh](https://man.openbsd.org/OpenBSD-7.4/ssh.1) と [転送の制限](https://man.openbsd.org/OpenBSD-7.4/ssh_config.5) を参照した。起動側では転送を明示的に無効化し、アプリ名と保存先の選択に限定する。返答の 4 行は長さ、文字、保存名、証明書指紋の形式、ソケットの親パス、コードを照合する。別の SSH 接続で転送を張るため、ソケットを予測して先に待ち受ける必要がない。[オフライン試験](../tests/rdp-control.ps1) は固定した合成データだけで起動、再開、拒否、プロセス境界での受信と入力終了を調べる。

2026-12-28 確認。Windows 11 のクライアント用に [Windows PowerShell 5.1 のプロセス起動](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.management/start-process?view=powershell-5.1)、[ファイルの照合](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/get-filehash?view=powershell-5.1)、[実行ポリシー](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.core/about/about_execution_policies?view=powershell-5.1) と [NetTCPIP](https://learn.microsoft.com/en-us/powershell/module/nettcpip/get-nettcpconnection?view=windowsserver2025-ps) を参照。比較用に [Get-WinEvent](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.diagnostics/get-winevent?view=powershell-7.5) を使用。

2026-12-28 確認。Windows PowerShell 5.1 の [Get-WinEvent](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.diagnostics/get-winevent?view=powershell-5.1) を使い、対象の [ProcessID](https://learn.microsoft.com/en-us/windows/win32/wes/eventschema-execution-systempropertiestype-element) と時刻で絞り込む。Windows の比較では .NET の [UserInteractive](https://learn.microsoft.com/en-us/dotnet/api/system.environment.userinteractive?view=net-10.0) と [SessionId](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.process.sessionid?view=net-10.0) が 0 かどうかも記録する。ダイアログの内容や人が操作可能な状態かどうかは観測していない。

2026-12-28 確認。ポートの指定は [ssh(1) の -p、-L、-G](https://man.openbsd.org/OpenBSD-7.5/ssh.1) に従います。PowerShell 5.1 の [入力ストリームの SHA-256](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/get-filehash?view=powershell-5.1) と .NET Framework 4.8.1 の [FileMode.CreateNew](https://learn.microsoft.com/en-us/dotnet/api/system.io.filemode?view=netframework-4.8.1) で、検査したバイト列から別の設定を作り、既存のファイルを上書きしません。

## Windows の比較ジョブ

[Windows TLS の切り分け](../tests/rdp-schannel.ps1) では別プロセスが 127.0.0.1 の使い捨て相手へ X.224、TLS、合成した初期設定の順に送信します。起動元から匿名パイプで渡した公開証明書 1 枚をその接続だけで指定します。OS の信頼ストアと mstsc の設定を変更しません。サーバーの署名、期限、ホスト名とループバック IP、接続先の証明書のバイト列を照合し、証明書検証の例外を成功扱いにしません。結果は `Schannel` として標準クライアントと別に記録します。参照先は .NET 10 の [SslStream](https://learn.microsoft.com/en-us/dotnet/api/system.net.security.sslstream.authenticateasclient?view=net-10.0)、[接続ごとの検査設定](https://learn.microsoft.com/en-us/dotnet/api/system.net.security.sslclientauthenticationoptions.certificatechainpolicy?view=net-10.0)、[信頼の対象](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.customtruststore?view=net-10.0)、[ホスト名の照合](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509certificate2.matcheshostname?view=net-10.0) です。実際の版を比較時に記録します。

[専用の試験](../tests/rdp-windows.ps1) は [使い捨て GitHub ホスト](https://docs.github.com/en/actions/reference/workflows-and-actions/variables) で、インストール済みの `mstsc.exe /public` で 5 回、接続ごとに別の証明書とポートを使います。直接指定の試験は高さ 432 で TLS 上限 1.3 と 1.2 を各 1 回、高さ 768 で上限 1.3 を 1 回実行します。ファイルの試験は両方の高さで上限 1.3 を各 1 回、配布用の CRLF ファイルと SHA-256 が一致することを確認してループバックのポートだけを置き換えます。比較用の相手は 127.0.0.1 の一時ポートに限り、PE 実行機能、デスクトップ、資格情報の受け付けがありません。ダイアログ操作、信頼ストアやポリシーの変更を行いません。ファイルの警告で停止した場合も、その警告を許可せず終了します。

接続前に同梱スクリプトの引数と設定の検査を通信なしで試します。[Windows の OpenSSH](https://learn.microsoft.com/en-us/windows-server/administration/openssh/openssh-overview) がある場合は [ssh -G の仕様](https://man.openbsd.org/OpenBSD-7.5/ssh.1) を基に、架空のローカル転送設定を読み取れるかを確認します。実際の転送の認可や通信は試しません。接続後は起動した mstsc のプロセス ID と開始時刻で絞り込み、参照可能ならクライアントのイベント番号、226 の前後の状態・事象・エラー番号と 1026 の数値の切断理由だけを追加で記録します。クライアント側が切断した後、イベントの記録のために最大 2.5 秒だけ待ってから比較用プロセスを終了します。証明書の内容、利用者名やイベント本文は収集しません。

接続段階ごとの経過ミリ秒と、試験で起動した標準クライアントの主ウィンドウが見つかったかを記録します。.NET 10 の [Process.Refresh](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.process.refresh?view=net-10.0) と [MainWindowHandle](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.process.mainwindowhandle?view=net-10.0) を参照し、同じ実行ファイルと開始時刻を確かめてから調べます。400 ms ごとの標本であり、短時間だけの表示や隠れた窓は検出できない場合があります。窓の題名、メッセージ本文、入力値、画像は取得しません。窓を検出してもダイアログの種類や切断の原因は断定できません。

2026-12-28 確認。比較機で .NET 10 の UI Automation が使える場合、試験用の [プロセス ID](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.processidproperty?view=windowsdesktop-10.0) でデスクトップ直下だけを [検索](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.findall?view=windowsdesktop-10.0) し、[各状態](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.getcurrentpropertyvalue?view=windowsdesktop-10.0) の数を記録します。top は窓の総数、shown は画面外でない窓、outside は画面外の窓、modal は [モーダル](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.windowpattern.ismodalproperty?view=windowsdesktop-10.0)、blocked は [モーダルによる操作待ち](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.windowinteractionstate?view=windowsdesktop-10.0)、disabled は無効な窓です。取得不可、他プロセスの窓、16 個を超える場合は個別の数を報告しません。未対応のプロパティは数えません。試験側が打ち切った場合は終了コードの代わりに stopped を記録します。利用者向けの起動スクリプトにはこの観測機能を含めません。

2026-12-28。試験用 mstsc の窓の下で、同じ PID の [ボタン](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.controltype.button?view=windowsdesktop-10.0) に限定します。[複合条件](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.andcondition.-ctor?view=windowsdesktop-10.0) に [名前の一致](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.nameproperty?view=windowsdesktop-10.0) を加え、あらかじめ決めた英語表記が [見つかるか](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.findfirst?view=windowsdesktop-10.0) だけを調べます。buttons はボタン数、fixed は一致した項目の識別子です。表示内容をログに転記しません。英語以外の表示や別の表記は一致しない場合があります。確認操作や入力、証明書の登録は行いません。

ログの `transport` には、未接続の `none`、TCP のみの `tcp`、X.224 選択の `x224`、TLS 確立の `tls`、クライアント設定の取得まで進んだ `gcc` のいずれかが出ます。証明書の確認待ちなどで止まる可能性があります。いずれも画面表示やキー入力の合格には数えません。

## Pod のデスクトップに接続する

[広いアプリ一覧](deploy.md#1024--768-でメモ帳を-13-行にする) に接続するときは、下の例を次の組合せに合わせます。管理端末のコマンドは事前に画面を指定します。接続者から寸法の変更は受け付けません。

| Pod の画面 | コンテナ内のコマンド | 管理端末のコマンド | Windows の接続ファイル |
|---|---|---|---|
| 通常 | `/seat --workspace export /exchange/private` | `tools/rdp-link serve "$link"` | `InchikiBox.rdp` |
| `desk720`、`desk720-reverse` | `/seat --workspace-720 export /exchange/private` | `tools/rdp-link serve720 "$link"` | `InchikiBox-768.rdp` |

広い画面で例のセッション名を使うと、`NS=ib-4-east-desk720`、`pod=inchiki-desk720` です。手動の SSH 転送に代えて `Open-InchikiBox.ps1` を使う場合は `-Tall` を指定します。[kubectl exec](https://kubernetes.io/docs/reference/kubectl/generated/kubectl_exec/) は v1.38 のオプションを確認しています。

[予定表と日別メモの 4 窓](deploy.md#予定表と日別メモを-4-窓で開く) でも同じ転送方法を使います。デスクトップごとに専用の作業ディレクトリと転送先を用意してください。

[導入済みのメモ帳を動かす Pod](deploy.md) に対する管理者用の経路です。Pod を操作する権限は管理端末だけに置きます。転送先を間違えないよう、名前空間、Pod 名、Pod の UID と担当セッションを照合します。管理端末も Linux で、SSH 転送の接続先になります。ディレクトリ、SSH アカウントと権限は実験ごとに分けてください。同じアカウントで複数顧客を預かれるかは検証していません。

管理端末で `tools/host && tools/rdp-node fetch && tools/rdp-client` を済ませ、次を Bash で実行します。`NS` と `pod` は確認済みの値に置き換えます。バイナリを運ぶため TTY は割り当てません。

```bash
(
    set -eu
    source tools/workspace-env
    NS=ib-4-east-desk
    pod=inchiki-desk
    link=$(tools/rdp-link prepare)
    kubectl --cache-dir="$PWD/build/cache/kubectl" -n "$NS" exec -i "$pod" \
        -c runtime -- /seat --workspace export /exchange/private \
        <"$link/keys" >"$link/pixels" &
    tx=$!
    trap 'kill "$tx" 2>/dev/null || true; wait "$tx" 2>/dev/null || true' EXIT
    tools/rdp-link serve "$link"
)
```

SSH サーバーが Unix ソケットへの転送を許可する構成で、管理端末に表示されるパスで上記の SSH 転送を行い、表の該当する接続ファイル を開きます。扱うのは操作イベントと画面だけです。Pod に Node.js、秘密鍵、TCP の待受や Service は追加しません。接続を終えるには保存してから管理端末で Enter を押します。Pod 内のアプリは独立して動き続けます。もう一度つなぐ場合は転送からやり直します。

`tools/host && tools/unit && tools/oci && tools/rdp-node fetch && tests/rdp-link && tests/pod-inkpad --rdp --installed` で、生成した Pod 定義から 2 組のコマンドをローカル起動します。別セッションのコード拒否、同名文書の個別編集、セッション内のコピー・貼り付け、再接続、アプリの再起動、転送路の片付けを確認します。`kubectl exec`、RBAC、実クラスタでの通信遮断と永続ボリューム隔離は未検証です。

## 保存したデスクトップのコンピューター名

RDP 終了後、`RESUME` 行にある保存名を指定して Linux で `tools/rdp-hostname "$volume"` を実行します。`volume` は `build/desk720.XXXXXXXX` などの保存先です。出力は `IB-` と 12 桁の英数字からなる内部名です。ゲストに対する `GetComputerNameW` の結果、環境変数、もう一方の ISA の照会結果を比較します。保存先を開いている間は排他ロックにより照会できません。

この名前を確認しても Tailscale には登録されません。[Windows 版の導入状況](tailscale.md) を参照してください。RDP を SSH 経由で試すときの接続先は転送を開いた手元の `127.0.0.1:13389` です。

### TLS を要求する応答の直後に再接続する

暗号化を提案しない相手には SSL_REQUIRED_BY_SERVER を返す。[以前の ARM64 試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52273624071/job/161656412442) ではその直後の再接続時に書き込みが EPIPE で失敗した。応答を受け取った相手が書き込み側を開いたままだと、サーバーで前の接続が残っていた。

[再現試験](../tests/rdp/refusal.cjs) は相手の送信側を閉じずに 12 本連続で拒否を確認する。拒否の応答を送信し終えた時点で未認証のソケットを破棄し、その接続枠を解放する。暗号化、セッションコード、操作中の二重接続拒否の条件は変えていない。

`tests/rdp-check` に含めた。単体で再現する場合は `source tools/workspace-env`、`tools/rdp-node verify` の後に `build/rdp-node/node --no-addons --no-global-search-paths tests/rdp/refusal.cjs` を実行する。

### 比較中の再接続を数える

2026-12-28。Windows の比較用サーバーは初期設定前にクライアントが切断すると、既存の 2.5 秒の待ち時間に限って同じループバックのポートと証明書で次の接続を待ちます。最大 3 本、同時に扱うのは 1 本、試行全体は 15 秒までです。`connections` 行が接続回数を、`prior` 行が先行した各接続の到達点を示します。設定を受け取ればそこで終了し、ログインもデスクトップ接続も行いません。

Linux の `tests/rdp/observer.cjs --self` は TLS 1.2 と 1.3 の両方で、2 回の暗号化後の切断、重なった 1 接続の拒否と、3 回目に初期設定を受け取るところまでを確認します。`tests/rdp-check` から実行できます。Windows 標準クライアントが再接続するかは実測結果で別に判断します。

## 組織が管理するサーバー証明書

この方式は、管理者本人が発行を許可されたサーバー証明書を持ち、Windows で既にその発行元を信頼している場合に限ります。管理者の専用キット内に [Linux 側の要件](../deploy/rdp-linux.md#組織で管理するサーバー証明書を使う) を満たす `build/rdp-identity/station.crt` と `station.key` を用意します。証明書や鍵は配布していません。IP の SAN は SSH 転送先の 127.0.0.1 です。

`Start-InchikiBox.ps1` の既存の引数に `-ManagedTls` を付けて起動します。新規作成の場合の例です。

```powershell
.\Start-InchikiBox.ps1 -Login $Login -Kit $Kit -Desktop desk720 -ManagedTls
```

再開でも同じスイッチを使います。Linux で先に起動する場合は `tools/rdp-start managed new desk720`、Windows では `Open-InchikiBox.ps1` に `-Tall -ManagedTls -TlsSha256 $Fingerprint` を付けます。`$Fingerprint` は SSH で確認した SHA-256 の値で、大文字の 2 桁ずつをコロン区切りにします。既定の自己署名モードで作った保存先と分けます。

Windows では [SslStream の失効確認付きの検証](https://learn.microsoft.com/en-us/dotnet/api/system.net.security.sslstream.authenticateasclient?view=netframework-4.8.1) と指紋の一致が必要です。組織の失効情報が取得できず検証に失敗した場合も停止します。検査は別接続です。mstsc 自身には [authentication level 1](https://learn.microsoft.com/en-us/azure/virtual-desktop/rdp-properties#authentication-level) の接続ファイルを渡し、サーバー認証の失敗時は接続を中止させます。未署名の接続ファイルを開く際の確認は残ります。信頼ストアやポリシーは変更しません。

2026-12-29、Windows 11 26H2 向けに [RDS の証明書要件](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remote-desktop-services-certificates)、Node.js 24.21.0 の [X509Certificate](https://nodejs.org/download/release/v24.21.0/docs/api/crypto.html#class-x509certificate) と [TLS](https://nodejs.org/download/release/v24.21.0/docs/api/tls.html) を参照しました。Linux 側が確認するのは形式、鍵の対応、有効期間、IP、用途、同梱された中間証明書の署名と順序です。Windows の信頼判定はクライアントで行います。

## 共有日記

Linux の配布物で `tools/rdp-start new journal`、Windows の起動補助では `-Desktop journal` を選びます。ソースツリー内の検証は `tools/rdp-notes new journal` です。最初の接続手順はメモ帳と共通です。

1. 左の x64 窓で入力欄をクリックします。「会議の予定」、Enter、「東京」、Enter を 2 回、「午後三時」の順に入力します。
2. 接続を切り、同じ起動中のデスクトップに再接続します。左の欄には未保存の 4 行が残ります。
3. Ctrl+S で「名前を付けて保存」を表示し、既定の「日記」を確定します。右の ARM64 窓で「開く」を押し、`日記.txt` を選択して Enter を押します。2 つの窓に同じ改行と空行が表示されます。
4. 保存を確認してから窓を閉じます。起動時に表示された `resume` コマンドで再起動し、「開く」から同じファイルを選びます。切断とプロセス終了で未保存の入力の扱いが変わります。

文書は BOM 付き UTF-16LE で最大 1,024 符号単位です。保存先はそのデスクトップの仮想ボリュームです。2 個のプロセスは独立してファイルを読み込みます。同時編集の自動マージや別の顧客との共有は行いません。`tests/owned-document --journal` では左右の CPU を入れ替えた試験も実行します。

## 作業記録

配布物では `tools/rdp-start new worklog`、ソースツリーでは `tools/rdp-notes new worklog` で起動します。Windows 側の起動補助に指定する値は `-Desktop worklog` です。どちらの Linux 用パッケージでも左は x64、右は ARM64 の自作 PE です。

1. 左で「情報」「注意」「異常」のいずれかをクリックします。F2 でも切り替わります。本文は 1 行で 21 文字までです。Enter で今回の履歴に追加します。
2. 右の上部で絞り込みます。F3 でも選べます。上下キーで古い行まで移動し、Ctrl+C で本文をコピーできます。左の入力欄に Ctrl+V で貼り付けられます。
3. 右の「保存」か Ctrl+S で、絞り込みの有無にかかわらず、今回の直近 16 件までを仮想ファイル `作業記録.tsv` に上書き保存します。保存した履歴を開いている間は上書きできません。
4. Esc は両方の窓を終了します。再起動は先に表示された `RESUME` のコマンドを使います。右で「開く」か Ctrl+O を選ぶと保存した履歴を確認できます。F5 で今回の履歴に戻ります。

切断してもプロセスが動いていれば、入力途中の内容や今回の履歴は残ります。セッション終了後、保存していない記録は復元できません。Windows の監査ログの保管には使えません。

## 通知領域

配布物の Linux 側では `tools/rdp-start new iconarea`、ソースツリーでは `tools/rdp-notes new iconarea` を実行します。Windows 側の起動補助には `-Desktop iconarea` を指定します。x64 の「受信箱」と ARM64 の「作業メモ」は、通知操作だけを試すための自作アプリです。実際のメールや外部のサービスには接続しません。

1. 右下の封筒かメモにポインターを合わせると、対応する名前が出ます。左クリックすると該当する窓の確認回数が増え、右クリックでその窓の回数が 0 に戻ります。
2. 「一時的に隠す」を押すと残ったアイコンが右に詰まります。「再表示する」で戻せます。「登録を解除」と「再登録する」ではアイコン自体を作り直します。
3. ボタンを押したまま接続を切ると、そのクリックは取り消されます。同じセッションへの再接続なら回数は残ります。セッションを終了してから再開した場合は 2 窓とも 0 から始まります。回数はファイルに保存しません。
4. RDP クライアントが Windows キーをリモート側に渡す設定なら Win＋B で封筒に黄色い枠が付きます。左右キーで選び、Esc で窓に戻ります。封筒では Enter または Space で加算し、Shift＋F10 でリセットします。古い通知形式を使うメモ側では、いずれのキーでも右クリックと同じリセット操作になります。接続元でショートカットが処理される場合は右下のアイコンを直接クリックできます。
5. 受信箱で「通知を送る」を押し、続いて作業メモでも同じボタンを押します。右下に出た受信箱の通知を押すと、受信箱だけが 1 回増え、次に作業メモの通知が出ます。
6. 「通知を消す」や「待機を取消」なら回数は変わりません。何もしない場合は表示から約 10 秒で通知が消え、その窓に時間切れと表示されます。

`tests/notification-ui` は両アプリの ISA と起動順を入れ替え、32 枚を 4 通りで照合します。さらに 1 通りでは時間切れ前後の 2 枚も検査します。`tests/rdp-check` は RDP の入力と画面転送で共通の 32 枚を検査します。通知の履歴、音、実際のメールの送受信は対象外です。

## 導入済みのメモ帳

配布物の `tools/rdp-start new paper` は新しい専用の保存領域を作り、同梱の自作 MSI から ARM64 のメモ帳を導入します。起動元は x64 です。ホストの CPU にかかわらず同一の MSI と PE を使います。Windows の起動スクリプトでは `-Desktop paper` を指定します。ソースから試す場合はビルド手順と `tools/rdp-node fetch` を済ませ、初回に `tools/author-msi --desktop-application` を実行してから `tools/rdp-notes new paper` を使います。

画像付きメモ帳は `tools/rdp-start new notebook` または `-Desktop notebook` で起動します。こちらは ARM64 の起動元と x64 のメモ帳の組み合わせです。表示されるアイコンを自作 MSI のショートカットから読み取ります。ソースから使う場合は `tools/author-msi --icon-application` を実行してから `tools/rdp-notes new notebook` で起動します。

1. 製品名、版、実行ファイルの CPU とサイズを確認します。F5 で製品を読み直せます。
2. 「開く」または Enter でメモ帳を開きます。Enter で次の行に移動し、Ctrl+S で 5 行分のメモを保存します。Ctrl+W で閉じた後は「開く」で再表示できます。保存を確認してから終了してください。
3. 次回は起動時に表示された `tools/rdp-start resume build/paper.XXXXXXXX` を使います。Windows 側からは `-Resume build/paper.XXXXXXXX` です。XXXXXXXX は保存先ごとに変わります。画像付きなら `tools/rdp-start resume build/notebook.XXXXXXXX` または `-Resume build/notebook.XXXXXXXX` を使います。保存先は別々です。再開時には MSI を再実行しません。

パッケージの保管枠は 4 MiB。管理側で指定した 1 件の製品とショートカットを使う動作試験です。ほかのインストーラーやユーザー指定の PE を受け取る機能、サービス登録とドライバーの検証は含みません。

### オフラインで起動待ちと応答待ちを分ける

[Windows 11 ARM64 での試験記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52862537803/job/163647445087) で PowerShell 5.1 の模擬応答が時間内に完了しなかった。どの段階で時間を要したか当該記録では分からない。[試験](../tests/rdp-control.ps1) では子プロセスが準備完了の 1 バイトを送るまで最長 60 秒、続く 4 行の読み取りには従来通り最長 20 秒を割り当て、所要時間を別々に出力する。準備前の EOF と別の値は拒否する。試験専用のバイトは実際の SSH 上には送らず、接続時の制限も変更しない。参照は .NET Framework 4.8.1 の [Stream.ReadAsync](https://learn.microsoft.com/en-us/dotnet/api/system.io.stream.readasync?view=netframework-4.8.1)、[Task.Wait](https://learn.microsoft.com/en-us/dotnet/api/system.threading.tasks.task.wait?view=netframework-4.8.1)、[Stopwatch](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.stopwatch?view=netframework-4.8.1)。

## 仮想デバイスを操作する

| Linux での開始 | Windows の起動引数 | 操作側 | 仮想ドライバー |
|---|---|---|---|
| `tools/rdp-start new meter` | `-Desktop meter` | ARM64 | x64 |
| `tools/rdp-start new meterarm` | `-Desktop meterarm` | x64 | ARM64 |

ソースツリーではビルドと `tools/rdp-node verify` の後、`tools/rdp-notes new meter` または `tools/rdp-notes new meterarm` を指定します。Windows 側は接続用のスクリプトと RDP 設定を使用します。自作の SYS は Linux 側だけにあり、仮想バス内で実行します。

1. 起動直後は左の現在値が 17、右側は「未保存」です。F3 を押すと未保存であることを通知します。
2. 右キーか「増やす」で 18 にして F2 を押します。右の保存値も 18 になります。接続だけを閉じ、同じデスクトップへ接続すると両方の値が残っています。
3. 左キーか「減らす」で 17 にしてから F3 を押すと、装置が 18 に戻ります。F5 は最新の属性を読み取ります。
4. 終了後は表示された `resume` コマンドを使います。装置とアプリは再起動するため左は 17、右は前回の保存値です。F3 で復元できます。

テストは `tests/device-meter` と `tests/rdp-check` です。自作アプリの [確認内容](results.md#仮想デバイスの操作画面) のほか、RDP での初回描画、操作、切断、再接続、保存領域を使う再起動を照合します。

### 仮想デバイスの応答時間と同時起動

ローカルの RDP 接続で 1、2、4 画面を個別に測ります。調整用の最初の操作で各画面の保存値を 18、19、20、21 に分けます。各画面は、現在値を 1 減らす操作と保存値を戻す操作を交互に 32 回繰り返します。いずれも仮想 SYS で入出力が発生します。入力前から対応する画面全体が届くまでの時間を集計します。初回接続、接続したままの待機、操作、切断した状態の待機、再接続を別々に記録します。

```bash
source tools/workspace-env
tools/host
tools/unit --dirunit
tools/rdp-node verify
for profile in meter meterarm; do
    tools/rdp-profile "--$profile" | tee "build/$profile-profile.tsv"
    tests/rdp-records "--$profile"
done
```

各アプリが同じファイル名で別々の値を保存し、終了後にはホスト側の独立した検査で保存領域とファイルの内容を読み直します。1 つの画面の 32 回、2 画面の計 64 回、4 画面の計 128 回の分布を区別してください。0.5 秒の待機中に CPU のカウンターが進まない場合もあり、長時間のアイドル性能は別途測定が必要です。

### デバイスの管理

| Linux キット内での新規起動 | Windows 側の指定 | 操作するアプリ | 解釈する SYS |
| --- | --- | --- | --- |
| `tools/rdp-start new inventory` | `-Desktop inventory` | ARM64 | x64 |
| `tools/rdp-start new inventoryarm` | `-Desktop inventoryarm` | x64 | ARM64 |

1. 左で「仮想メモリ装置 0」を選びます。上下キーでもルートと装置を切り替えられます。実行中のアプリが読み出したデバイス ID は右上に出ます。
2. 数字キーで 4、2 の順に入力します。左の管理番号が 42 になったら F2 か「保存」を押します。右の登録済み欄に 42 が出ます。
3. 一度切断して再接続し、保存された画面を確認します。右キーで下書きを 43 にし、F5 で 42 に戻せます。
4. 終了前に表示された `resume` コマンドから再開します。「削除」を一度押し、F5 で取り消すと 42 が残ります。「削除」に続けて「削除を実行」を押すと番号が消え、次回は未登録と表示されます。

ソースツリーからの入口は `tools/rdp-notes new inventory` です。起動前に `tools/rdp-node fetch` で管理側の Node.js を用意します。自作の [アプリ](../tests/inventory) と [SYS](../tests/nodedriver) は Linux の互換層で動き、Windows ホストの装置・ドライバーには触れません。保存先はこの起動プロファイルとセッション専用です。

[管理番号の保存と再開](deploy.md#管理番号の保存と再開) に同時接続の試験手順がある。`tools/rdp-profile --inventory` と `tools/rdp-profile --inventoryarm` は、各セッションで管理番号を保存してから、右キーで編集中の値を 1 増やす操作と F5 で再読込する操作を交互に送り、画面の一致までを測る。保存は操作時間に含めない。接続中と切断中の待機をそれぞれ 500 ms 測定する。ループバックでの結果には外部回線の遅延は含まれない。

### 通信モニターの応答時間と同時起動

ソースツリーで `tools/host`、`tools/unit --dirunit` と `tools/rdp-node fetch` を済ませた後、外部ネットワークを使わず実行できます。

```bash
set -euo pipefail
source tools/workspace-env
tests/folio-ui traffic
tools/rdp-profile --traffic | tee build/traffic-profile.tsv
tests/rdp-records --traffic
```

1、2、4 セッションで起動、接続したままの待機、操作、切断中の待機、再接続を別々に測ります。1 セッションは同じデスクトップの x64 と ARM64 の 2 プロセスを含みます。

最初の 3 回の送信後、左から IPv4 で 24 バイト、右から IPv6 で 1,024 バイトを交互に 16 組送ります。各クリックから、受信結果を含む両ウィンドウの画素がすべて一致するまでの時間です。中継、RDP 圧縮・復号、試験クライアントでの画像照合を含み、インターネットの往復時間は含みません。再接続時に双方とも合計 18,072 バイトの最終画面が復元され、終了時にディスク上のファイル数がゼロであることも確認します。

### 画面の処理時間を切り分ける

`tools/rdp-profile --traffic` は実際に入力して画面の変化を待ちます。復号と RDP 変換の処理時間を切り分けるには、`tools/check` と `tools/rdp-node fetch` の後で次を実行します。

```bash
source tools/workspace-env
set -o pipefail
tools/rdp-compare | tee build/rdp-replay.tsv
tools/rdp-replay-records local <build/rdp-replay.tsv >build/rdp-replay-checked.tsv
tests/rdp-replay
```

32 回の画面変化をいったん記録し、同じプロセス内で全幅比較と行別の変更範囲を用いる方法を交互に実行します。各方式の復号、矩形と圧縮データの作成、両処理を続けて行う場合をそれぞれ 24 回測ります。各行の時間は 1 更新あたりの平均です。CPU 時間と経過時間の単位は µs です。送出前のバイト列と復号後の画像のハッシュが合わない場合は停止します。計測中の実ネットワーク、ログイン、操作遅延は含みません。

[両 CPU の記録例](traffic-replay-31a96a18-ci.tsv)は `tools/rdp-replay-records saved-ci 31a96a1879e180e6a1fdd704c04311e58811882b <docs/traffic-replay-31a96a18-ci.tsv` で再検査できます。完走した検証のログには `tools/ci-log RUN | tools/rdp-replay-records ci` を使います。更新の重複、欠落、異なるコミットや実行先の混在を検出します。
