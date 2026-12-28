# Linux 用の日本語アプリと RDP 接続口

検証したい CPU の `InchikiBox-Linux-*.tar.gz` を本人専用の短いパスに展開し、このファイルのあるディレクトリに移動します。配布元とアーカイブの SHA-256 を別途確認してください。管理者権限は不要です。Linux の Bash、GNU ユーティリティ、curl、tar、xz と glibc が必要です。

```bash
tools/rdp-start new
```

Windows 側の `Start-InchikiBox.ps1` から SSH で起動する場合は上のコマンドを実行せず、このフォルダーで `pwd -P` を実行して得た絶対パスを Windows で `-Kit` に指定します。管理者本人が使う専用の配布先と SSH アカウントが前提です。

この例では文書一覧とメモ帳を起動します。画面からアプリを選ぶには `tools/rdp-start new desk` を実行します。番号 1 でメモ帳、2 で電卓、3 でカレンダーを起動できます。閉じた道具の窓も同じボタンで表示できます。メモは Ctrl+S で保存します。Esc でセッション終了です。

広い画面は `tools/rdp-start new desk720` で起動します。アプリ一覧、電卓、カレンダー、13 行のメモ帳を同時に開けます。Windows 側で `-Desktop desk720` を指定すれば 1024 × 768 の接続ファイルを選びます。転送だけを開始する場合は `Open-InchikiBox.ps1` に `-Tall` を付け、手動の場合は `InchikiBox-768.rdp` を開きます。保存先は 5 行の `desk` と別です。

ほかの例は `tools/rdp-start new calendar`（冬の予定表）、`tools/rdp-start new diary`（予定表と日別メモ）、`tools/rdp-start new sticky`（4 枚の付箋）、`tools/rdp-start new tray`（仕分け箱）、`tools/rdp-start new stamp`（絵工房）、`tools/rdp-start new courier`（回覧板）のいずれかを実行します。これらの画面のアプリ部分は 1024 × 384 です。1024 × 432 の接続設定では認証後に下の操作欄を使えます。どのアプリでも Windows の接続手順は共通です。付箋の保存は Ctrl+S、窓の切り替えは Alt+PageUp / PageDown です。

同梱物の検査後、初回だけ公式の Node.js v24.21.0 を取得し、アーカイブ、実行ファイル、ライセンスを照合します。オフラインで起動するには、同じ CPU 向けに接続を切る前に `tools/rdp-node fetch` を済ませます。ゲストは同梱した自作 PE に限ります。

RDP の接続を受けるプロセスは seccomp を必要とします。AF_UNIX 以外のソケット作成や、外部ソケットを標準入出力として渡す起動は拒否します。通常の端末で起動します。制限を設定できない場合は検証を中止します。共有アカウントで使わないでください。

Linux の端末は開いたままにします。Windows では同梱の `InchikiBox.rdp` と [手順](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/master/docs/rdp.md) を使います。SSH ホスト鍵、接続先、証明書の指紋を照合します。`CODE` は接続先の画面でだけ使う秘密です。外部から到達できるネットワークポートは開きません。

保存して RDP を切断し、この端末で Enter を押すと終了します。再起動は起動時の `RESUME` の後ろを実行します。保存データは表示された専用ディレクトリの `session` に残ります。予定表の選択状態はプロセスを終了すると失われます。削除や移動の前に控えてください。

`HOST` は Linux の CPU、`COMMIT` は対応するソースのコミットです。RDP は実験用です。NLA、任意の顧客アプリ、同一ホストでの顧客間の完全な隔離は未対応です。`LICENSE`、`THIRD_PARTY_NOTICES`、`fonts/OFL.txt` と [依存物の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/master/docs/licenses.md) を参照してください。

### Windows 内部名

終了後に `tools/rdp-hostname` の引数として `RESUME` 行の `build/` で始まる保存先を渡すと、Windows PE が読み出したコンピューター名を確認できます。出力は仮想ボリューム固有の内部名です。この操作は DNS 登録や Tailscale への参加を行いません。起動中、保存先が異なる場合や照合できない場合は表示できません。
