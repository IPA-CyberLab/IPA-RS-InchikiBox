# Windows 標準の「リモート デスクトップ接続」で試す

自作の文書一覧とメモ帳を 1024 × 384 の 1 画面で操作する実験です。手元の Windows には `mstsc.exe` と、文末の転送形式に対応する OpenSSH クライアントを使います。接続先は、本人だけが使う Linux の検証用アカウントです。Windows のパスワードや組織の資格情報は入力しないでください。自作クライアントで再現した範囲と標準クライアントでの試験状況を [結果](results.md#rdp) に分けています。

## 配布物から開始

Linux 側の CPU に合う `InchikiBox-Linux-x86_64.tar.gz` または `InchikiBox-Linux-aarch64.tar.gz` だけを展開します。信頼できる経路で SHA-256 を確認し、所有者以外がアクセスできない短いパスを使います。アーカイブを展開したディレクトリで `tools/rdp-start new` を実行します。コンパイラは不要です。初回だけ取得が必要な Node.js の検証を含みます。Windows 側のファイルは Linux 用にも、`InchikiBox-Windows.tar.gz` にも同じ内容で入っています。Windows では `tar.exe -xf .\InchikiBox-Windows.tar.gz` で取り出せます。

再生成はレビュー済みのコミットで `tools/rdp-package` を実行します。出力は `build/rdp-release/` です。ビルド環境で `tools/unit && tools/rdp-node fetch && tests/rdp-package` を実行すると、両方のアーカイブを展開し、PE とホストの CPU を検査して、手元用の配布物で起動・編集・再読込を確認します。

## Linux 側でソースから開始

リポジトリ直下で、[ビルド環境](../README.md) と SSH ログインを用意します。初回に外部から取得するのは、版とハッシュを固定した任意のホスト用 Node.js です。PE はリポジトリのものをそのまま使います。実行中に取得や外部接続は行いません。

```bash
source tools/workspace-env || exit 1
tools/host && tools/rdp-node fetch && tools/rdp-client && tools/rdp-notes new
```

端末は開いたままにします。`RESUME` の後ろは同じ文書を再び開くコマンドです。`TLS SHA-256` は証明書の指紋、`RDP` の後ろはソケットの絶対パス、`CODE` はこの起動だけの秘密の接続コードです。ほかの利用者が読めるログ、シェル引数や接続ファイルにコードを書かないでください。

## Windows 側で接続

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

4. この設定ファイルは未署名です。接続先は `127.0.0.1:13389` のみです。クリップボード、ドライブ、プリンター、マイクなどはすべてオフのままにします。見覚えのない要求や資格情報の入力欄が出たら中止します。組織で NLA が必須の場合や未署名ファイルが禁止されている場合は利用できません。ポリシーは変更しません。
5. 接続先の証明書は起動ごとに作る自己署名のサーバー証明書です。証明書を表示し、SSH 端末の `TLS SHA-256` と照合します。SHA-256 が表示されない場合、公開証明書だけを **DER エンコードのバイナリ X.509** で保存し、`Get-FileHash .\station.cer -Algorithm SHA256` で確認できます。コロンを除いた 64 桁が一致しない場合、確認できない場合は接続しません。信頼ストアへの追加や警告の恒久的な無効化は不要です。
6. 日本語の接続画面で `CODE` の 32 桁を半角英数で入力し、Enter を押します。Backspace で 1 桁、Esc で入力全体を消せます。連続 3 回失敗すると該当の受付を終了します。接続開始後の TLS と画面準備、コード入力には各 120 秒の上限があります。

## 操作と終了

- 文書一覧の「開く」か Ctrl+O で、左の x64 プロセスから右の ARM64 プロセスを起動します。Ctrl+A で選択して編集し、Ctrl+S で保存します。確認用にはまず半角英数を使ってください。RDP の Unicode 入力と日本語の描画を試験しています。Windows 側の IME の未確定文字や変換候補の転送は未検証です。
- RDP のウィンドウを閉じても Linux のアプリは残ります。SSH 転送を維持したまま同じファイルを開き、同じコードで再接続します。閲覧者は一度に 1 人です。
- 終了するときは保存してから切断し、Linux の端末で Enter を押します。転送用の SSH も Ctrl+C で閉じます。実験用デスクトップには起動から 900 秒、プロセスごとに CPU 30 秒などの制限があります。秘密鍵はメモリ内で生成し、公開証明書とソケットは終了時に片付け、文書は `build/notes.XXXXXXXX/session` に残します。
- 保存した領域から起動するには、先ほどの `RESUME` の後ろを実行します。例は `tools/rdp-notes resume build/notes.XXXXXXXX` です。次回のパス、指紋、コードはすべて新しいものを使います。保存前の編集内容はプロセスの終了をまたいで残りません。

## 実装と試験

```bash
tools/host && tools/unit && tools/rdp-audit && tools/rdp-node fetch && tests/rdp-check
```

[接続処理](../rdp/connection.cjs) はアクセス権 0600 の AF_UNIX ソケットで受け、TLS 1.2 / 1.3 のみを選択します。SSH トンネルのローカル端はループバック限定です。Linux 側に TCP の待受、公開 Service、RDP 用のファイアウォール例外はありません。別 UID でのホスト運用、セッションへの接続認可と監査、顧客間の完全な隔離は未検証です。同じ Linux UID のプロセスからは秘密を保護できません。本番環境や未知の PE には使わないでください。

[自作試験クライアント](../tests/rdp/client.cjs) はサーバーの符号化処理を共有せず、分割されたビットマップを画面に復元し、直接取得した各段階の SHA-256 と照合します。`build/rdp-saved.ppm` には保存直後の画面が残ります。[実際のコマンドの試験](../tests/rdp/launch.cjs) ではプロセスを再起動してファイルの検査も行います。サーバー本体から PE の選択、パス、引数を変更できません。

今は固定画面の 16 / 24 ビット、低速パスの入力、差分描画、出力停止と再表示に対応します。CredSSP、NLA、音声、ファイル、クリップボードや機器の転送、動的解像度、マルチモニター、UDP は未対応です。接続に失敗したら Linux の `RDP` に続く段階とエラーのみを確認し、`CODE` や入力文字列を含む端末全体を公開しないでください。

## 一次資料

2026-12-28 確認。[mstsc の起動引数](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/mstsc)、[RDP ファイルの設定](https://learn.microsoft.com/en-us/azure/virtual-desktop/rdp-properties)、[Windows の警告と発行元](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remotepc/understanding-security-warnings)、[Windows の OpenSSH](https://learn.microsoft.com/en-us/windows-server/administration/openssh/openssh-overview)、[ssh のローカルポートからリモートソケットへの転送](https://man.openbsd.org/ssh.1)。Windows 11 の更新や管理ポリシーによる表示差を含め、確認した組み合わせだけを [結果](results.md#rdp) に記録します。

## Windows の比較ジョブ

[専用の試験](../tests/rdp-windows.ps1) は [使い捨て GitHub ホスト](https://docs.github.com/en/actions/reference/workflows-and-actions/variables) で、インストール済みの `mstsc.exe /public` で 3 回、接続ごとに別の証明書とポートを使います。直接指定の試験は TLS 上限 1.3 と 1.2 で各 1 回、ファイルの試験は配布用の CRLF ファイルと SHA-256 が一致することを確認してループバックのポートだけを置き換えます。比較用の相手は 127.0.0.1 の一時ポートに限り、PE 実行機能、デスクトップ、資格情報の受け付けがありません。ダイアログ操作、信頼ストアやポリシーの変更を行いません。ファイルの警告で停止した場合も、その警告を許可せず終了します。

ログの `transport` には、未接続の `none`、TCP のみの `tcp`、X.224 選択の `x224`、TLS 確立の `tls`、クライアント設定の取得まで進んだ `gcc` のいずれかが出ます。証明書の確認待ちなどで止まる可能性があります。いずれも画面表示やキー入力の合格には数えません。

## Pod のデスクトップに接続する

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

管理端末に表示されるパスで上記の SSH 転送を行い、同じ `InchikiBox.rdp` を開きます。扱うのは操作イベントと画面だけです。Pod に Node.js、秘密鍵、TCP の待受や Service は追加しません。接続を終えるには保存してから管理端末で Enter を押します。Pod 内のアプリは独立して動き続けます。もう一度つなぐ場合は転送からやり直します。

`tools/host && tools/unit && tools/oci && tools/rdp-node fetch && tests/rdp-link && tests/pod-inkpad --rdp --installed` で、生成した Pod 定義から 2 組のコマンドをローカル起動します。別セッションのコード拒否、同名文書の個別編集、セッション内のコピー・貼り付け、再接続、アプリの再起動、転送路の片付けを確認します。`kubectl exec`、RBAC、実クラスタでの通信遮断と永続ボリューム隔離は未検証です。
