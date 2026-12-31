# Linux 用の日本語アプリと RDP 接続口

検証したい CPU の `InchikiBox-Linux-*.tar.gz` を本人専用の短いパスに展開し、このファイルのあるディレクトリに移動します。配布元とアーカイブの SHA-256 を別途確認してください。管理者権限は不要です。Linux の Bash、GNU ユーティリティ、curl、tar、xz と glibc が必要です。

```bash
tools/rdp-start new
```

Windows 側の `Start-InchikiBox.ps1` から SSH で起動する場合は上のコマンドを実行せず、このフォルダーで `pwd -P` を実行して得た絶対パスを Windows で `-Kit` に指定します。管理者本人が使う専用の配布先と SSH アカウントが前提です。

この例では文書一覧とメモ帳を起動します。画面からアプリを選ぶには `tools/rdp-start new desk` を実行します。番号 1 でメモ帳、2 で電卓、3 でカレンダーを起動できます。閉じた道具の窓も同じボタンで表示できます。メモは Ctrl+S で保存します。Esc でセッション終了です。

広い画面は `tools/rdp-start new desk720` で起動します。アプリ一覧、電卓、カレンダー、13 行のメモ帳を同時に開けます。Windows 側で `-Desktop desk720` を指定すれば 1024 × 768 の接続ファイルを選びます。転送だけを開始する場合は `Open-InchikiBox.ps1` に `-Tall` を付け、手動の場合は `InchikiBox-768.rdp` を開きます。保存先は 5 行の `desk` と別です。

ほかの例は `tools/rdp-start new calendar`（冬の予定表）、`tools/rdp-start new diary`（予定表と日別メモ）、`tools/rdp-start new sticky`（4 枚の付箋）、`tools/rdp-start new tray`（仕分け箱）、`tools/rdp-start new stamp`（絵工房）、`tools/rdp-start new courier`（回覧板）、`tools/rdp-start new journal`（共有日記）のいずれかを実行します。これらの画面のアプリ部分は 1024 × 384 です。1024 × 432 の接続設定では認証後に下の操作欄を使えます。どのアプリでも Windows の接続手順は共通です。付箋の保存は Ctrl+S、窓の切り替えは Alt+PageUp / PageDown です。

同梱物の検査後、初回だけ公式の Node.js v24.21.0 を取得し、アーカイブ、実行ファイル、ライセンスを照合します。オフラインで起動するには、同じ CPU 向けに接続を切る前に `tools/rdp-node fetch` を済ませます。ゲストは同梱した自作 PE に限ります。

RDP の接続を受けるプロセスは seccomp を必要とします。AF_UNIX 以外のソケット作成や、外部ソケットを標準入出力として渡す起動は拒否します。通常の端末で起動します。制限を設定できない場合は検証を中止します。共有アカウントで使わないでください。

Linux の端末は開いたままにします。Windows では同梱の `InchikiBox.rdp` と [手順](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/master/docs/rdp.md) を使います。SSH ホスト鍵、接続先、証明書の指紋を照合します。`CODE` は接続先の画面でだけ使う秘密です。外部から到達できるネットワークポートは開きません。

保存して RDP を切断し、この端末で Enter を押すと終了します。再起動は起動時の `RESUME` の後ろを実行します。保存データは表示された専用ディレクトリの `session` に残ります。予定表の選択状態はプロセスを終了すると失われます。削除や移動の前に控えてください。

`HOST` は Linux の CPU、`COMMIT` は対応するソースのコミットです。RDP は実験用です。NLA、任意の顧客アプリ、同一ホストでの顧客間の完全な隔離は未対応です。`LICENSE`、`THIRD_PARTY_NOTICES`、`fonts/OFL.txt` と [依存物の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/master/docs/licenses.md) を参照してください。

### Windows 内部名

終了後に `tools/rdp-hostname` の引数として `RESUME` 行の `build/` で始まる保存先を渡すと、Windows PE が読み出したコンピューター名を確認できます。出力は仮想ボリューム固有の内部名です。この操作は DNS 登録や Tailscale への参加を行いません。起動中、保存先が異なる場合や照合できない場合は表示できません。

### 組織で管理するサーバー証明書を使う

通常は一時的な自己署名証明書を作ります。組織の管理者が発行と配備を認め、Windows 側が既に信頼している専用の証明書があるときだけ `tools/rdp-start managed new desk720` を使えます。管理者本人専用のキットごとに `build/rdp-identity` を所有者のみのディレクトリ（0700）として用意し、下記の 2 ファイルを所有者のみが読める通常ファイル（0600 または 0400、各 16 KiB 以内）として配置してください。リンクは使えません。

- `station.crt` に PEM のサーバー証明書を先頭に置き、必要なら中間証明書を発行順に親へたどって 4 枚まで続けます。ルートは含めません。IP の SAN に 127.0.0.1、拡張鍵用途に Server Authentication が必要です。
- `station.key` に対応する暗号化されていない PKCS#8 PEM のサーバー秘密鍵を 1 個だけ置きます。RSA 2048 ビット以上で公開指数 65537、または EC P-256、P-384 が対象です。認証局の秘密鍵は使いません。権限を制限できない環境ではこの方式を使わないでください。

発行先は Windows から見た SSH のループバック転送先です。他のサービスや利用者と証明書や鍵を共有しないでください。鍵は配布物やゲストの保存先に入れません。起動時に読み取り、更新は起動し直して反映します。管理証明書で作成した保存先は `tools/rdp-start managed resume build/desk720.XXXXXXXX` で再開します。既定の保存先とは分けます。

### 導入済みのメモ帳

`tools/rdp-start new paper` は専用の保存領域を作り、自作 MSI から ARM64 のメモ帳を導入します。x64 の起動元で Enter を押すと開きます。Ctrl+S で保存し、Ctrl+W で閉じます。再起動時は最初に表示された `tools/rdp-start resume build/paper.XXXXXXXX` を実行してください。`new` を使うたびに別の保存先を作ります。Windows から開始する場合の指定は `-Desktop paper`、再開は `-Resume build/paper.XXXXXXXX` です。対象は同梱の自作アプリ 1 件です。

`tools/rdp-start new notebook` は ARM64 の起動元で、ショートカットのアイコンと x64 のメモ帳を表示します。Enter で開いて Ctrl+S で保存します。次回は起動時に表示された `tools/rdp-start resume build/notebook.XXXXXXXX` で再開します。`paper` のメモとは別々に保存されます。

### サービスの応答を確かめる

`tools/rdp-start new panel` で x64 サービスと ARM64 操作画面、`tools/rdp-start new panelarm` で ARM64 サービスと x64 操作画面を起動します。どちらの Linux ホストでも選べます。初回だけ、同梱した自作の試験用 MSI から 2 本を専用領域に導入します。

1. F5 か「応答を確認」で、別プロセスからの応答回数が増えることを確認します。
2. F2 か「詳細を表示」で停止要求の受付状態を確認できます。
3. 接続を切って同じ起動中の画面へ戻ると、応答回数が残ります。終了後、表示された `tools/rdp-start resume build/panel.XXXXXXXX` または `tools/rdp-start resume build/panelarm.XXXXXXXX` で開くと、登録したサービスが起動し、応答回数は 0 から始まります。

## 仮想装置の操作

`tools/rdp-start new meter` で ARM64 アプリと x64 SYS、`tools/rdp-start new meterarm` で x64 アプリと ARM64 SYS を起動します。自作の SYS は Linux 側の専用プロセスで解釈し、ホストのデバイスは使いません。

左右キーまたは「減らす」「増やす」で 1 から 99 の値を設定します。F2 は専用の保存領域に現在値を保存、F5 は装置への再照会、F3 は保存値の復元です。切断した画面に戻ると現在値を維持しています。終了後の再起動では表示された `tools/rdp-start resume build/meter.XXXXXXXX` または `tools/rdp-start resume build/meterarm.XXXXXXXX` を使います。装置は初期値 17 から始まり、F3 で前回の保存値に戻せます。

### 仮想装置の管理番号を保存する

`tools/rdp-start new inventory` で ARM64 アプリと x64 SYS を、`tools/rdp-start new inventoryarm` で x64 アプリと ARM64 SYS を組み合わせます。Windows 側にはアプリもドライバーも導入しません。

上下キーでルートと装置を切り替えます。装置を選び、01～99 の管理番号を数字キーで入力して F2 で保存します。左右キーでも番号を変更できます。F5 は未保存の操作を破棄して再読込します。削除は「削除」に続けて「削除を実行」を押します。終了後は表示された `resume` コマンドで再開できます。
