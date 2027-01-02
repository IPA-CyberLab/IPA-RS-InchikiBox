# InchikiBox 内への Tailscale 導入状況

[利用者向けのオフライン導入結果と最新の停止箇所](tailscale-offline.md)

対象は日本語版 Windows 11 26H2（26300.10253）と同じ振る舞いを目指す互換環境。2026-12-29 の確認時点で **Windows 版はインストールできていない**。端末登録も Tailnet 上の名前もない。Linux 版の実行やホストのアダプターをゲストの成果には含めない。

2027-01-02も未導入。待機形式と読み取りの変更後は、私有の同一MSIで64 MiBの未公開書込みまで進んだ。CABヘルパーはユーザーCPU1秒、signal 9で停止し、製品0、サービス1060、3ファイルは各エラー3だった。再現条件と本体のハッシュ、各役の実測は上記の最新結果に記録した。上限や隔離条件は緩和していない。

2026-12-30 の再照会でも、新規の試験環境で `tests/service-query` の x64 版と ARM64 版がともに `Tailscale open-error 1060` を記録した。今回の確認はサービス登録の照会まで。製品の再インストールは行っていない。

2027-01-01。`5ad47157` の Linux x86-64 用本体で、1.106.6 AMD64 の私有オフライン導入を別々の新規領域で確認。初回は終了値 255、再試行は 137。両方とも製品登録 0、サービス 1060、3 ファイルの照会は各 3。再試行では先頭 256 KiB が試行前後で一致。両領域とも照会前後の全体 SHA-256 が一致した。導入は完了せず、認証と接続は試していない。上の 1603 の試行とは別に記録する。

2027-01-01。別の新規領域で本体 `7e2e4237`、同じ Windows 版 1.106.6 AMD64 をオフラインで試した。終了値 137。公開領域の先頭 256 KiB は試行前後で一致。再照会で製品登録 0 件、サービス未登録（1060）、3 ファイルの照会はいずれもエラー 3。照会前後の全体 SHA-256 は一致した。導入未完了。認証と接続は未試験。

## インストーラーを含むサービスの起動

`--system-services` は次節の 4 件と、[自作の Windows Installer サービス](../guest/system/installer.h) を起動する。`msiserver` は COM とレコードの動作を確認してから状態 4 を報告し、クライアントからの設置要求を受け取る。`Tailscale` の状態照会は 1060。前提サービスの部分実装だけで、製品の起動やリモート到達を保証しない。

```sh
source tools/workspace-env
tools/host
tests/system-services
build/inchiki --args 'Dnscache iphlpsvc netprofm WinHttpAutoProxySvc msiserver Tailscale' \
    --system-services tests/scquery/x86_64.exe guest/system/aarch64.exe
```

最後の照会の終了値 1 は 6 件中 1 件だけが未登録であることを示す。テストでは `MsiInstallProductW` が別の PE 内の msiserver に要求を送り、外部ファイルを 2 件配置する。再起動後に異なる ISA の PE から中身を検査する。[実装範囲](design.md#非圧縮-msi-のファイル展開) を参照。

## ネットワークサービスを有効にした場合

`--network-services` では、[自作の Windows サービスホスト](../guest/network/host.c) がゲストスレッド 4 本で要求を処理する。同じ AMD64 または ARM64 の [PE](../guest/network/SHA256SUMS) をどちらの Linux ホストにも渡せる。アプリとサービスホストの ISA は別々に選択できる。

| SCM 登録名 | 手元で確認した機能 | 自作 x64・ARM64 PE の状態 |
|---|---|---|
| Dnscache | セッション内 A、PTR、正の応答の期限管理 | 4 実行中 |
| iphlpsvc | IPv4 テーブルと IPv6 ユニキャストのプレフィックスから宛先の最長一致経路を選択 | 4 実行中 |
| netprofm | 仮想アダプターごとの接続状態と機器全体の照会 | 4 実行中 |
| WinHttpAutoProxySvc | WPAD 候補の有無を検査。現在は未検出 12180 | 4 実行中 |
| msiserver | この起動設定では無効 | 未登録 1060 |
| Tailscale | 未導入 | 未登録 1060 |

機能は上記の範囲に限る。状態 4 は各 ServiceMain が実際に報告し、要求を受信できることまで確認してから利用側の PE を起動する。IPv6 の外部経路、トンネル、システム全般の接続通知、プロキシ自動設定スクリプト実行、外部ドメイン解決は未対応。公式のインストーラーの受け入れを示すものではない。デスクトップのプロセス構成とはまだ別の起動設定である。

```sh
source tools/workspace-env
tools/host
tests/network-services
build/inchiki --args 'Dnscache iphlpsvc netprofm WinHttpAutoProxySvc' \
    --network-services tests/scquery/x86_64.exe guest/network/aarch64.exe
```

[検証](../tests/network-services) では msiserver と Tailscale を含めた照会の終了値 2 も確認する。[設計](design.md#ネットワークサービス用-windows-pe) を参照。

## 公式の条件と通常起動の照合範囲

[安定版配布一覧](https://pkgs.tailscale.com/stable/#windows) にある Windows 1.106.6 の AMD64 用と ARM64 用 MSI を調査対象とした。[Windows 導入手順](https://tailscale.com/docs/install/windows) と [MSI 版](https://tailscale.com/docs/install/windows/msi) を確認した。[インストーラーの前提条件](https://tailscale.com/docs/reference/troubleshooting/windows/windows-install-error) では下記の先頭 4 サービスの稼働を求めている。後の 2 つはインストール機構と製品の有無を調べるために別に記録する。サービスが起動していても、製品の起動、認証、暗号化トンネル、RDP の接続までは保証されない。

| SCM 登録名 | 確認対象 | 自作 x64 PE | 自作 ARM64 PE |
|---|---|---|---|
| Dnscache | DNS Client | 未登録 | 未登録 |
| iphlpsvc | IP Helper | 未登録 | 未登録 |
| netprofm | Network List Service | 未登録 | 未登録 |
| WinHttpAutoProxySvc | WinHTTP Web Proxy Auto-Discovery Service | 未登録 | 未登録 |
| msiserver | Windows Installer | 未登録 | 未登録 |
| Tailscale | 製品のシステムサービス | 未登録 | 未登録 |

手元の Linux x86-64 で実施。いずれも `OpenServiceW` が 1060（ERROR_SERVICE_DOES_NOT_EXIST）を返した。コントロール用に自作サービスだけを登録した別のセッションではそのサービスは状態 1（停止）、存在しない名前は 1060。名前で結果を返す処理や、外部接続を試みる処理はない。

## サービスを追加しない通常起動での再現

```sh
source tools/workspace-env
tools/host
tests/service-query
```

状態を対話的に調べるには、次のコマンドを使う。出力はサービス名、結果の種別、数値の順で、終了値 0 は照会した全サービスが実行中だったときに限る。終了値 1 から 16 は未稼働または照会に失敗した個数、80 以上は引数や照会プロセスのエラー。表の条件では各 PE が 6 で終了する。

```sh
for arch in x86_64 aarch64; do
    rc=0
    build/inchiki --args 'Dnscache iphlpsvc netprofm WinHttpAutoProxySvc msiserver Tailscale' \
        "tests/scquery/$arch.exe" || rc=$?
    printf '%s exit=%d\n' "$arch" "$rc"
done
```

[自作の状態照会 PE](../tests/scquery/query.c) は [生成手順](../tools/scquery-probe) で各 ISA につき 1 回だけ生成し、[同じバイト列](../tests/scquery/SHA256SUMS) を各ホストで用いる。参照環境は対象ビルドかどうかを分けて記録する。設定変更を伴わず、照会は読み取り専用とし、参照環境で製品の有無は収集しない。

[OpenSCManagerW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openscmanagerw) のハンドルは呼び出しプロセスだけが使用できる。[仲介プロセス](../src/scm.h) はパイプから所有者を決め、不一致を拒否する。通常起動ではマネージャーへの接続だけを許可し、空のセッション内データベースを [OpenServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openservicew) で照会する。予約済みの専用起動では [QueryServiceStatusEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) の状態を実データから組み立てる。[ハンドルを閉じる](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-closeservicehandle) か、プロセスが終了すればその登録番号は失効する。

## 未解決事項

- 大規模 MSI と圧縮メディアの処理、4 サービスで未対応の機能、Windows 側の仮想ネットワークアダプター、経路制御、外部通信のセッション別仲介、認証状態の保護、RDP 到達を個別に試験する必要がある。Windows ドライバーを Linux にロードしない。
- 外部通信を遮断する既存の PE 試験を維持する。未知の PE を試すには顧客間隔離の検証が必要。端末の登録には利用者の認証と接続先の管理が別途必要になる。接続コード、認証キー、ノードの秘密鍵はコミットしない。
- [オープンソースの範囲](https://tailscale.com/opensource) は Windows の GUI を含まない。[利用規約](https://tailscale.com/terms)（2026-08-25 版、2.1～2.4）にある利用許諾から第三者へのホスティングや再配布の権限を推定しない。公式の配布ファイルは依頼されたアプリのインストール媒体として非公開の作業領域だけに分離している。リポジトリへの取り込み、実行、同梱、再配布は行っていない。

## Windows プログラム間のローカル通信

[Windows Sockets の試験](../tests/winsock) を追加した。単独のプロセス内と、同一セッションにある 2 プロセスの間で、IPv4 のループバック宛てに UDP データグラムを送受信できる。Linux の外部回線、DNS、ホスト側ループバック、別セッションにはつながらない。これは通信機能の部分試験であり、上記サービスの登録や Tailscale の導入は行わない。

```sh
source tools/workspace-env
tools/host
tools/unit
tests/winsock
```

同じ試験は IPv4 の TCP ストリームも確認する。127.0.0.1 宛ての待受、接続、読み書き、片方向終了が対象である。[制約](design.md#セッション内の-winsock-ストリーム) を参照。外部の認証や中継への疎通はまだない。

[内部名の確認手順](rdp.md#保存したデスクトップのコンピューター名) と Tailnet の端末登録は別に扱う。[Tailscale SSH のサーバー要件](https://tailscale.com/docs/features/tailscale-ssh) は Linux と一部の macOS クライアントで、Windows は対象に含まれない。Windows 側が SSH を受ける構成では、SSH サーバーの導入とアクセス制御も独立した課題になる。

[IP Helper の照会](design.md#ip-helper-とセッション内の経路) も `tests/winsock` で実行する。Windows アプリからセッションのループバックと経路を取得できる。`iphlpapi.dll` の API は `iphlpsvc` の稼働判定に使わない。

[DNS キャッシュ](design.md#セッションの-dns-キャッシュ) のデータは同じセッションのゲストだけで共有する。製品が要求する DNS Client の全機能、外部ドメインの名前解決、MagicDNS は未確認。

[自作サービス 4 件の同時稼働試験](../tests/service-group) は共有サービスプロセスの動作だけを試す。試験名は S0 から S3 まで。製品の前提サービスの検査結果とは分けている。

[WinHTTP の自動検出とプロキシ情報](design.md#winhttp-のセッションとプロキシ) では、現在のセッションに WPAD の検出先がないことを確認する。プロキシ経由の外部接続は未対応。

[Windows Installer のレコード処理](design.md#windows-installer-のレコード) は `tests/installer-records` で検証する。この単体試験にサービスの起動は不要。

[読み取り専用 MSI データベース](design.md#msi-データベースと読み取り専用の照会) では、`tests/installer-database` が自分で作った小さなファイルに対して照会する。この経路には 32 KiB の上限があり、製品固有の実行シーケンスやサービス登録、仮想ネットワークには未対応。Windows 版 Tailscale のパッケージに対して導入または照会した結果はない。

`tests/installer-package` は、[自作パッケージ](design.md#msi-の概要情報プロパティ条件式) のマシン状態に依存しない読み取り専用セッションを使う。実 Windows で製品をインストールする処理は含まない。

## 導入媒体の確認

2026-12-28 に [公式の安定版一覧](https://pkgs.tailscale.com/stable/?mode=json) で Windows MSI 1.106.6 を確認した。次の 2 本は利用者が指定したアプリで、ランタイムの依存にはしない。非公開の作業領域でファイル全体の長さと SHA-256 を検査した。コード署名の検証とゲストでのインストールは未実施。アプリの実行には隔離の検証、サービスやドライバーと通信の実装、使用許諾範囲の確認が必要。

| CPU | バイト数 | 公式 SHA-256 との照合 |
|---|---:|---|
| AMD64 | 171610112 | [9b7bef47bc3b6eb717118fc591413321eb0737c59b801c5347ec71dd25cab38b](https://pkgs.tailscale.com/stable/tailscale-setup-1.106.6-amd64.msi.sha256) 一致 |
| ARM64 | 178188288 | [a1eee062b29e7cb4464e212d29aa7f2c7dad526ba2ac710d1d8070515e0b0e99](https://pkgs.tailscale.com/stable/tailscale-setup-1.106.6-arm64.msi.sha256) 一致 |

### 公式 MSI の概要を互換環境内で照会

2026-12-28、Linux x86-64 コンテナ、外部通信禁止。公式の各ファイルを [専用の読み取り専用媒体](design.md#大きな-msi-の読み取り専用媒体) に指定し、[自作の Windows PE](../tests/msimedia) のみを実行した。表示値は `MsiGetSummaryInformationW` と `MsiSummaryInfoGetPropertyW` の戻り値から組み立てた。動作確認を目的に第三者プログラムを実行したり、配布物へ取り込んだりしていない。

| 媒体 | 自作 PE x64 | 自作 PE ARM64 | 項目数 | 最小 Installer 版 | Word Count |
|---|---|---|---:|---:|---:|
| Tailscale 1.106.6 AMD64 | `x64;1033` | `x64;1033` | 14 | 500 | 2 |
| Tailscale 1.106.6 ARM64 | `Arm64;1033` | `Arm64;1033` | 14 | 500 | 2 |

[Template](https://learn.microsoft.com/en-us/windows/win32/msi/template-summary) の 1033 はパッケージの言語 ID。[Word Count](https://learn.microsoft.com/en-us/windows/win32/msi/word-count-summary) の 2 は圧縮ソースを示す。小さな非圧縮パッケージで確認したファイル配置だけでは導入できない。署名、製品登録、圧縮ファイル、サービス、ドライバー、認証は未検証。

```sh
source tools/workspace-env
tools/host
tests/installer-media
# 利用者が利用権限と上記のハッシュを確認した私有媒体を指定する。
# Git 管理外の作業領域内、所有者本人、0400、リンク数 1、パスにシンボリックリンクなし。
build/inchiki --msi-media "$MSI" tests/msimedia/x86_64.exe
build/inchiki --msi-media "$MSI" tests/msimedia/aarch64.exe
```

自動試験は自作 MSI だけで完結する。媒体指定がない場合は 1619、参照する構造が壊れている場合は 1620 を報告する。

### 公式 MSI の製品情報と容量

2026-12-28、同一の私有媒体、手元の Linux x86-64。自作 [msicatalog PE](../tests/msicatalog/client.c) を実行し、制限付きセッションで `ProductName=Tailscale`、`ProductVersion=1.106.6`、`ProductLanguage=1033` を得た。ファイル数・総バイト数は [File 表](https://learn.microsoft.com/en-us/windows/win32/msi/file-table) の行数と FileSize の単純合計であり、実際の空き領域要件は未測定。

| MSI | x64 PE 終了値 | ARM64 PE 終了値 | ファイル数 | FileSize 合計 | Media | ServiceInstall | ServiceControl |
|---|---:|---:|---:|---:|---:|---:|---:|
| AMD64 | 0 | 0 | 8 | 103184332 | 1 | 1 | 1 |
| ARM64 | 0 | 0 | 9 | 127550652 | 1 | 1 | 1 |

```sh
build/inchiki --msi-media "$MSI" tests/msicatalog/x86_64.exe
build/inchiki --msi-media "$MSI" tests/msicatalog/aarch64.exe
```

[サービスの配置指定](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table) と [制御指定](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table) の存在を確認した。SCM への登録、ファイル展開、プロセス起動、端末登録は行っていない。仮想ディスク上限 1 MiB を超える製品のため、容量制限付きの永続ストレージと圧縮ソースのストリーム処理が必要。

### 圧縮方式

自作 [msicab PE](../tests/msicab/client.c) が `Media.Cabinet` の名前をパラメーターに束縛し、`_Streams` から CFHEADER と先頭の CFFOLDER を読み取った。内容を展開する前の数値である。2026-12-28、手元の Linux x86-64 で両 PE が同じ値を返した。

| MSI | CAB バイト数 | フォルダー | ファイル | ブロック | 圧縮 |
|---|---:|---:|---:|---:|---|
| AMD64 | 36998936 | 1 | 8 | 3149 | MSZIP |
| ARM64 | 43871696 | 1 | 9 | 3893 | MSZIP |

```sh
build/inchiki --msi-media "$MSI" --args private tests/msicab/x86_64.exe
build/inchiki --msi-media "$MSI" --args private tests/msicab/aarch64.exe
```

[自作の小型 MSI](results.md#圧縮-msi-からの作成と再起動) からは Windows Installer サービスで MSZIP を展開し、仮想ディスクに保存できた。Tailscale の CAB はどちらも単一メッセージに収まらない。媒体の先頭を読めたことと、全ファイルが検査・保存できたことを分けて記録する。

### 公式の圧縮データの全件検査

2026-12-28。手元の Linux x86-64 で同じ 1.106.6 の私有媒体から `tests/msicatalog` を各 3 回実行した。検査中は展開ブロックを破棄し、製品コードを実行していない。すべての組で File キー、並び順、長さ、CAB の終端まで確認し、前掲の製品情報を取得した。

| ゲスト PE | MSI | 成功 | 経過時間の範囲（秒） | 計測されたピーク RSS の範囲（KiB） |
| --- | --- | ---: | ---: | ---: |
| x64 | AMD64 | 3/3 | 1.469–2.492 | 8776–11020 |
| ARM64 | AMD64 | 3/3 | 1.631–2.809 | 9508–11172 |
| x64 | ARM64 | 3/3 | 1.892–3.591 | 8640–10552 |
| ARM64 | ARM64 | 3/3 | 1.875–3.378 | 10384–11748 |

`tests/measure.c` の実時間と `wait4` の最大 RSS を記録。RSS は同時使用した全プロセスの合計ではない。初期の復号器は計測付きの ARM64 媒体で 2 回失敗し、1 回はシグナル 9 を確認した。ワーカーの CPU 上限は緩めず、符号表と読み出しを変更後に上記を再試験した。物理 ARM64 ホストでの私有媒体の検査、導入、起動、認証、接続は未検証。

```sh
# 前掲の所有者・モード・ハッシュ確認を行った後の再現例
source tools/workspace-env
tools/host
tools/unit
tools/preflight build/inchiki build/measure
for guest in x86_64 aarch64; do
    for trial in 1 2 3; do
        timeout 20 build/measure build/inchiki --check-msi-media "$MSI" "tests/msicatalog/$guest.exe" </dev/null
    done
done
```

### Windows Installer への導入依頼

2026-12-28、Linux x86-64。`tests/msisetup` から同じ CPU 用の公式 MSI を指定し、`guest/system` の x64 版と ARM64 版それぞれに依頼した。4 通りとも標準出力 `MsiInstallProduct=50`、終了値 1。昇格不要な 8 表のプロファイルに限定しており、媒体の Word Count 2 と 43 表には未対応である。自作の PE と独自の Installer 実装で公開された表を検査した範囲で停止し、製品のコード、カスタムアクション、アダプターは実行していない。顧客用の成果物への取り込みはない。

### 専用ボリュームへの展開と再読込

2026-12-28、Linux x86-64、外部通信禁止。公式 MSI は利用者の私有媒体として扱い、展開物もボリュームごとビルド・配布対象から外した。自作のゲスト PE だけを実行した。[独立したファイル展開](design.md#製品のインストールと独立したファイル展開) の結果を示す。

| 1.106.6 媒体 | 要求 PE | サービス PE | 保存したバイト数 | x64 から再読込 | ARM64 から再読込 |
| --- | --- | --- | ---: | ---: | ---: |
| AMD64 | x64 | ARM64 | 103,184,332 | 8/8 | 8/8 |
| ARM64 | ARM64 | x64 | 127,550,652 | 9/9 | 9/9 |

各ファイルを別の起動で開き、属性、File 表と一致する長さ、先頭 1 バイトと末尾 1 バイトの読取件数、EOF を確認した。内容の全バイト比較と Authenticode 検証は未実施。ARM64 版は 1 ページ転送でワーカーが 3 回シグナル 9 で終了した。未確定のファイルは再起動時に見えなかった。CPU 上限を変えずに最大 4 ページ転送と短い一致列のコピーを導入した後、同じ状態ファイルへの再試行が成功した。物理 ARM64 での私有媒体試験は未検証。

両ボリュームで `msiserver` は状態 4、`Tailscale` は `OpenService` エラー 1060。[ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table) に単独プロセス、自動開始、通常のエラー処理の指定があり、[ServiceControl](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table) のイベントは 163。表を読めてもサービスは登録されない。`MsiInstallProductW` は再試験でも全 4 組で 50。管理用イメージの生成、通常の製品導入、サービス起動、アダプター、ログイン、RDP での接続はいずれも未達。

`MSI` は上でハッシュを照合した私有媒体の絶対パス。下記は AMD64 の例。ARM64 の場合は媒体、`machine=arm64`、`client=aarch64`、`server=x86_64` に変更する。既存の保存領域を上書きしない。

```sh
source tools/workspace-env
tools/host
tests/installer-cabinet
machine=amd64
client=x86_64
server=aarch64
umask 077
folder=$(mktemp -d)
v="$folder/$machine.state"
opts=(--package-mib 128 --state-scope "private/$machine")
for mode in layout service steps types; do
    build/inchiki --msi-media "$MSI" --args "$mode" "tests/msiplan/$client.exe"
done
build/inchiki "${opts[@]}" --create-state "$v"
build/inchiki "${opts[@]}" --state "$v" --msi-media "$MSI" \
    --system-services "tests/msistage/$client.exe" "guest/stage/$server.exe"
for reader in x86_64 aarch64; do
    build/inchiki "${opts[@]}" --state "$v" --args 'PFiles64\Tailscale\tailscaled.exe' \
        "tests/msisize/$reader.exe"
    printf '\n'
done
build/inchiki "${opts[@]}" --state "$v" --args 'msiserver Tailscale' \
    --system-services "tests/scquery/$client.exe" "guest/stage/$server.exe"
```

最後の照会の期待終了値は 1。`PFiles64` は MSI の Directory 表から得た仮の配置先であり、実際のプログラムフォルダーや端末登録とは区別する。

### サービス起動の前提

[自作のサービスによる登録と起動試験](results.md#サービスの設定保存と起動順序) で単独プロセスの自動開始と設定照会を確認した。Tailscale の MSI からの登録と起動は未達。サービス名だけを登録する操作や、自作サービスを Tailscale の名前で起動する操作は行っていない。

### 公式媒体に対するサービス導入の再試験

2026-12-28、Linux x86-64。新しい `--install-service` と専用の空の 128 MiB 保存領域で、1.106.6 の各 MSI を同じ ISA の `tests/msisetup` から両 ISA の `guest/system` に依頼した。4 組とも `MsiInstallProduct=50`、終了値 1、保存領域の両メタデータスロットの SHA-256 は不変。展開した私有ファイルは別ボリュームのまま。現状の [サービス導入の範囲](design.md#msi-から単独サービスを導入する場合) は 9 表で、43 表の公式媒体はこの事前検査で止まる。両媒体の InstallExecuteSequence で最小の正の Sequence は 25 の FindRelatedProducts。製品照会、プロパティ処理、前提条件検査、追加のアクション、サービス制御などが残る。通常導入、サービス本体の実行、認証は未達。

### 既存製品の検索

2026-12-28。1.106.6 両媒体の Upgrade 表は 2 行。属性は 32 ビット、比較する版は 1.106.6、言語は 1033。Linux x86-64 で、両 ISA の検査 PE からそれぞれ独立した空のセッションを開いた。`FindRelatedProducts=0 upgrade=0 downgrade=0` を 4 組で確認。戻り値 0 はこの標準アクション単独の結果で、旧版も新版もないことを表している。展開済みファイルを導入済み製品とはみなさない。公式媒体の再配布、同梱、製品コードの実行は行っていない。

```bash
for reader in x86_64 aarch64; do
    build/inchiki --msi-media "$MSI" --args Upgrade "tests/msischema/$reader.exe"
    build/inchiki --msi-media "$MSI" "tests/msiupgrade/$reader.exe"
    build/inchiki --query-msi-media "$MSI" "tests/msisearch/$reader.exe"
    printf '\n'
done
```

通常の INSTALL は引き続き未対応の表を拒否する。[自作の製品登録](design.md#msi-の製品登録と検索) には、現時点では外部の大容量媒体をそのまま適用できない。続くプロパティ保存、AppSearch、前提条件検査、製品固有の処理は別々に検証する。

### レジストリ検索

2026-12-28。Linux x86-64 で 1.106.6 の公式 2 媒体と両 ISA の自作 PE を組み合わせ、4 件で `AppSearch=0 major=#10 build=26300`。AppSearch 36 行、RegLocator 36 行。うち 1 件は DrLocator で旧フォルダーを参照。Signature は空だった。メジャー版は DWORD、ビルド番号は文字列として処理した。空の保存領域に旧版、管理者ポリシー、Tailscale の設定を事前に書き込んでいない。

```bash
for reader in x86_64 aarch64; do
    build/inchiki --msi-media "$MSI" "tests/msiloc/$reader.exe"
    build/inchiki --msi-media "$MSI" --args private "tests/msiloc/$reader.exe"
    build/inchiki --msi-media "$MSI" "tests/msisignature/$reader.exe"
    build/inchiki --msi-media "$MSI" --args private "tests/msisignature/$reader.exe"
    build/inchiki --query-msi-media "$MSI" "tests/msiapp/$reader.exe"
    printf '\n'
done
```

この試験は AppSearch を個別に呼ぶ。実際の順序にはその前後にプロパティを保存・復元するアクションと、さらに DLL 形式のアクションがある。導入、起動、認証の成功条件とは区別する。

### 実行順による導入の停止箇所

2026-12-28、Linux x86-64。1.106.6 の x64 / ARM64 両 MSI。単独の実行順検査 4 件、`--install-service` の通常導入 4 件で 337 番に到達。各 28 件を実行し、条件が偽の 36 件をスキップした。`Wix4QueryNativeMachine_X64` または `Wix4QueryNativeMachine_A64` は [Type 1](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1) に FirstSequence を加えた 257。許可していない DLL は実行せずエラー 50。通常導入の終了値は 1、導入前後で保存領域の両スロットの SHA-256 は一致した。

初回に 599 番まで進んだのは VersionNT が未設定で 337 番を誤って飛ばしたため。条件の再現を追加し、修正後の 337 番を採用した。その後にある CheckServiceDependencies は未実行。DLL 形式のものを成功させるためにアクション名で分岐したり、モジュールの代理となる値を設定したりしない。

```bash
for reader in x86_64 aarch64; do
    build/inchiki --msi-media "$MSI" --args 337 "tests/msiwhen/$reader.exe"
    build/inchiki --query-msi-media "$MSI" "tests/msiseq/$reader.exe"
    printf '\n'
done
```

`msiseq` の期待終了値は 1。出力は `MsiSequence=50 major=#10 build=26300`。通常導入の再現では空の専用ボリューム、媒体と一致する ISA の `tests/msisetup`、`--install-service` と `guest/system` を使う。

### 337 番に必要な DLL 呼び出し

[自作 DLL の検証](results.md#msi-即時実行-dll-の試験) では両 ISA で Type 257 と 1 の順に実行し、実行したゲストが返した CPU 情報を導入条件に使えた。公式 MSI は許可対象外のまま 2026-12-28 に再試験した。x64 / ARM64 とも 337 番で 50、サービス登録なし。媒体を指定するだけで埋め込み DLL に実行権を与えることはない。次は、Binary 表から参照されるストリームの対応と長さを実行せずに検査する。

### DLL アクションと参照先

2026-12-28。Linux x86-64 の検査で、1.106.6 の各公式 MSI について Binary 表 10 件、CustomAction 表の DLL 呼び出し 15 件を照合した。x64 と ARM64 の自作検査 PE の結果が各媒体で一致した。サイズは MSI が示すバイト数。外部 DLL のロードや実行、製品の導入はしていない。

| 順序 | 媒体 | Binary のキー | バイト数 | エントリー名 |
| --- | --- | --- | ---: | --- |
| 337 | x64 | Wix4UtilCA_X64 | 423704 | WixQueryNativeMachine |
| 337 | ARM64 | Wix4UtilCA_A64 | 419096 | WixQueryNativeMachine |
| 599 | x64 | TSCA | 3300856 | CheckServiceDependencies |
| 599 | ARM64 | TSCA | 3171320 | CheckServiceDependencies |

599 番の参照先は現在の 1 モジュール 2 MiB 制限を超え、337 番とは別の DLL になる。複数の明示許可、メモリ使用量を抑えたマッピング、必要な Windows API、第三者コードを扱う前の隔離の検証が残る。名前やサイズの一致だけでは検証も実行許可も済まない。

```bash
for reader in x86_64 aarch64; do
    build/inchiki --msi-media "$MSI" "tests/msibinary/$reader.exe"
    build/inchiki --msi-media "$MSI" "tests/msibind/$reader.exe"
done
```

### 複数の参照先とサイズ制限の再検証

2026-12-28。[2 本の自作 DLL を使う MSI](results.md#大きな-dll-と別の-dll-を使う導入) で、複数の呼び出しと以前の 2 MiB 制限を越えるファイルの試験を追加した。上の 4 件はファイル長だけなら新しい入力上限内に収まる。展開時のイメージサイズ、必要なインポートや命令、証明書、顧客隔離まで対応できたとは判定しない。通常の公式 MSI で最初に止まるのは依然として 337 番。公式コードを実行したことにせず、サービス登録、起動、認証、Tailnet の名前と RDP の到達性は未確認。

### 前提サービスを調べる DLL の自作試験

2026-12-28。`tests/install-dependencies` は独自の 2 本の DLL と自作のサービスを使い、導入中に Dnscache、iphlpsvc、netprofm、WinHttpAutoProxySvc がすべて稼働中であることを確かめた。[導入後の起動と失敗時の検査](results.md#msi-からのサービス状態照会とインストール後の起動) はこの自作パッケージに限る。公式 MSI にはこれらを代入せず、WixQueryNativeMachine と CheckServiceDependencies は未実行。1.106.6 の展開専用の領域を再読込し、x64 で 8 ファイル、ARM64 で 9 ファイルの長さが一致した。両領域とも msiserver は 4、Tailscale は未登録 1060。端末認証と RDP の接続名は未取得。

### 導入中のサービス制御

2026-12-28。イベント 163 と同じ制御を [自作 MSI で試験](results.md#導入中の起動と停止) した。公式 1.106.6 の導入を空の専用ボリュームで再試行したところ、x64 と ARM64 の各媒体で両方の msiserver が 337 番を未対応として 50 で中止した。サービス制御処理より前の停止である。専用の展開先は両 ISA の PE で再読込し、x64 版 8 件、ARM64 版 9 件のサイズを照合した。サービス本体のファイルは各 26,631,160 と 24,310,264 バイトで、今回起動を検証した自作サービスのサイズを大きく超える。第三者のプログラムの実行、サービスの登録、端末認証、Tailnet 名の取得は未実施。

### DLL ごとの形式と不足するインポート

2026-12-28。上記の 1.106.6 公式 MSI を変更せず、手元の Linux x86-64 で x64 と ARM64 の自作検査 PE をそれぞれ実行した。2 本の出力は各媒体のキーごとに一致した。以下はこの時点のエクスポート宣言と比較した**実行前の診断**。通常のインポートに限り、未解決数は番号指定を含む。宣言があっても個々の使い方まで実装されているとは限らない。

| MSI | 順序 | 宣言された形式 | SizeOfImage（バイト） | 通常インポート | 未解決 | うち番号指定 |
|---|---:|---|---:|---:|---:|---:|
| x64 | 337 | AMD64、PE32+ | 438272 | 248 | 120 | 35 |
| ARM64 | 337 | ARM64、PE32+ | 434176 | 239 | 118 | 35 |
| x64 | 599 | AMD64、PE32+ | 37216256 | 64 | 24 | 0 |
| ARM64 | 599 | I386、PE32 | 36929536 | 65 | 24 | 0 |

337 番の両版にある番号指定のうち 29 件は msi.dll。599 番は両方ともディスク上のサイズより展開サイズが大きく、現状の入力に応じた領域とモジュール上限を超える。ARM64 媒体の TSCA については、Machine が 0x014c、OptionalHeader の形式が 0x010b、CLR ディレクトリは空。32 ビット用コンポーネントを通常 ARM64 の合格に混ぜない。

[Windows Installer の 64 ビット環境](https://learn.microsoft.com/en-us/windows/win32/msi/64-bit-custom-actions) は両方のビット幅の処理を呼べるが、[異なるビット幅の DLL を同一プロセスで実行することはできない](https://learn.microsoft.com/en-us/windows/win32/winprog64/running-32-bit-applications)。日本語版 Windows 11 の比較では 32 ビット処理用の別プロセス、ハンドルとポインターの幅、プロパティの受け渡し、[Windows on Arm の CPU 表示](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation) を別項目とする。この公式媒体でどの処理が実行されるかは、ヘッダーだけから確定できない。

再現には既出の私有媒体を使う。`MSI` は当該アーキテクチャのパス、`KEY` は上の Binary キーとする。例は x64 媒体の 337 番と 599 番。ARM64 媒体は最初のキーだけ `Wix4UtilCA_A64` に変える。

```bash
for KEY in Wix4UtilCA_X64 TSCA; do
    for reader in x86_64 aarch64; do
        build/inchiki --check-msi-media "$MSI" --args "$KEY" "tests/msilink/$reader.exe"
    done
done
```

ヘッダーの検査は DLL の実行やアプリの導入許可にならない。MSI への導入要求は 337 番で停止したまま。Tailnet の端末、RDP の接続先名は未取得。

同じ検査を文字列処理の追加後に反復すると、337 番の未解決の宣言は x64 媒体で 115 件、ARM64 媒体で 113 件。両方から `lstrlenA/W`、`lstrcmpW`、`lstrcmpiW`、`GetStringTypeW` の計 5 件が減った。これは名前を解決できる件数で、各 API への任意の入力やカスタムアクションの実行を保証しない。599 番は引き続き両媒体とも 24 件。

FLS と非アクティブ画面の追加後、同じ 1.106.6 媒体を再検査した。337 番の未解決数は x64 108 件、ARM64 106 件。599 番は両方 22 件。CMS 署名や配布許諾、隔離の検証は別で、Windows 版サービスは未登録。

MSI 70 関数に番号でも対応した後、同じ手順で 337 番の未解決は x64 79/248、ARM64 77/239。うち番号のみで未解決の 6 件は両版とも OLEAUT32 が 4 件、ACTIVEDS と SHLWAPI が各 1 件。599 番は各 22 件。両媒体の宣言を x64 と ARM64 の自作リーダーで独立に読み、結果はバイト単位で一致した。未実装のリンク、実行許可、ネットワーク、ログイン、RDP 到達性は解消していない。

OLEAUT32 の候補番号 4 個と `GetShortPathNameW`、`SetFilePointer` を追加後、337 番は x64 73/248、ARM64 71/239 が未解決。OLEAUT32 の番号は自作 PE での Windows 照合待ち。599 番は各 22 件。収録 DLL のロード、実行やサービス登録を行わず、1.106.6 の宣言だけを同じ手順で検査した。

リスト、モジュール照会、ポインター変換の追加後、1.106.6 の未解決宣言は 337 番で x64 68/248 と ARM64 67/239、599 番は各 22 件。x64 媒体だけが今回追加した `IsDebuggerPresent` も要求した。両方の読取 PE で一致。外部 DLL の実行許可を拡張していない。

グローバルアトムの追加後、同じ 1.106.6 の 337 番の未解決は x64 65/248、ARM64 64/239。`GlobalAddAtomW`、`GlobalFindAtomW`、`GlobalDeleteAtom` の宣言が両版で解決した。599 番は各 22 件。プログラムの実行やインストール成功は未確認。

2026-12-28。`CreateToolhelp32Snapshot`、`Process32FirstW`、`Process32NextW` を実装し、1.106.6 の 337 番の宣言と照合。x64 は 62/248、ARM64 は 61/239 が未解決。599 番は両方 22 件。照合は自作 PE で MSI を読む試験に限定した。カスタムアクションの実行・サービス登録・接続は未検証。

2026-12-28 17:07 UTC。プロセスの照会・自己終了追加後、1.106.6 の未解決宣言は 337 番 x64 58/248、ARM64 57/239、599 番は両方 22 件。自作 PE から再度インストールを依頼し、各媒体で 2 種のサービスホストを使った 4 組すべてで処理済み 28、条件不成立 36、337 番で 50。実行前後で保存先の管理領域は不変。別の取り出し専用領域で amd64 は 8 ファイル 103184332 バイト、arm64 は 9 ファイル 127550652 バイトを再読込。各領域を `--system-services` で再オープンすると、どちらの PE からも `msiserver state 4` と `Tailscale open-error 1060`。照会前後で領域全体の SHA-256 は一致した。サービス登録、ログイン、Tailnet 名の発行はまだできていない。

2026-12-28。`FormatMessageW` の追加後、1.106.6 の宣言に照らした 337 番の未解決は x64 57/248、ARM64 56/239、599 番は両方 22。引数形式と動作の一致は別途検証する。

2026-12-28。サービス設定 API の説明文追加後、1.106.6 の 337 番の宣言の未解決は x64 55/248、ARM64 54/239。599 番は両方 22。サービスの失敗時動作など他の設定を要求する場合は依然エラーになる。照合は Tailscale サービスの登録・起動を意味しない。

2026-12-28。`CreateWellKnownSid`、`EqualSid`、`LookupAccountNameW`、`LookupAccountSidW` の追加後、1.106.6 の 337 番で未解決の宣言は x64 51/248、ARM64 50/239。仮想アカウントに限定した処理で、ドメインや実機の ID 管理、利用者の認証は未実装。599 番の未解決は各 22。

2026-12-28。1.106.6 の 337 番で OpenProcessToken、GetTokenInformation、LookupPrivilegeValueW、AdjustTokenPrivileges を解決。`msilink` の未解決宣言は x64 47/248、ARM64 46/239、599 番は両方 22。照会用の自作 PE だけを実行し、外部 DLL は未実行。サービス登録・通信は未成立。

2026-12-28。記述子初期化、DACL 設定・照会、制御フラグ照会を追加。自作 `msilink` の両 ISA で、1.106.6 の 337 番の未解決宣言は x64 43/248、ARM64 42/239。599 番は各 22。外部 DLL の実行・サービス導入は未成立。

2026-12-28。BuildTrusteeWithSidW、SetEntriesInAclW、GetExplicitEntriesFromAclW を追加。自作 `msilink` の両 ISA で 1.106.6 の 337 番は x64 40/248、ARM64 39/239 が未解決。599 番は各 22。外部 DLL をロードせず宣言だけを比較した。

2026-12-28。1.106.6 の 337 番は SDDL の双方向変換を追加した時点で x64 38/248、ARM64 37/239 が未解決。599 番は各 22。手元の Linux x86-64 で私有媒体と専用ボリュームを再照合。自作 x64 と ARM64 の読み取り PE がそれぞれ x64 版 8 ファイル 103,184,332 バイト、ARM64 版 9 ファイル 127,550,652 バイトのサイズを確認した。両媒体それぞれで自作 msiserver の CPU を変えた計 4 件の導入依頼は、28 処理後に 337 番でエラー 50。媒体内 DLL は実行しない。別起動の 4 件の照会で msiserver は状態 4、Tailscale は未登録 1060。照会前後の各ボリュームの SHA-256 は不変。ログイン・RDP 到達は未成立。

2026-12-28。自作 NetAPI のバッファ解放、ユーザー情報、グローバル・ローカル所属、ローカルグループ情報を追加。1.106.6 の自作 `msilink` 結果で 337 番の未解決は x64 33/248、ARM64 32/239。599 番は各 22。読み取り専用の仮想アカウント照会で、外部通信とサービス登録は未成立。

2026-12-28。LSA の 7 宣言を解決。1.106.6 の自作 `msilink` で 337 番の未解決は x64 26/248、ARM64 25/239。599 番は各 22。処理できる権利はセッション内の列挙と専用の一時サービスでの変更に限られ、インストーラーへの権限付与やサービスのログオン成功は示さない。

2026-12-28。`EnumWindows` と `SendMessageTimeoutW` の追加後、1.106.6 の 337 番に対する `msilink` の未解決は x64 24/248、ARM64 23/239。599 番は各 22。メタデータ照合のみ。実 DLL の使用するフラグ・対象ウィンドウとの適合は未検証。

2026-12-28。SHLWAPI の 176 番を追加。1.106.6 の `msilink` で 337 番の未解決は x64 23/248、ARM64 22/239。599 番は各 22。ADSI の 3 番は未解決のまま。これは自作 PE での宣言照合で、インストールや接続の成功を示さない。

2026-12-28。独立端末の `DsGetDcNameW` を追加。1.106.6 の 337 番は `msilink` で x64 22/248、ARM64 21/239 が未解決。599 番は各 22。ドメイン参加、外部接続、Tailscale へのログインには対応していない。

2026-12-28。NetShare の 4 宣言を追加。1.106.6 の 337 番は `msilink` で x64 18/248、ARM64 17/239 が未解決、599 番は各 22。共有機能は独立したセッション内のローカルディスクが対象。インストーラーへの権限付与、SMB、外部通信は行わない。

2026-12-28。NetUser の 3 宣言を追加。1.106.6 の 337 番で未解決の宣言は x64 15/248、ARM64 14/239、599 番は各 22。自作 PE で両パッケージの展開先を再度読み戻し、8 件 103184332 バイトと 9 件 127550652 バイトを照合。4 組とも 337 番で 50、再起動後のサービス照会は 1060。第三者 DLL は実行していない。

2026-12-28。ローカルグループ 5 宣言とグローバル所属 2 宣言を追加。1.106.6 の `msilink` で 337 番の未解決は x64 8/248、ARM64 7/239、599 番は各 22。名前の解決と、選択した操作を実行できるかは区別する。グローバルグループは独立端末では見つからない。公式 DLL の実行、サービス登録、Tailnet への参加はいずれも未達。

2026-12-28。CLSIDFromProgID 追加後の 1.106.6 の `msilink` は 337 番で x64 7/248、ARM64 6/239、599 番で各 22 宣言が未解決。ProgID の解決だけではクラスを起動できない。サービスと端末名は未登録。

2026-12-28。CoCreateInstance 追加後の 1.106.6 では 337 番が x64 6/248、ARM64 5/239、599 番が各 22 宣言未解決。登録を確認できたのは自作 PE 内のクラスだけ。インストーラーが照会する任意の COM クラスの提供や Tailscale の導入は未達。

2026-12-28。SHGetDesktopFolder 追加後の 1.106.6 の未解決宣言は 337 番で x64 5/248、ARM64 4/239、599 番で各 22。自作 PIDL とシェルオブジェクトの試験だけを行った。第三者 DLL の実行およびサービス登録は未達。

2026-12-28。ADsGetObject 追加後に 1.106.6 の 337 番に残った宣言は x64 4/248、ARM64 3/239。共通は RtlUnwindEx、GetNamedSecurityInfoW、SetNamedSecurityInfoW。x64 は UnhandledExceptionFilter も必要。599 番は各 22 宣言。公式媒体の照会はインポートの検査に限定した。

2026-12-28。明示的な巻き戻しと最上位フィルターを追加。1.106.6 の宣言照合で 337 番の未解決は x64 2/248、ARM64 2/239 とも GetNamedSecurityInfoW と SetNamedSecurityInfoW。599 番は各 22。第三者 DLL の実行、インストール、サービス起動とログインは未達。

### 2026-12-28 手順 337 の静的照合とインストール再試験

Windows 版 1.106.6 の Wix4UtilCA を再照合。x64 は 248 件、ARM64 は 239 件の通常インポートすべてに宣言上の対応先があり、各 35 件の序数を含む。実行時の動的解決、引数や動作の一致は未確認。599 番の TSCA は引き続き両媒体とも KERNEL32 の 10 件と MSVCRT の 12 件が未解決。ARM64 媒体の TSCA は x86 PE32。

手元の Linux x86-64 で自作 PE から両展開先を読み戻し、8 件 103184332 バイトと 9 件 127550652 バイトを確認。自作クライアントとサービスの 4 通りとも公式 MSI の通常処理は 28 完了、36 スキップの後、337 番の Wix4QueryNativeMachine_X64 または _A64 で 50。事前承認と隔離検証を経た実行用 DLL は渡していない。インポートが解決してもこの条件は変えない。再起動後も msiserver は 4、Tailscale の照会は 1060。端末名、ログインと RDP の接続先は未取得。

2026-12-28。1.106.6 の 599 番の未解決宣言は両媒体とも 22 件から 19 件に減った。内訳は KERNEL32 が 7 件、MSVCRT が 12 件。337 番は引き続き未解決 0。障害報告と優先度の設定を自作 PE で検証した。カスタム DLL 実行、サービスの登録、端末の認証は未達。

2026-12-28。1.106.6 の手順 599 で両媒体の未解決宣言は各 16 件。KERNEL32 は CreateWaitableTimerExW、SetWaitableTimer、SetConsoleCtrlHandler、RaiseFailFastException の 4 件。MSVCRT は 12 件。337 番は未解決 0。スレッド API は自作 PE 内の停止と再開に限定し、第三者 DLL の命令実行や別プロセスの操作は行っていない。

2026-12-28。制御ハンドラーと即時終了の追加後、1.106.6 の手順 337 は両媒体とも未解決宣言なし、599 は各 14 件。KERNEL32 の CreateWaitableTimerExW と SetWaitableTimer、MSVCRT の 12 件が残る。自作コンソールの動作試験と静的照合のみで、インストール成功には含めない。

2026-12-28。待機可能タイマー追加後に 1.106.6 の両媒体を照合。手順 337 の未解決宣言は 0 件、599 は両方とも MSVCRT の 12 件のみ。ARM64 用 MSI の 599 の実体は x86 PE32 であり、宣言照合が成功しても実行対象には追加されない。公式 DLL 実行、サービスの起動と端末の認証は未達。

2026-12-28。1.106.6 の 337 番の未解決宣言は両媒体 0 件、599 番は各 6 件。共通の _lock、_unlock、fprintf、vfprintf、fwrite に加え、x64 の __iob_func と ARM64 媒体内の x86 用 __p__iob が残る。宣言比較は 32 ビットゲストの動作試験にはならない。

2026-12-28。1.106.6 の手順 599 の未解決は x64 3 件（fprintf、vfprintf、fwrite）、ARM64 媒体はその 3 件に x86 専用 __p__iob を加えた 4 件。手順 337 は宣言の未解決なし。第三者の命令は実行していない。

2026-12-28。1.106.6 の 337 番は未解決 0 件。599 番は x64 で fprintf と vfprintf の 2 件、ARM64 媒体でさらに __p__iob を含む 3 件が未解決。展開済みのファイルや端末登録には変更なし。

### 2026-12-28 標準出力関連の宣言照合後の再試験

自作 msilink の x64・ARM64 両版で Windows 1.106.6 の公開インポートを照合。手順 337 は x64 用 248 件と ARM64 用 239 件、599 の x64 用は 64 件に宣言上の対応先がある。599 の ARM64 媒体内は 65 件中 __p__iob だけが未解決。ここにある TSCA は Machine 0x014c の x86 PE32 であり、実行対象外。x64 用もイメージ長 37216256 バイトが現在の 8 MiB 枠を超える。静的照合だけで動的解決、処理内容や実行可能性は判断できない。

手元の Linux x86-64 から両ゲストで以前の展開先を読み戻し、x64 用 8 件 103184332 バイト、ARM64 用 9 件 127550652 バイト。自作の設置要求とサービス PE の 4 組とも 28 完了、36 スキップ、337 の Wix4QueryNativeMachine でエラー 50。第三者 DLL の実行は隔離検証が未完了のため行わない。いずれも再起動後 msiserver は状態 4、Tailscale は OpenService 1060。展開先の状態ファイルの前後の SHA-256 は同一。サービス、ネットワーク、端末認証と接続名は未取得。

2026-12-28。4 セッションの隔離検査と 30～32 MiB での大きな DLL の試験は、すべて自作のプログラムを使用した。Windows 1.106.6 の公式媒体についても読み取りと通常の設置要求を再試験。展開済み 8 件、9 件のサイズは不変。4 組とも手順 337 で 50、再起動後の Tailscale は 1060。顧客単位の実 Pod と外部通信の隔離、公式カスタム動作の実行、ネットワークアダプターとログインは未達。

### 2026-12-28 展開ファイルの形式と参照宣言

Windows 1.106.6 の非公開の展開先を x64・ARM64 両方の自作検査プログラムで読み直した。手元の Linux x86-64 上で各 2 結果は一致し、前後の状態ファイルの SHA-256 も同じ。表は公開された PE 形式での静的宣言。イメージ長は常駐量の測定値ではない。

|媒体|対象|Machine|ファイル長 B|イメージ長 B|宣言|未対応名|
|---|---|---|---:|---:|---:|---|
|x64|tailscaled.exe|8664|26631160|60612608|50|SetThreadPriority|
|x64|tailscale.exe|8664|17957880|51937280|50|SetThreadPriority|
|ARM64|tailscaled.exe|aa64|24310264|58314752|49|SetThreadPriority|
|ARM64|tailscale.exe|aa64|16255480|50257920|49|SetThreadPriority|

再現には上記の非公開展開先を用意し、同じスコープと同じ状態で次を実行する。

```bash
for arch in x86_64 aarch64; do
    for file in tailscaled.exe tailscale.exe; do
        build/inchiki --package-mib 128 --state-scope "$scope" --state "$state" \
            --args "PFiles64\\Tailscale\\$file" "tests/filelink/$arch.exe" </dev/null
    done
done
```

署名の検証、動的に解決する関数の網羅、起動、インストール、サービス登録、認証はこの検査の対象外。4 本のイメージ長がいずれも現在の 8 MiB の枠を超える。

2026-12-28。スレッド優先度の追加後、展開済み 1.106.6 の tailscaled.exe と tailscale.exe の未対応の静的インポート名は x64、ARM64 ともに 0 件。両ゲストの検査結果と状態ファイルの前後のハッシュは一致。導入処理は 4 組とも Wix4QueryNativeMachine の手順 337 で 50、再起動後の Tailscale は 1060。第三者 DLL とサービス本体は実行していない。599 の ARM64 媒体内は引き続き x86 PE32、__p__iob が未対応。

2026-12-28。手順 599 で課題となる仮想長に対し、1 か所の大きいゼロ領域を持つ自作 DLL で 36851712 バイトのイメージを検証。公式 DLL のレイアウトや動作は未検証。ファイル長の上限 8 MiB は維持したため、展開済みの tailscaled.exe と tailscale.exe の読み込みは引き続き未対応。実サービスの登録、認証と RDP 接続は未達。

### Tailscale 1.106.6 の PE 配置の前提

2026-12-28。Linux x86-64、下記すべてを自作 loadmeta の AMD64 と ARM64 で解析し、結果が一致。パッケージの署名や実行の適合性は未判定。公式 PE は実行していない。単位はバイト。dense はゼロ領域を最大 1 か所省いたときの仮想長の見積もり。

|媒体|対象|Machine|インポート長|IAT 長|例外|Load Config|dense|
|---|---|---|---:|---:|---:|---:|---:|
|amd64|手順 337|AMD64|240|2072|8748|320|438272|
|arm64|手順 337|ARM64|240|2000|5640|320|434176|
|amd64|TSCA|AMD64|2568|528|35568|320|3334144|
|arm64|TSCA|I386|2048|268|0|192|3244032|
|amd64|tailscaled.exe|AMD64|1464|408|281592|320|26730496|
|arm64|tailscaled.exe|ARM64|1438|400|0|320|24367104|
|amd64|tailscale.exe|AMD64|1464|408|173832|320|18055168|
|arm64|tailscale.exe|ARM64|1438|400|0|320|16375808|

手順 337 の両 DLL は記述子順と IAT 順が異なる。DllCharacteristics は 0x4160、TLS 40、Debug 84。CFG を含む制御情報を検証して実装する必要がある。TSCA と両 EXE では記述子だけの長さを前提にできず、サービスの x64 版には既存の関数表上限を超える例外情報もある。ファイル長、CPU、隔離と権限の制約は別途残る。

```bash
# 前節の読取専用の媒体と検査用状態を使用する。例は amd64。
(cd tests/loadmeta && sha256sum -c SHA256SUMS)
for reader in x86_64 aarch64; do
    build/inchiki --check-msi-media "$media" --args Wix4UtilCA_X64 "tests/loadmeta/$reader.exe"
    build/inchiki --check-msi-media "$media" --args TSCA "tests/loadmeta/$reader.exe"
    build/inchiki --package-mib 128 --state-scope private/amd64 --state "$state" \
        --args '@PFiles64\Tailscale\tailscaled.exe' "tests/loadmeta/$reader.exe"
done
```

2026-12-28。手順 337 の両版で見た記述子順と IAT 順の差に、自作 PE で対応。個々の DLL の全スロットや実行の適合性は未確認。承認条件は変更していない。

### 制御フロー保護と公開関数の前提

2026-12-28。1.106.6 の上記各コマンドで `--args` の先頭に `+` を付けて実行。両 ISA の自作 loadmeta の出力が一致し、読み取り前後の状態ハッシュは一致した。Wix4UtilCA_X64 と Wix4UtilCA_A64 は共に Debug の種類 2、12、13、Load Config 320、GuardFlags 0x10017500、アドレスを取った IAT 11 件、公開関数は基数 1 で 72 件。関数 ID はそれぞれ 132 と 124。制御情報を破棄してゲストに渡すことはしない。両版の TSCA は公開関数 5 件、TSCA と両 EXE の GuardFlags は 0x800、関数 ID 数 0。ARM64 用パッケージの TSCA は I386 のまま。ヘッダーの観測のみで、インストール、サービス登録、Tailscale へのログイン、接続先の確定には至っていない。

2026-12-28。手順 337 に必要な公開枠数に対し、自作 DLL の 72 関数の呼び出しを両 PE で確認。Wix4UtilCA のコード、初期化、CFG、システム要求や実行承認は別途検証が必要。

2026-12-28。両 EXE と AMD64 の TSCA に見られる 320 バイトの Load Config、GuardFlags 0x800 の組を自作 PE で再現。ローダーのこの一条件を確認。公式ファイルの実行やサービスのインストールは未検証。

2026-12-28。手順 337 の GuardFlags 0x10017500 と同じ値、追加バイトを伴う関数表とアドレスを使用するインポート表を自作 PE で試験。実 DLL の非ゼロの追加フィールド、クッキー初期値、実行権限と実際のロードは独立した課題で、公式インストーラーの通過は未確認。

2026-12-28。x64 版 1.106.6 のサービスは例外ディレクトリ長から 23466 件、CLI は 14486 件に相当する。件数の条件を 24576 関数の自作 PE で確認した。公式ファイルの実行可能性は各レコード、ファイル長、マッピング、実行許可など別に確認する必要がある。公式媒体を読ませて両 ISA の自作クライアントと両 msiserver の 4 組で再試験した。28 完了、36 スキップ後に手順 337、状態 50 のまま。インストール未完了。

2026-12-28。手順 337 の制御情報に含まれるスタック検査に対して、非ゼロの既定値を模した自作 PE の試験を追加した。公式 DLL の設定先の値は参照していない。実 DLL の動作、署名、導入やログインは未確認。

### 手順 337 の停止理由を確認

2026-12-28。公式 1.106.6 の両媒体の SHA-256 を照合。Linux x86-64 上で両 ISA の自作セットアップ要求と msiserver の 4 通りが `sequence=337 type=257 status=50 done=28 skipped=36 reason=no-approved-dll` で停止した。CPU 種別を調べるコードの実行前で、サービスの ISA によらず独立に許可された DLL がない。認可済みの自作 DLL の場合とは区別する。同じ未確認の媒体から抜き出したものを独立した承認原本扱いにしない。後続の手順や端末の登録には進んでいない。

### Windows 参照環境での媒体署名の確認

2026-12-28。Windows 上の PowerShell 7.6 で `./tests/installer-signature.ps1` を実行する。入力は `build/tmp` に置いた同じ ISA の上記の公式 MSI。`-FetchPublicMedia` を付けたときだけ、版と ISA を固定した公式 HTTPS URL からリダイレクトを許可せずに取得し、終了時に取得分だけを削除する。既存の Windows 比較ジョブでは master への push で先頭コミットに `[verify-msi]` を明記した場合だけ、この取得と検査を実施する。ゲスト実行試験とは別の段階で実施する。

ファイル長、SHA-256 を先に照合し、書き換えと削除を共有せずにハンドルを維持して [Get-AuthenticodeSignature](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.security/get-authenticodesignature?view=powershell-7.6) で確認する。条件は埋め込み署名、Windows の判定 Valid、署名者名 Tailscale Inc.。[署名証明書の SHA-256](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509certificate.getcerthashstring?view=net-10.0) とタイムスタンプ証明書の有無も記録する。[Windows Installer の署名](https://learn.microsoft.com/en-us/windows/win32/msi/digital-signatures-and-windows-installer) の照合は媒体に対するものであり、個々のファイルの認可、ホスティングや再配布の権利は別途必要。インストーラー、DLL、サービスの実行や展開は行わない。

2026-12-28。1.106.6 の Windows CLI 2 種類のファイル長を覆う 17960960 バイトの自作 PE を両 ISA で確認。`--large-exe` は既定無効。サービス EXE は両 ISA ともこの枠を超える。今回はサイズとページ保護の試験で、公式 CLI、サービス、手順 337 の DLL を起動していない。

### AMD64 の MSI 署名結果

2026-12-28。[626f5835 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52397741959/job/162078107155) は Tailscale 1.106.6 AMD64 MSI 171610112 バイト、SHA-256 `9B7BEF47BC3B6EB717118FC591413321EB0737C59B801C5347EC71DD25CAB38B` が指定と一致。Authenticode は Valid、Tailscale Inc.、署名者証明書 SHA-256 `E5A8E8BFF302C4690B693F0D437FBA183FB1ACC49EB00E551DD2705E003949E2`、タイムスタンプ証明書あり。MSI の起動、個々の DLL の実行許可やサービス登録は行っていない。

2026-12-28。1.106.6 のサービス EXE のファイル長は AMD64 26631160 バイト、ARM64 24310264 バイト。`--large-exe` の明示指定で 26 MiB までの主実行ファイルを扱えるようにし、これらを上回る自作 PE でテストした。ヒープと仮想メモリの縮小はアプリ側の制約になる。公式サービスの起動、保存先からの大きなサービスの認可、手順 337 とログインは未確認。

2026-12-28。保存先にあるサービスを読み出す際の 64 KiB の制約を、明示的に承認した自作サービスで検証した。2.2 MB の MSI 内サービスは両 ISA で導入中と再起動時に実行できた。1.106.6 のサービス EXE 2 種類は導入中の 20 MiB 制限を超える。公式のカスタムアクションの実行可否、公開仕様外の動作、隔離、端末登録も残っている。

### ARM64 の MSI 署名結果とサービスの容量

2026-12-28。[626f5835 の Windows 11 ARM64 25H2、26200.10251、en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52397741959/job/162078107018) は 1.106.6 ARM64 MSI 178188288 バイト、SHA-256 `A1EEE062B29E7CB4464E212D29AA7F2C7DAD526BA2AC710D1D8070515E0B0E99` が指定値と一致。Authenticode は Valid、署名者 Tailscale Inc.、署名者証明書 SHA-256 は AMD64 と同一、タイムスタンプあり。日本語版 26H2 の比較は未検証。MSI の署名は内部の各 DLL の実行許可や利用条件を保証しない。

自作サービスの導入で確認した上限を 26 MiB に変更した。両公式媒体のサービス EXE はファイル長がこの範囲に収まる。手元の Linux x86-64 で公式 MSI をデータとして再確認したところ、両 ISA とも手順 337 の Wix4QueryNativeMachine で `no-approved-dll`、状態 50。自作 msiserver の 2 ISA と組み合わせた 4 件とも発行済み領域は不変。公式コードの実行、導入、登録、Tailnet への接続は行っていない。

2026-12-28。手順 337 と同じ実行順と型の自作 DLL を、CFG、TLS、クッキーと API の動的解決を組み合わせて検証した。ARM64 のディスパッチ欄を持つ PE でも通常の保護付き呼び出しが動作した。実際のディスパッチ呼び出し、公式 DLL の追加保護フィールド、各初期値と実行権限は別途確認が必要。

### 1.106.6 の Binary 表での照合

2026-12-28。Linux x86-64、通常の最適化ビルドで `tools/msi-digests "$MSI"` を各公式 MSI に対して実行。別途入手し上記の SHA-256 に一致する、所有者専用 0400 の単一リンクのファイルを使う。媒体ごとに 2 種類の自作検査用 PE で次の 2 行を各 1 回読み出した。両リーダーの SHA-256 は全件一致した。[全ハッシュ一覧](../tests/msidigest/streams.txt) と [リーダー識別子](../tests/msidigest/SHA256SUMS) を参照。

| MSI | Binary.Name | バイト数 |
|---|---|---:|
| amd64 | Wix4UtilCA_X64 | 423704 |
| amd64 | TSCA | 3300856 |
| arm64 | Wix4UtilCA_A64 | 419096 |
| arm64 | TSCA | 3171320 |

最適化なしの試験ビルドは両 MSI ともワーカーがシグナル 9 で終了した。原因は未確定。上限は緩和していない。`tests/installer-signature.ps1` は署名を確認して読み取りロックを維持したまま、対応 CPU の同じ自作 PE を Windows ファイアウォールで個別に遮断し、各行の長さとハッシュも比較する。DLL の個別署名、実行許諾、サービス導入、端末の登録、接続は未確認。この検査で DLL をロードしたり、媒体から取り出して配布したりしない。

### DLL 署名を区別する参照試験

2026-12-28。媒体全体の Authenticode、個別の格納データの同一性、各 DLL の署名は独立に記録する。`tests/installer-signature.ps1` で媒体の照合とロックの後、比較専用の [独立したリーダー](../tests/msidigest/ReadOnlyMsi.cs) から同じ Binary の 1 行を 32749 バイト単位で読み、[.NET 10 の SHA256.HashData](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.sha256.hashdata?view=net-10.0) を使用する。自作 PE の値と違えば失敗する。読み出しは 1 本 4 MiB 以下に制限し、ディスクには取り出さない。

[Get-AuthenticodeSignature](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.security/get-authenticodesignature?view=powershell-7.6) の Content でバイト列の判定も記録する。比較ホストのプロバイダーが形式を扱えない場合もある。`verified=True` は Status が Valid、SignatureType が Authenticode、かつ署名者の証明書がある場合に限定した。この条件に届かない結果は未検証であり、署名が存在しないという結論は出さない。測定した文字列を実行や再配布の許諾に使わない。

2026-12-28。手順 337 の読み取り専用の調査で、Load Config の末尾の非ゼロ欄は x64 が 5、ARM64 が 2。両者とも GuardFlags は 0x10017500。追加機能が無効のまま 5 欄がある自作 PE を両 ISA で試験した。実 DLL での各欄の内容や配置、x64 の VolatileMetadataPointer、その他の互換性、利用権限と実行の承認は別途確認が要る。今回の実装で手順 337 を通せたとは判定していない。

2026-12-29。`tests/winsock` でセッション内の IPv6 専用 TCP と UDP を追加確認した。ホストのループバック、外部の認証・中継、トンネルへの接続は引き続きできない。

[2b88c105 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52411761799/job/162125271901) は AMD64 の公式 1.106.6 で 2 本とも自作 PE の長さと SHA-256 が互換環境と一致。[4dcd7543 の同環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52412518985/job/162127811581) でも別の Windows 読み取り処理と一致した。MSI 自体は Valid。Content での DLL 2 本の結果は共に NotSigned、None、verified=False。メモリ上での判定方法の適用可否を含め、個々の署名は未検証とする。

### 署名判定の対照試験

2026-12-29。参照用 Windows の PowerShell 7 で `./tests/msidigest/control.ps1` を実行する。ネットワークからの媒体取得は不要。自作の未署名 PE は SHA-256 一致を、インストール済みの比較用 DLL と EXE はファイル名での検査で Authenticode が Valid であることを前提とする。ファイルは共有書き込みと削除を許可せずに開き、同じ内容を [PowerShell 7.6 の Content](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.security/get-authenticodesignature?view=powershell-7.6#-sourcepathorextension) に、拡張子、先頭にドットのある拡張子、ファイル名の 3 通りで渡す。署名済み入力が利用できなければ未検証。未署名の入力の承認や、承認時の証明書の違いは失敗とする。OS の証明書ストアは変更しない。

### 個別 PE の署名と内容の照合

2026-12-29。Windows 参照試験で、媒体の信頼性、格納データ全体のハッシュ、コンポーネントの Authenticode 判定に加え、[image.ps1](../tests/msidigest/image.ps1) で以下を別々に測る。実行許可やドライバーの署名要件には転用しない。

1. [PE 仕様の証明書表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-attribute-certificate-table-image-only) にある単独の PKCS#7 を [.NET 10 SignedCms](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.pkcs.signedcms.checksignature?view=windowsdesktop-10.0) で検査する。`cms=True` は埋め込まれた署名者の証明書を使った署名値の検査に限る。
2. [SPC_INDIRECT_DATA_CONTENT](https://learn.microsoft.com/en-us/windows/win32/api/wintrust/ns-wintrust-spc_indirect_data_content) が PE と SHA-256 を指すことを確認。識別子は [WinTrust.h、6d6617a8](https://github.com/microsoft/win32metadata/blob/6d6617a8eee57d7c4f6c55d8c23e35064ea69b9e/generation/WinSDK/RecompiledIdlHeaders/um/WinTrust.h#L1087-L1092) を参照。[PE 仕様付録 A](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#appendix-a-calculating-authenticode-pe-image-hash) に従いチェックサム欄、証明書表のディレクトリエントリと証明書表本体を除いたハッシュの一致を `image_hash` で示す。生データがヘッダー直後から証明書表直前まで連続する場合に限定。隙間、追加データ、複数署名者、未対応の形式や解析エラーは未検証とし、算出できたハッシュの不一致は失敗。
3. 参照時刻のコード署名用証明書チェーンの結果も記録する。[AIA での発行者取得](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.disablecertificatedownloads?view=net-10.0) を無効にして[キャッシュによる失効確認](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509revocationmode?view=net-10.0) を行う。キャッシュが不足すると判定できない。過去の署名時刻やタイムスタンプを含む Windows の信頼ポリシーはこの照合の範囲外であり `trust=unassessed` とする。

`tests/msidigest/control.ps1` は未署名の自作 PE でハッシュの既知解、独自に構成した ASN.1 の通常入力と末尾余分の拒否、インストール済みの署名済み対照で証明書の一致を検査する。`tests/installer-signature.ps1` は別途、固定した媒体で同じ観測を行う。コマンド、必要な前提と測定対象は上記参照。バイト列は読み取り専用の参照データとし DLL を起動・抽出・保存しない。

2026-12-29。[4a360f27 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52415676104/job/162138486689) で PowerShell 7.6.11、.NET 10.0.16 を使用。pwsh.dll と pwsh.exe はパスで Valid、Authenticode だったが、同じバイト列を Content で与えると拡張子の指定 3 通りとも NotSigned、None。対照の未署名 x64 PE も全件 NotSigned。Content の結果から個別の PE が未署名とは推定しない。

IPv6 対応の自作システムサービスで、別途保管した 1.106.6 両 MSI の読み取りと実行前の判定を再試験した。手元の Linux x86-64 でクライアントとサービス各 2 ISA の 4 組とも手順 337、型 257、完了 28、条件によるスキップ 36、未承認の DLL でコード 50。導入の成功、製品の起動、認証、Tailscale への端末の登録はいずれも未達。

[7dcf7562 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52416155312/job/162140134130) で AMD64 1.106.6 の 2 本とも CMS 署名値と対象ファイルの SHA-256 が一致。PowerShell 7.6.11、.NET 10.0.16。自作 x64 PE は表なし、参照用 pwsh.dll と pwsh.exe は照合に成功し、オフラインのチェーンも Valid だった。

| Binary キー | 署名者証明書 SHA-256 | 参照時刻のチェーンの問題 |
|---|---|---|
| TSCA | `E5A8E8BFF302C4690B693F0D437FBA183FB1ACC49EB00E551DD2705E003949E2` | RevocationStatusUnknown、OfflineRevocation |
| Wix4UtilCA_X64 | `D95336DD2022934D80E3F3A4F938DD66EC7076BBBA680F76C11F2B54B346D61D` | NotTimeValid、RevocationStatusUnknown、OfflineRevocation |

これは実行の承認、発行元の信頼性や過去の署名時点での失効状態を確認した結果ではない。個別 DLL は未実行。

### RFC 3161 の検査

2026-12-29。現在の有効期間エラーと署名時点の検査を区別するため、[RFC 3161](https://www.rfc-editor.org/rfc/rfc3161.html) と [Windows の識別子](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/wincrypt.h#L1551-L1553) に基づいた [追加の読み取り](../tests/msidigest/stamp.ps1) を行う。対象は通常の RFC 3161 トークンが 1 個の場合。新しい v2.1 形式や旧式の副署名、複数値は未対応と記録する。[TryDecode](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.pkcs.rfc3161timestamptoken.trydecode?view=windowsdesktop-10.0) が全体を消費し、[VerifySignatureForSignerInfo](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.pkcs.rfc3161timestamptoken.verifysignatureforsignerinfo?view=windowsdesktop-10.0) が当該署名と時刻認証局の署名の対応を確認したときだけ `Bound` として時刻を表示する。トークンがない、または確認できない場合に未検証の時刻へ切り替えない。

発行者証明書の期間内かを検査し、[VerificationTime](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.verificationtime?view=net-10.0) をその時刻とした発行者と時刻認証局の 2 件のチェーンを別に構築。現在時刻での検査を保ち、いずれも失効確認はキャッシュに限定する。キャッシュが当時の情報を持つ保証はない。Windows が有効と認めたという結論や、第三者の利用権、インストール許可には用いない。

[4dcd7543 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52412518985/job/162127811487) で 1.106.6 の ARM64 媒体は Valid。TSCA と Wix4UtilCA_A64 は自作 PE、別の Windows API 読み取り、互換環境の測定で 2 本とも長さと SHA-256 が一致。PowerShell の Content はどちらも NotSigned。英語版 25H2 26200.10251 での比較である。

2026-12-29。自作の手順 337 で公開された PE 規則に沿った 5 バイトの関数表、GuardFlags 0x10017500 と追加の予約欄を一緒に試験した。実 DLL の機能や許認可を検証したものではない。

[自作試験 b6896174、Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52419576513/job/162151786628) で Windows 用 1.106.6 AMD64 の TSCA は 2026-12-15 01:46:10 UTC、Wix4UtilCA_X64 は 2025-08-28 21:45:25 UTC のトークンと署名の結び付きを確認。両方とも発行者証明書の有効期間内だった。Wix4UtilCA_X64 の現在時刻で出た NotTimeValid は当時の検査では出ず、2 件とも発行者と時刻認証局で RevocationStatusUnknown と OfflineRevocation が残った。失効状態と信頼性の確認は未完了。手順 337 以降の承認を変更していない。

2026-12-29。ソケットのイベントと完了ポートを実装した後の Linux x86-64 で、公式 1.106.6 両媒体へのインストール要求を再検査。2 種類の自作クライアントと両サービスの 4 条件とも手順 337、型 257、28 完了、36 スキップ、`no-approved-dll`、MsiInstallProduct=50。承認を追加していない。外部通信、公式アプリの実行、サービス起動、登録名の取得は未達。

[7dcf7562、Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52416155312/job/162140133960) と [b6896174、同環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52419576513/job/162151787372) は ARM64 媒体で TSCA と Wix4UtilCA_A64 の CMS、PE ハッシュが一致。署名者証明書はそれぞれ前述の x64 用と同一。RFC 3161 が結び付いた時刻は TSCA が 2026-12-15 01:43:31 UTC、Wix4UtilCA_A64 が 2025-08-28 21:45:18 UTC で発行者の有効期間内。当時のチェーンは両方とも時刻認証局と発行者のキャッシュが不足しており、失効は未確認。インストール操作を実行した結果には含めない。

### IPv6 の経路照会を追加したサービスでの確認

2026-12-29。両 ISA の自作 iphlpsvc と msiserver で ::1/128 の照会を試験した。手元の Linux x86-64 で、公式 1.106.6 MSI を読み取り専用とした上で `--install-service` による導入を再試験。自作クライアントとサービスの全 4 組が 28 件処理、36 件スキップ後に手順 337 の `Wix4QueryNativeMachine_X64` または `Wix4QueryNativeMachine_A64` で 50（`no-approved-dll`）を返した。状態の先頭 262144 バイトは変更なし。公式 DLL の実行、製品の登録、外部接続は行っていない。

2026-12-29。手順 337 の x64 DLL で見た Load Config の非ゼロの volatile 情報に対応する [自作 DLL の検証](results.md#x64-の追加情報を持つ保護付き-dll) を追加。実 DLL の参照先やコードの挙動は未確認。公式 1.106.6 MSI に対して自作 PE での通常の導入依頼を両 ISA、両 msiserver の 4 組で再実行し、手順 337 で 50、`no-approved-dll` を確認。承認対象は広げていない。

## 保存領域から登録状態を確かめる

作成時に 256 MiB を指定した場合は、同じ容量とスコープを明示する。次のコマンドはサービス用と CLI 用に加えて画面用のファイルも照会する。

```bash
source tools/workspace-env
tools/host
tools/tailscale-status --package-mib 256 --with-ui "$scope" "$state"
```

容量を省略すると 128 MiB、`--with-ui` を省略すると従来の 2 ファイル。検査は保存領域を読み取り専用で開き、製品の登録、サービスの状態、各ファイルを別々に報告する。終了値 0 は両 ISA の照会結果の一致を示す。サービスの起動や接続試験は行わない。2027-01-01 の追加試験は自作データのみ。

2026-12-29、Linux x86-64 で 1.106.6 の各展開先をオフラインで照合した。**Windows 版 Tailscale は両方とも未導入**。ここでの「ファイルあり」は展開済みという意味に限る。Tailnet への参加、認証、SSH と RDP の接続先はまだない。

```bash
source tools/workspace-env
tools/host
# 展開時と同じスコープ、同じ 128 MiB のパッケージ領域を持つ専用保存先を指定
tools/tailscale-status "$scope" "$state"
```

[検査コマンド](../tools/tailscale-status) は自作の AMD64 と ARM64 の [検査 PE](../tests/installstate/client.c) を各ファイルに対して実行する。終了値 0 は照会と両読取結果の照合が成功した意味。全 8 回で `matches=0 installed=0 service-error=1060`。照合後の保存先全体の SHA-256 は検査前と一致。別途、試験側で保存ファイルの各データ領域を直接読み、ページ検査用の 4 バイトを除いて計算した値とも一致した。

| 公式 MSI | 対象 | バイト数 | 展開済み内容の SHA-256 |
| --- | --- | ---: | --- |
| AMD64 | tailscaled.exe | 26631160 | f3fd064ea705f36b073a54dee231f1ac16f265e3b01baaa9552bc17dc75f1bc5 |
| AMD64 | tailscale.exe | 17957880 | fc78417d49bd955197727e1fc9c39ec314982f6320849511d377e3fe8f3cc6ce |
| ARM64 | tailscaled.exe | 24310264 | 5bafb60869b9b23c067d205392f979f21b62486429d81fcd39d6c0f41d9af21e |
| ARM64 | tailscale.exe | 16255480 | 2c82e620a928e8059c9317d4af3b44a14ce4da02e12b737a4083072190b747cb |

検査は毎回保存先を開き直す。使用を止めたボリュームを使うこと。照合は複数時点の結果の比較で、認証・署名検証やスナップショット全体の一貫性を保証しない。製品名の完全一致、現在の互換層の機械単位の登録範囲と展開パスを対象にする。他のインストール先や別ユーザーの登録、稼働中のマシンは検索しない。

## インストーラー原本を含めた容量

2026-12-29。1.106.6 の AMD64 は展開 103184332 バイトと原本 171610112 バイトの合計 274794444 バイト、ARM64 は 127550652 と 178188288 の合計 305738940 バイト。従来の 256 MiB を上回る。[自作媒体の試験](results.md#msi-の保存製品登録起動と再起動) で同じ原本長と 256 MiB 上限までの保存を確認した。圧縮内容・展開量が異なるので、実際の導入時間や必要資源の測定には使えない。公式媒体での手順 337 の承認、導入、登録、起動と認証は未達。展開専用の 128 MiB 保存先に変更はない。

## ServiceInstall の依存先

2026-12-29。公式 1.106.6 の AMD64 と ARM64 の両 MSI を、両 ISA の [自作 PE](../tests/msisvcfields/SHA256SUMS) で読み取り専用の照会。`build/inchiki --msi-media "$MSI" "tests/msisvcfields/$reader.exe"` で 4 組とも表示名 9 文字、説明 58 文字。Dependencies は Dnscache、iphlpsvc、netprofm、WinHttpAutoProxySvc の順で二重終端。LoadOrderGroup、StartName、Password、Arguments と ServiceControl の引数欄は空。アカウント、パスワードや引数は [NULL 判定](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordisnull) だけに限定する。登録と実行は同じ列構成の自作パッケージで試験した。公式媒体での手順 337 の制約は残る。

2026-12-29、実際の 1.106.6 の依存先 4 件を持つ自作サービスで、インストール処理から独立した再起動を確認。公式媒体をデータとして両 CPU のインストーラー試験を再実行した 4 組は、引き続き Wix4QueryNativeMachine のシーケンス 337、未承認 DLL のため 50 で停止。登録数 0、サービス照会は 1060。公式サービスは未起動で、接続用のホスト名は未発行。

2026-12-29、1.106.6 の前提 4 サービスを実際に利用する [自作サービス](../tests/svcroute/check.h) の再起動を確認した。セッション内の localhost と接続なしの環境を対象とし、公式 DLL、サービスと Tailnet への参加は未検証。

## サービスとのローカル通信

2026-12-29。[公式のサービス説明](https://tailscale.com/docs/reference/tailscaled) と [公開されている Windows の接続失敗例](https://github.com/tailscale/tailscale/issues/17863) から、階層のあるローカルパイプが必要になると判断した。実装では利用するサービスと末端の名前を明示する。[自作サービスとクライアント](../tests/svclocal/) の通信を確認した。1.106.6 の実際の利用名やアクセス権の確定、LocalAPI、第三者コードの起動、登録や接続には至っていない。

### 手順 337 と 599 の PE 読み込み条件

2026-12-29、Linux x86-64。1.106.6 の上記 2 媒体を読み取り専用で使用。事前に SHA-256 を照合してから次を実行する。`MSI64` と `MSIARM` は所有者の読み取りだけを許すファイル。実行前後のハッシュは一致した。

```bash
build/inchiki --inspect-msi-action "$MSI64" Wix4UtilCA_X64 WixQueryNativeMachine guest/system/x86_64.exe
build/inchiki --inspect-msi-action "$MSIARM" Wix4UtilCA_A64 WixQueryNativeMachine guest/system/aarch64.exe
build/inchiki --inspect-msi-action "$MSI64" TSCA CheckServiceDependencies guest/system/x86_64.exe
build/inchiki --inspect-msi-action "$MSIARM" TSCA CheckServiceDependencies guest/system/aarch64.exe
```

初回は 337 が両方とも Guard CF slot initializer。x64 の RVA は 0x3f840、ARM64 は 0x417e0。いずれも CastGuard 予約先の初期値はゼロ。599 は x64 でインポート領域の未対応バイト、ARM64 媒体は Machine 0x14c のため停止。32 ビット x86 の結果を ARM64 成功に合算しない。DLL は実行していない。

2026-12-29。未使用の CastGuard 予約先に対応後、1.106.6 の 337 の読み取り専用検査は x64 で例外ハンドラー参照位置 0x5d770、ARM64 で巻き戻しコード 0xec に進んだ。599 の結果は不変。承認なしの通常導入は両サービスと両媒体で 337、エラー 50、登録製品 0、サービス照会 1060。

2026-12-29、0xec に対応後、ARM64 の 337 は例外ハンドラー参照位置 0x5e418 で停止。両版とも DLL 内の実行可能領域で、関数表に開始位置の記録がある。DLL を実行することなく PE 検査が停止した位置を記録した。

2026-12-29。1.106.6 の 337 は、関数表全体を先に検査するようにして x64 でフラグ付きの巻き戻し情報 0x21、ARM64 で圧縮形式 0xc0003d を検出。例外ルーチンを実行した結果ではない。先に検査範囲を広げたため、全ハンドラーの照合が通ったかは保留。599 は未解決。

2026-12-29、Linux x86-64。`--inspect-msi-action` で上記の 1.106.6 を検査。ARM64 の手順 337 は初めて PE 配置、インポート、例外表、直接エクスポート WixQueryNativeMachine の全確認を通過した。419096 バイト、Machine 0xaa64、終了 0。x64 は手順 337 のバージョン 2 巻き戻し情報で停止。599 は未解決。実際のコード実行、導入、製品登録、認証のいずれもこの検査の対象には含まない。

2026-12-29、Linux x86-64 で 1.106.6 の `--inspect-msi-action` を再試験。手順 337 の WixQueryNativeMachine は AMD64 423704 バイト、ARM64 419096 バイトとも配置とリンク情報の検査に合格。手順 599 の CheckServiceDependencies は AMD64 3300856 バイトで合格。後者で 52 件と 12 件の記述子参照列を確認した。ARM64 媒体の同じキーは Machine 0x014c の PE32 のため拒否した。両媒体とも試験前後でハッシュは同じ。導入要求は自作の申請側とサービス側の 4 通りで手順 337 の `no-approved-dll`、エラー 50 で停止。登録なし、サービス 1060、ファイル 3。上のデータ検査だけでは実行許可を与えない。

### 保存領域から両 EXE を検査する

2026-12-29、Linux x86-64。1.106.6 を展開した専用の 128 MiB パッケージ領域をオフライン検査した。`STATE` と `SCOPE` はそれぞれの媒体を展開した時の保存先とスコープを指定する。最初の試行は当環境の起動時スタック 8 MiB では領域確保に失敗。`tools/large-exe` で子だけを 1 MiB 以下にして再試験した。

```bash
source tools/workspace-env
tools/host
before=$(sha256sum <"$STATE")
for name in tailscale.exe tailscaled.exe; do
    tools/large-exe --package-mib 128 --state-scope "$SCOPE" \
        --inspect-program "$STATE" "PFiles64\\Tailscale\\$name" </dev/null
done
test "$(sha256sum <"$STATE")" = "$before"
tools/tailscale-status "$SCOPE" "$STATE"
```

| 媒体 | EXE | ファイル長 | 仮想イメージ長 | 例外表の関数数 | 検査終了値 |
|---|---|---:|---:|---:|---:|
| AMD64 | tailscale.exe | 17957880 | 51937280 | 14486 | 0 |
| AMD64 | tailscaled.exe | 26631160 | 60612608 | 23466 | 0 |
| ARM64 | tailscale.exe | 16255480 | 50257920 | 0 | 0 |
| ARM64 | tailscaled.exe | 24310264 | 58314752 | 0 | 0 |

両方の保存先で検査前後の SHA-256 は一致した。仮想イメージ長は疎なゼロ領域を含み、常駐メモリとは異なる。ARM64 の関数数はこの形式で見つかった件数。実行時の巻き戻し能力は未確認。ファイルの配置、静的インポートの解決、リソースと例外表の検査だけを行い、実行、サービス登録、ドライバー、認証、端末登録、RDP 到達は未達。

2026-12-29。セッション専用の IP Helper に IPv4・IPv6 の単一ホスト経路とユニキャストアドレスの照会を追加した。自作 Windows PE による照会、iphlpsvc への委譲、別 ISA のサービスからの結果を確認。導入先のネットワークはループバックだけで、Wintun デバイス、Tailscale IP、外部トラフィックの送受信は未検証。`50d9133a` で確認した読み取り専用の保存先は両媒体とも `matches=0 installed=0 service-error=1060`。

### Windows App SDK との関係

2026-12-29。[Tailscale 公式の MSI 手順](https://tailscale.com/docs/install/windows/msi) では v1.106 以降に `TS_WINUI=0` を指定すると Windows App SDK と Windowed UI が除外される。1.106.6 の私有媒体を `build/inchiki --msi-media "$MSI" tests/msifeatures/x86_64.exe` と ARM64 の検査 PE で確認した。

- 両媒体の機能は Complete、その子の Core と UI、UI の子の WindowedUI。既定のレベルは各 1。条件表は Msix64 が未定義か OSBUILDNUMBER が 17763 未満なら WindowedUI を 0、Msix64 が定義されてビルドが 17763 以上かつ TS_WINUI が文字 0 なら 2 にする。
- Core にクライアント、サービス、WinTun がある。UI の従来のクライアントと、WindowedUI の 4 つの構成要素は別。両方の MSI で `InstallWindowsAppRuntime` は 4001 番で `$tsguiDLL = 3` のときに要求される。インストールの手順 337 と 599 にはこの条件がない。判定を省略して先へ進めない。
- [Windows App SDK のブートストラップ](https://learn.microsoft.com/en-us/windows/apps/windows-app-sdk/use-windows-app-sdk-run-time) が Microsoft の純正パッケージの存在自体を必須とする場合、標準構成での同梱は独自実装の要件と衝突する。UI を省く設定でのサービス・CLI 検証とは分けて扱う。純正部品の導入や再配布はしていない。

### TS_WINUI=0 で選んだファイルを保存する

2026-12-29。Tailscale 1.106.6 の公式 MSI を非公開の読み取り専用データとして検査した。[公式の指定](https://tailscale.com/docs/install/windows/msi) を自作の選択処理に渡した。この手順はサービスを登録しない。

| MSI | 既定のファイル数 | バイト数 | TS_WINUI=0 のファイル数 | バイト数 |
|---|---:|---:|---:|---:|
| AMD64 | 8 | 103184332 | 4 | 74786824 |
| ARM64 | 8 | 98955972 | 4 | 70558464 |

`MSI` は上記ハッシュを確認した私有媒体のパス。リポジトリ直下で実行し、`STATE` に新規の保存先を指定する。別媒体には別のスコープと保存先を使う。

```bash
set -euo pipefail
source tools/workspace-env
tools/host
umask 077
CPU=x86_64
WORKER=aarch64
SCOPE=choice/amd64
STATE="$PWD/build/selected-amd64.state"
# ARM64 媒体なら次の行に置き換える
# CPU=aarch64 WORKER=x86_64 SCOPE=choice/arm64 STATE="$PWD/build/selected-arm64.state"
for f in guest/pick tests/msipick tests/msichoice tests/installstate; do
    (cd "$f" && sha256sum --strict --quiet -c SHA256SUMS)
done
for arg in + +TS_WINUI=1 +TS_WINUI=0; do
    build/inchiki --query-msi-media "$MSI" --args "$arg" "tests/msichoice/$CPU.exe" </dev/null
done
opts=(--package-mib 128 --state-scope "$SCOPE")
build/inchiki "${opts[@]}" --create-state "$STATE"
build/inchiki "${opts[@]}" --state "$STATE" --msi-media "$MSI" --args +TS_WINUI=0 \
    --system-services "tests/msipick/$CPU.exe" "guest/pick/$WORKER.exe" </dev/null
for reader in x86_64 aarch64; do
    for leaf in tailscaled.exe tailscale.exe tailscale-ipn.exe wintun.dll tsgui.dll \
        Microsoft.WindowsAppRuntime.Bootstrap.dll resources.pri 'Assets\Twemoji.ttf' tailscale-gui-386.exe; do
        build/inchiki "${opts[@]}" --inspect-state "$STATE" \
            --args "Tailscale Tailscale PFiles64\\Tailscale\\$leaf" "tests/installstate/$reader.exe" </dev/null
    done
done
```

両媒体とも既定と 1 の選択が一致。0 ではサービス、CLI、従来の GUI、Wintun のみを保存した。両 ISA の自作 PE で再度開き、4 ファイルの SHA-256 が全展開時と一致した。Windows App SDK ブートストラップ、tsgui.dll、resources.pri とフォントの不在も確認した。CLI とサービスの配置検査は 4 件合格。照会は `installed=0`、`service-error=1060`。導入、ドライバー、外部通信、端末登録、RDP 接続先は未確認。

2026-12-29、Linux x86-64。選択保存の実装後に通常の `MsiInstallProductW` を 1.106.6 の各媒体に対し、両 ISA の自作 msiserver で再試行した。4 組とも手順 337、種類 257、完了 28、スキップ 36、`no-approved-dll`、戻り値 50。状態ヘッダーのハッシュは変わらず、製品なし、サービスのエラー 1060、サービスファイルのエラー 3。選択保存済みの領域とは別の初期状態で確認した。

### Windows Installer から呼ぶ DLL の形式

2026-12-29、Linux x86-64。私有媒体 1.106.6 の読み取り専用検査で、以下の 4 件の直接エクスポート宣言を確認した。媒体の前後のハッシュは一致した。

```bash
source tools/workspace-env
tools/host
build/inchiki --inspect-msi-export "$MSI64" Wix4UtilCA_X64 WixQueryNativeMachine guest/system/x86_64.exe
build/inchiki --inspect-msi-export "$MSI64" TSCA CheckServiceDependencies guest/system/x86_64.exe
build/inchiki --inspect-msi-export "$MSIARM" Wix4UtilCA_A64 WixQueryNativeMachine guest/system/aarch64.exe
build/inchiki --inspect-msi-export "$MSIARM" TSCA CheckServiceDependencies guest/system/aarch64.exe
```

手順 337 は媒体に対応する PE32+。599 は AMD64 媒体で PE32+ AMD64、ARM64 媒体で PE32 x86（0x014c、0x010b、3171320 バイト）。ARM64 上で 32 ビットの処理を呼ぶには、別の実行プロセス、32 ビットの Windows ABI、インストーラーのハンドル仲介が必要になる。x86 の実行と WOW64 は未実装。各 DLL の実行、署名の失効判定やインストールの成功を示す試験ではない。

### 失効確認の追加測定

2026-12-29、PowerShell 7、.NET 10.0 の [X509ChainPolicy.RevocationMode](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.revocationmode?view=net-10.0)、[UrlRetrievalTimeout](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.urlretrievaltimeout?view=net-10.0)、[DisableCertificateDownloads](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.disablecertificatedownloads?view=net-10.0) に従った。

比較用 Windows の `./tests/installer-signature.ps1 -FetchPublicMedia -CompareRevocation` に限定する。既知の媒体全体と個別ストリームの SHA-256、署名、時刻の結び付き、有効期間と PE ハッシュを検査した後、参照用 PowerShell からプラットフォームの失効確認を要求する。インターネットに出られない場合や応答が得られない場合の状態も残す。発行者の自動ダウンロードを無効のままにして、失効情報の取得タイムアウトを 6 秒にした。OS のキャッシュを利用する場合もあり、過去の失効履歴全体を保証できない。ゲストの外部通信、証明書の追加、実行の許可には用いない。

2026-12-29。自作 MSI だけを使い、サービス登録と 2 本の明示許可済み DLL を含む 4 セッションを Linux x86-64 コンテナで同時検査した。128 MiB の保存先でも他セッションのファイル、共有メモリ、タイマー、UDP、サービスの起動原本と保存先の交換を拒否した。手元での閉じた試験と、実際の顧客間隔離、外部通信を持つプロファイル、接続先の認証とは分ける。試験の合格は任意の DLL の許可に使わない。

### 別の署名媒体に含まれる汎用 DLL との照合

2026-12-29、比較用の [公式 1.106.5](https://github.com/tailscale/tailscale/releases/tag/v1.106.5) と、導入対象 1.106.6 を区別した。前者の [AMD64 用 SHA-256](https://pkgs.tailscale.com/stable/tailscale-setup-1.106.5-amd64.msi.sha256) は `d1ac89d55bbc069f17edc3b8f6cb5f22c279b91b39bec9b6c3bda0de9e9aeb9d`、[ARM64 用](https://pkgs.tailscale.com/stable/tailscale-setup-1.106.5-arm64.msi.sha256) は `159420fbec0c1df5c3b60680e8b29c70053ec41053cb3e2538290f93a8f5159a`。

Linux x86-64 の両 ISA の自作リーダーで、`build/inchiki --check-msi-media "$PRIOR" --args "$KEY" "tests/msidigest/$CPU.exe"` を実行した。キー Wix4UtilCA_X64 は 423704 バイト、Wix4UtilCA_A64 は 419096 バイト。長さと SHA-256 はそれぞれ [1.106.6 で固定した値](../tests/msidigest/streams.txt) に一致した。TSCA は両方とも長さだけが一致。ダイジェストが異なるため代用できない。

比較用 Windows では `./tests/installer-signature.ps1 -FetchPublicMedia -CompareRevocation -CompareUtility` を使う。別の MSI の全体のハッシュと Authenticode の検証を先に行い、汎用 DLL だけを同じ長さと SHA-256 で照合する。参照環境での比較、読み取り専用の検査、実行許可の判断は独立させる。どの照合も製品のインストール処理を呼ばない。

### 手順 337 の 2 つの配布版を全バイト比較する

2026-12-29。手元の Linux x86-64 で `tools/host && tools/record-source` の後に下記を実行した。`PRIOR` は対応する 1.106.5、`MSI` は 1.106.6。`OLDHASH` と `NEWHASH` はそれぞれの公開 SHA-256 で、ファイルの中から信頼の根拠を作らない。

```bash
source tools/workspace-env
# AMD64。ARM64 の場合はこの行を cpu=arm64 にする
cpu=amd64
read -r machine key bytes digest < <(grep "^$cpu Wix" tests/msidigest/streams.txt)
tools/compare-msi-record "$PRIOR" "$OLDHASH" "$MSI" "$NEWHASH" "$key" "$bytes" "$digest"
```

Wix4UtilCA_X64 は 423704 バイト、Wix4UtilCA_A64 は 419096 バイトの全体が合致した。各比較で x64 PE は前の版、ARM64 PE は導入対象の版を読み取った。実行する命令は自作のものだけ。599 の TSCA は両方とも別の識別値で対象外。

[Windows Server 2025 x64、f2d23d54](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52452218469/job/162260851320) で公式 1.106.6 AMD64 の MSI は Authenticode Valid。オンライン失効確認を有効にした発行者と時刻認証局のチェーンは、TSCA と Wix4UtilCA_X64 のいずれも署名時点で Valid。`Get-AuthenticodeSignature -Content` の結果はどちらも NotSigned。ファイル名を指定した OS の判定とは分ける。

### メモリとファイルの署名ポリシーを区別する

PowerShell 7.6 の [Get-AuthenticodeSignature](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.security/get-authenticodesignature?view=powershell-7.6) でファイルとメモリの判定を分ける。比較専用 Windows で `./tests/installer-signature.ps1 -FetchPublicMedia -CompareRevocation -FilePolicy` を指定する。1.106.5 の汎用 DLL だけを比較する場合は `-CompareUtility` を追加する。通常のメモリ照会時は DLL を作成しない。

追加のパスによる確認では、固定した MSI と DLL の各ダイジェスト、CMS、PE ハッシュ、タイムスタンプの一致後に限り、比較プロセスがワークスペースの使い捨てディレクトリでファイルを作成する。再度ハッシュを確認した読み取りロック中に、署名の種類、Windows の判定、署名者の一致とタイムスタンプの有無を確認する。終了処理で削除する。DLL のロード、インストール、証明書ストアの変更、成果物への追加を行わない。

### 読み取り専用の照合と実際のインストーラーの起動を分ける

[15e5d1c3、Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52454691251/job/162268917160) で AMD64 MSI 1.106.6、1.106.5 の両方が Valid。どちらの Wix4UtilCA_X64 もファイルの Authenticode が Valid で、CMS と署名者が一致しタイムスタンプあり。1.106.6 の TSCA も同じ確認に合格。メモリ指定の判定とは異なる。比較 Windows で DLL の実行は行わなかった。

2026-12-29。手元の Linux x86-64、外部通信なしの専用・使い捨てセッションで、依頼のあった Windows 版クライアントの導入に限って手順 337 の汎用 DLL 一つを個別に指定した。自作プログラムによる同じ隔離設定の検証、配布元と署名の検証、別の版との全バイト照合を先に実施。比較結果による自動許可はない。前版の読み取り専用の照合用原本と現行 MSI は別入力で、実行側は現行 MSI の Binary を読み込む。参照用ファイルはワークスペース内の所有者専用ディレクトリで作成し、試験後に状態とともに破棄した。署名があっても 599 の部品を前版で代用しない。

再現時は上記の全バイト比較と同じ引数を使う。`REFERENCE` は実行者が確認し別途許可した前版の同一内容の原本、`STATE` は空の専用領域。指定する媒体、実行ファイル、原本のハッシュ、隔離、使用許諾を必ず個別に確認する。リポジトリには MSI、第三者製 DLL、製品ファイルや端末情報を含めない。

```sh
build/inchiki --package-mib 128 --state-scope isolated/amd64 --create-state "$STATE"
build/inchiki --package-mib 128 --state-scope isolated/amd64 --state "$STATE" \
  --msi-media "$MSI" --msi-action Wix4UtilCA_X64 --dynamic --peer-dll "$REFERENCE" \
  --install-service tests/msisetup/x86_64.exe guest/system/x86_64.exe </dev/null
```

`Wix4QueryNativeMachine_X64`、順序 337、型 257、28 件処理、36 件スキップ。原本なしでは 50、原本指定時は `1603 reason=dll-attach`。DLL_PROCESS_ATTACH で初期化に失敗し、アクション本体の呼び出しに進まなかった。発行済み状態は不変、製品数 0、サービス 1060、ファイル 3。ARM64 版での同じ起動は未検証。OS の署名判定、起動の可否、ホスティング権は別々の問題として扱う。

### DLL_PROCESS_ATTACH 中の診断

2026-12-29。自作 DLL で診断を検証し、同一ビルドで直接の syscall と svc の拒否、FD・ファイル・IPC とセッションの分離、128 MiB の 4 セッション同時導入を再確認した。手順 337 一つに限定した同じ入力での通常導入は `reason=dll-attach last-error=VirtualProtect/487`、状態 1603。手元 Linux x86-64 の本体 SHA-256 は `d6d44b14483d2b628ddffa48c4f768c83b3bf9c11b86c10c81c84deac1d7a2f4`。製品登録なし、サービス 1060、ファイル 3。イメージ内のページに対する VirtualProtect は当時、割り当て範囲外として一律に 487 を返していた。

### データページの保護を実装した後の結果

2026-12-29。x64 版で同じ MSI と同じ手順 337 の個別許可を使い、外部通信なしで再実行した。Linux x86-64 の本体 SHA-256 は `dd743a919b8f1fab3f7f574abb88fcd30da559aad3afcb2ae48804ff290e1fa2`。以前の VirtualProtect/487 の停止点を通過した。次は `process lock limit 0x40` で停止、終了値 255。手順 337 の成功は未確認。状態の発行なし、製品登録なし、サービス 1060、ファイル 3。

### プロセス内のロックを 512 個まで実装した後の結果

2026-12-29。同じ x64 版の手順 337 限定、Linux x86-64 の本体 SHA-256 は `aca2357aa6ff146c210277cb125434d9af5b163ee263fac5e6c01ceff89c01b7`。自作プログラムで 128 MiB のサービス導入時の隔離を再検証し、同じ独立の原本で実行。ロック上限の停止は解消したが、次は `UnhandledExceptionFilter requires error reporting UI`、例外コード 0xc0000409、終了 255。原因の特定には追加の照合が必要。保存済み状態は不変。製品 0、サービス 1060、ファイル 3。

### 例外の理由を記録する

2026-12-29。自作 PE と隔離の検査を通した Linux x86-64 の SHA-256 `9cb2a19cbaffbf9ac4f107cf743040ced9d3f21b3abdf21c4f743079d9769d68`、同じ手順 337 限定で再実行。即時終了 0xc0000409、理由 2（FAST_FAIL_STACK_COOKIE_CHECK_FAILURE）、直前の Win32 エラーは GetStringTypeW の 50。サービスの切断で導入失敗、終了値 255。製品登録なし、サービス 1060、ファイル 3。原因を推測で決めず、スタック保護を維持して公開 ABI と独自の試験で検証する。

### x64 のスタック保護初期化後

2026-12-29。Linux x86-64 の閉じた導入セッション。毎回自作の隔離試験と署名、別原本、全ハッシュの確認後、1.106.6 の手順 337 だけを許可した。保護の検査を維持し、ゲスト初期値の表現を Windows Server 2025 の観測に合わせた本体 `b4c54e692c53004066037887243cf80bd58cf8827143f74674029f23c6106ebe` で、即時終了は発生せず、次の未実装命令 0xc2 で停止。CT_CTYPE1 の対応を加えた `58c426e34b4a4dbb8a23dc507f326eefda34789207806086b7496898e1aa9ed0` も同じ。両方とも終了 255、保存済み状態の先頭 256 KiB はハッシュ不変。製品 0、サービス 1060、ファイル 3。DLL のアクション完了は未確認。

### x64 版が手順 337 を通過

2026-12-29。Linux x86-64、同じ 1.106.6 の AMD64 版をオフラインで導入試験。署名と別配布版との照合を済ませた手順 337 だけを許可した。RET 16 の自作再現、異常終了、ページ保護、インストーラーの DLL、隔離、4 セッションの同時試験を通過した本体 `9cec9f81b88354dd6bf9ee6821b84849b7c10d6bc9f1d25c85718051de2620f6` を使用した。

手順 337 が初めて完了した。29 件完了、36 件スキップし、次の CheckServiceDependencies、順序 599、型 257 で `dll-key-not-approved`。TSCA に対する独立した原本の指定がないため呼び出さず、MsiInstallProduct は 50、試験側の終了 1。発行済み状態に変更なし。製品数 0、サービス 1060、ファイル 3。1.106.5 の TSCA は異なるので使用しない。

### 1.106.6 の別の配布形態を照合する

2026-12-29。[公式の安定版一覧](https://pkgs.tailscale.com/stable/#windows) は全 MSI を含むオフライン版を案内している。別に提供される [全体の SHA-256](https://pkgs.tailscale.com/stable/tailscale-setup-full-1.106.6.exe.sha256) は `ab034eff1f5b85f0d0ef884de7e9607178533e5d850207e77e2b4dbedfceb987`、長さ 362899640。比較用 Windows PowerShell 7 では `./tests/installer-signature.ps1 -FetchPublicMedia -CompareBundle`。CI では master の指定コミット（`[full-bundle]`）で Windows Server 2025 を使う。作業領域の一時ファイルをロックし、長さと全体のハッシュ、Windows の署名判定、署名の種類、発行元と MSI で観測した証明書の一致、時刻証明の有無を照合し削除する。実行も再配布もしない。この検査は MSI や DLL の同一性や実行許可を与えない。

### ARM64 の署名判定と最初の導入試験

[15e5d1c3 の Windows 11 ARM64 25H2、26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52454691251/job/162268916722) で 1.106.6、1.106.5 とも MSI の Authenticode は Valid。Wix4UtilCA_A64 の 419096 バイトの SHA-256 が一致。両者でオンラインの発行者と時刻認証局のチェーン、ファイルでの署名判定は Valid。比較環境で実行していない。

2026-12-29、同じ Linux x86-64 で手順 337 だけを許可し ARM64 版を初めて試験した。本体は上記 x64 版と同じ `9cec9f81b88354dd6bf9ee6821b84849b7c10d6bc9f1d25c85718051de2620f6`。再現は x64 の導入コマンドでスコープを `isolated/arm64`、媒体と独立の原本を ARM64 用、キーを Wix4UtilCA_A64、申請側とサービス側を両方 aarch64.exe とする。実行は MRS CurrentEL で停止、終了 255。発行済み状態不変、製品 0、サービス 1060、ファイル 3。

### 一括版の照合と 2 本の DLL を指定した実行

2026-12-29。[a71889ca の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52464413872/job/162300808373) で一括版 1.106.6 の Authenticode は Valid、Tailscale Inc.、上記の証明書ピンと一致、時刻証明あり。一括版は実行しない。[個々の MSI と DLL の Windows 検査](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52454691251/job/162268917160) と併用した。TSCA は現在版のファイルで署名が Valid、同じ発行者で時刻証明あり。前版の異なるバイト列は使わない。

Linux x86-64 で、ワークスペース内に個別に取得・検証した原本（各 0400、単一リンク）を用いた。`full` は一括版、`msi` は単体 amd64 MSI、`old` は 1.106.5 の単体 amd64 MSI を指す。作業先は非公開とし、各コマンドの成功を確認して一時ファイルを削除する。自作データの試験は `tests/installer-pin && tests/archive-input && tests/bundle-record`。下記は読み取りのみ。

```bash
set -euo pipefail
source tools/workspace-env
umask 077
tools/record-source
tools/cabinet-source
bundle_hash=ab034eff1f5b85f0d0ef884de7e9607178533e5d850207e77e2b4dbedfceb987
amd64_hash=9b7bef47bc3b6eb717118fc591413321eb0737c59b801c5347ec71dd25cab38b
arm64_hash=a1eee062b29e7cb4464e212d29aa7f2c7dad526ba2ac710d1d8070515e0b0e99
record_hash=50a53c0406dab879b41acb99a008ca6269201f16688cadd328814dec2935cc2e
reader=build/cabinet-source-$(uname -m)
"$reader" "$bundle_hash" 1106192 361782697 1 171610112 "$amd64_hash" <"$full" | cat
"$reader" "$bundle_hash" 1106192 361782697 2 178188288 "$arm64_hash" <"$full" | cat
tools/compare-bundle-record "$full" "$bundle_hash" 1106192 361782697 1 "$msi" "$amd64_hash" TSCA 3300856 "$record_hash"
```

両 MSI のハッシュが一致。x64 では MSI 全バイト、さらに TSCA の全バイトの一致を確認。再現時も署名検査と隔離試験の後、私有の新規作業ディレクトリで `"$reader" "$bundle_hash" 1106192 361782697 1 171610112 "$amd64_hash" --copy <"$full" | dd bs=1M of=inner.msi conv=excl status=none`、`chmod 0400 inner.msi`、`cmp inner.msi "$msi"`、`build/record-source-$(uname -m) TSCA 3300856 "$amd64_hash" "$record_hash" <inner.msi | cat >Product.dll`。0400 に設定してサイズ・ハッシュを再確認する。上の x64 手順 337 の導入コマンドに `--msi-action TSCA --peer-dll "$dir/Product.dll"` を `--install-service` の前で追加。Utility.dll は従来通り `old` から取得する。

0306eae6 の Linux x86-64 本体 SHA-256 `188b1c8cdd95b12618a5f7b5724267385c7a422212e3d96c60dc448e3d82b6a3`、自作の 2 本の DLL、4 セッションと 128 MiB のサービス導入隔離を通して試行。手順 599 のキー未承認の停止は解消。外部通信を遮断した導入は未処理のゲスト例外 0xc0000005、終了 255。手順 599 の成功は未確認。発行済み状態は不変、製品 0、サービス 1060、ファイル 3。Tailscale 起動、ログイン、RDP は未到達。

2026-12-29。x64 の 2 本の DLL を指定した同条件、Linux x86-64 本体 SHA-256 `970c271ba2cdc6e58630f148728a7de51dc63e6c953c00261499174eae0bb1a4` で再試行した。DLL 初期化中、ゲスト先頭ページの読み取りで未処理のアクセス違反 0xc0000005。直近の Win32 エラーは CreateThread の 50。因果関係は未確定。終了 255、発行済み状態不変、製品 0、サービス 1060、ファイル 3。次は DLL 初期化とスレッド開始の直列化を自作の試験に分離する。

2026-12-29。同一の x64 版 MSI、2 本の個別許可、既存の隔離、外部通信なしで、スタック管理変更後の導入を比較した。最初の本体 `45b6d2f3748996249737fadad325cb7efa92d68212a3e8d5f28708ea7996c108` では CreateThread の直近エラーが 50 から 8 になった。次に予約領域とコミットを分離した `0275a738a36576e2b4d61d60b86864b602e31ac95fa69c6359772e9a959fe19f` で再実行すると拡張スタックの割当枠が不足した（`limit=stack-pool`）。スレッド数の上限とは区別している。どちらもその後の先頭ページ読み取りで 0xc0000005、終了 255、状態不変、製品 0、サービス 1060、ファイル 3。次は 32 MiB の上限内でサービス用メモリの配分を見直す。

2026-12-29。Linux x86-64 本体 SHA-256 `8698455b833084f4fc07207bc29f13fb4e5f918423780f340ef07a95feb74cc9`、従来の個別許可 2 本。画面なしの MSI アクションで追加スタックを GUI より先に確保しても CreateThread の 8、stack-pool とゲストアクセス違反 0xc0000005 が残る。終了 255、状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29、Linux x86-64 本体 `84bee86cef8d646391274992203a1f45e44aa15c65e1341925a1e4421c4408d3`。ARM64 の 337 のみを個別許可し、既存の隔離を再検証後に実行。MRS CurrentEL の停止を解消、次は共有データページの +0x296 の読み取りで未処理の 0xc0000005。直前の Win32 エラーは LoadLibraryExW の 126。終了 255、状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29。1.106.6 amd64、Linux x86-64 本体 `09909749c8e6507772962703878117ac8b5fa1ddad3db415b6a670b3313140b4`。従来の独立照合した 2 本の DLL で試行。新しいスレッドでの初期化に進み、ゲストが `bcryptprimitives.dll not found` を報告して終了 255。公開した状態は不変、製品 0 件、サービス 1060、ファイル 3。ネットワーク登録と RDP は未到達。

2026-12-29。Linux x86-64 本体 `20438bf975fbdaac572aeb6ebde743984fb49d00c4c99bd25ed34b56e03cf6bb` で 1.106.6 arm64 の 337 番のみ許可。共有ページの 34 番を読み取る位置を通過。未対応 A64 ロード種別 `0xf9800021` で終了 255。公開状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64 本体 `4db902ab5e63ba33917d31b31431fac20bdcfae792c50f8f80f3ce3cfa10c8b4`、1.106.6 amd64、承認した同じ 2 本。bcryptprimitives.dll 不在の報告は消えた。次の停止はゲストの先頭ページ実行拒否による未処理例外 0xc0000005。終了 255、公開状態は不変。製品 0 件、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64 本体 `e56390de8fb5319ec8559a591a4008446216d766c5c4ea0b92321a83dfdb8f79`。1.106.6 arm64 の単独承認で 337 を通過。599 の CheckServiceDependencies で `status=50 done=29 skipped=36 reason=dll-key-not-approved`。終了 1、公開状態不変、製品 0 件、サービス 1060、ファイル 3。別途検査した 599 の TSCA は PE32 x86 なので ARM64 プロセスでは承認していない。32 ビット実行と別プロセスの MSI 相互運用を要する。

2026-12-29。Linux x86-64 本体 `527b0b086fe013e134210156d3010ba70f5bd0ca4c25a0ca49b0a2e4bb7808d3` で 1.106.6 amd64 を同じ DLL 2 本の個別承認で試行。未処理の先頭ページ実行拒否、直前のシステム関数の解決失敗は `ntdll.dll!other`。原因は未確定。終了 255、公開状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29。1.106.6 amd64、独立照合した DLL 2 本。Linux x86-64 本体 `7b3462344a29689ad08e42cd3102ce12d4e8819056fa71a55720ff9d43e9b7f0`。未処理の先頭ページ実行拒否。最初の未解決名は ntdll.dll!NtCreateWaitCompletionPacket、直近は ntdll.dll!RtlGetCurrentPeb。Win32 エラーは GetProcAddress の 127。終了 255、公開状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29。[Tailscale 公式、v1.106 以降](https://tailscale.com/docs/install/windows/msi) の `TS_WINUI=0` は Windows App SDK と Windowed UI を除外する指定。ほかの依存関係の免除ではない。サービス用の導入試験で使う場合、従来の 2 本の個別承認手順の末尾を `--msi-property TS_WINUI=0 --args TS_WINUI=0 --install-service tests/msioption/x86_64.exe guest/option/x86_64.exe` にする。両ディレクトリの SHA256SUMS と `tests/install-option` の結果を事前に確認した。

Linux x86-64 本体 `dabc74366df679a6506a47d27ca1ccb257452af42a554d94b2c2915e33195fc2`、1.106.6 amd64 で実行。従来と同じ 2 件の未解決名と GetProcAddress/127 で先頭ページ実行違反。終了 255、公開状態不変、製品 0、サービス 1060、ファイル 3。プロパティ設定だけでは導入完了には至らない。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `697cc4aa0bffa2dc4e353af79d0d968dd90d470b324e48a73f1561064c4b767a`。RtlGetCurrentPeb 対応後、直前の実行拒否の代わりに `invalid exception resume stack or alignment` が発生。復帰時にスタックポインター 0 を拒否した。終了 255、公開状態不変、製品 0、サービス 1060、ファイル 3。ホストの検査条件は維持した。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `8f0340b50ec30eb7ce18bf517d7b4154f17d99856e014234c1e727502734e4a4`。復帰拒否に先立つ元の原因は `shared-user-data+0x8` の読取拒否。Windows 11 の公開仕様では InterruptTime の位置。終了 255、公開状態不変、製品 0、サービス 1060、ファイル 3。次の検証対象をセッション内の時計とした。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `4fddf358e724b68b419e09156de3898acf17f52daf29e863088897578e90f40a`。4 セッションと DLL の事前試験を通過。同じ媒体で共有時刻の拒否を通過し、製品側が `failed to reserve page summary memory` を報告。終了 255。公開状態不変、製品 0 件、サービス 1060、ファイル 3。次は実メモリ上限と独立したゲストの仮想アドレス予約を検証する。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `2e9e178cdc5f6d3ff083fb3fd5d276bc40c26408a51c853acc458eff3e29f835`。大きな予約に対応後、製品が `out of memory allocating heap arena map` を報告し、以降エラーの出力で IPC 予算も消費。終了 255、公開状態不変、製品 0 件、サービス 1060、ファイル 3。仮想コミットと初回利用時の実ページ割当を分ける試験が次の課題。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `b5c06549c01b54759bcbcd76978e6048e0daee9e5121cf8ab2c9f5bffa6ad2c8`。4 セッションと DLL 試験の合格後、同じ媒体で再試験。直前のヒープ確保エラーは出ず、`IPC request budget exhausted` の操作 7（WaitBatch）で終了 255。公開状態不変、製品 0 件、サービス 1060、ファイル 3。ブローカーの上限を維持したまま待機通知の通信量を減らす。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、本体 `81c1116e84ae29c87daa4ad8edf663feafcb1bc056b9cf8d8240c9151c2a3cb9`。同一の上限で WaitBatch の予算エラーは出ず、次に `unsupported x64 SIMD prefix 0xf2` で停止。終了 255、公開状態不変、製品 0 件、サービス 1060、ファイル 3。公開 ISA 仕様に沿った自作試験で対象となる命令の組を検証する。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `9f71555e5b458f60ced18d2cf27530cf9c3d278357504d7b96025ad9791970ed`。公開先修正、NT 時計と SSE2 の試験後、F2 で停止した段階を通過。製品側が `duplicatehandle failed; errno=6` を報告。使用した命令の特定や入力引数の追跡は行わず、次は自作 PE で現在のスレッドの疑似ハンドルの複製を検証する。終了 255、公開状態不変、製品 0 件、サービス 1060、ファイル 3。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `6ad677edf4798bc1f4d67579f813c1e2306007b56d6a00073c061207d904e5c9`。直接システムコール拒否、70 項目、4 セッションでのサービスと隔離、DLL のスレッド試験を経て再試行。ハンドル複製後に進み、次は `NtCreateWaitCompletionPacket` で `3221225659`（STATUS_NOT_SUPPORTED）。終了 255、公開状態不変、製品 0 件、サービス 1060、ファイル 3。次は無名の待機完了オブジェクトのアクセス指定を自作 PE で比較する。

2026-12-29。1.106.6 amd64、`TS_WINUI=0`、Linux x86-64 本体 `973c39c18e1f9488b9c00b16d859a52c8fd493beda9521daced815d6d6ca842e` とアドレス待機追加後の `b7c8a3b873ae7242664b72046e031a715f525505046ad285ec1b13cd34be144e`。各本体で再度、直接システムコール拒否、70 項目、4 セッションのサービス隔離、DLL 試験の成功後にオフラインで試行した。通知作成の失敗は出ず、製品が 4 スレッド作成済みで次の作成に失敗したと報告（Win32 エラー 8）。両方とも終了 255、公開状態不変、製品 0 件、サービス 1060、ファイル 3。次は自作 DLL でサービス内のスレッド数とスタック割当を切り分ける。

2026-12-29。1.106.6 amd64、同じ許可済みの MSI、アクション 2 件と `TS_WINUI=0`、Linux x86-64 本体 SHA-256 `015c8b6274e21acf40169442c22385184d55df7f2d0319e0c8542aace54680b0`。既存の隔離試験のほか `tests/installer-only`、`tests/install-tenants --installer-128` の合格後に各構成を新規のスコープ付き状態で比較した。

- 通常の `guest/option` はスレッド作成でエラー 8。製品由来の原因を断定する追加の資源分類は得られなかった。
- 専用の `--installer-only` と `guest/installer` ではその失敗が出ず、次にブローカーの `WaitBatch` の通信予算に達した。
- いずれも終了 255、公開状態不変。製品登録 0、サービス 1060、ファイル 3。導入と接続は未達。専用モードではネットワークサービス 4 件は停止したままで、サービスを必要とする処理は未解決。権限を増やさず、待機先と期限の通信量を減らす。

この専用構成は既存の二重照合と個別許可の手順に `--installer-only` を追加し、末尾を `--msi-property TS_WINUI=0 --args TS_WINUI=0 --install-service tests/msioption/x86_64.exe guest/installer/x86_64.exe` とする。自作の媒体だけで再現できる部分は `tools/host`、`tests/installer-only`、`tests/install-tenants --installer-128` を順に実行する。

2026-12-29。1.106.6 amd64、専用 `--installer-only`、`TS_WINUI=0`、Linux x86-64 本体 `231807e49ea3010898a765676de3fcdcfd91daaf7010e29082c06bc90c55ca9b`。通常と専用の両方で 4 セッション隔離、直接システムコール拒否、70 項目と自作 DLL のスレッド試験後にオフライン試行。WaitBatch の予算エラーは出ず、次はインタープリターの未対応 x64 命令番号 `0x1a4`。終了 255、公開状態不変。製品 0 件、サービス 1060、ファイル 3。次は公開命令仕様と自作の入力でダブルシフトを確認する。

2026-12-29。x86-64 本体 `bdcc37edc00f753732a5cb1adf42c9d4d63850f4c1fc1fbdd7c84586dbbe9764`。自作 DLL、直接システムコール拒否、隔離試験を再実施後、1.106.6 amd64、専用 `--installer-only`、`TS_WINUI=0`。ダブルシフト追加後の終了理由は 1 回目が命令数上限、再試行がゲストからの `OutputDebugStringW` 未解決報告。同じ PE と条件でも停止理由に差がある。再試行は終了 255、公開状態の変更なし、登録 0、サービス 1060、ファイル 3。制限値を維持し、公開 API の差を自作 PE で検証する。

2026-12-29。デバッグ出力対応後の本体 `8d8bfebc369fe5f10e99023287734bf5779921ea7bbe4ca9d94bd7a15a0dc0fd`、1.106.6 amd64 の専用構成。自作 PE による直接システムコール拒否、DLL、4 セッションの検証後に試行。命令数上限で終了 255、公開状態の変更なし、登録 0、サービス 1060、ファイル 3。

2026-12-29。待機通知の権限対応後、本体 `1d596c22333e363db9110726f49d3149f2f78cf4e20da197805151ec7c1b35c8`、同じ専用構成で 1.106.6 amd64。命令上限で終了 255。公開状態の変更なし、登録 0、サービス 1060、ファイル 3。

2026-12-29。本体 `4db159c5443e1860e539026002415c57b6740e1cdbe69b0b78e7952a8702e8e2`、専用構成で 1.106.6 amd64。1 回の既定命令枠の上限で終了 255。公開状態の変更なし、登録 0、サービス 1060、ファイル 3。

2026-12-29。自作 `tests/installer-slices`、`tests/install-tenants --sliced-128` を含む 3 構成の 4 セッション隔離、直接システムコール拒否、DLL 試験後、1.106.6 amd64 に対し同じ専用構成に `--install-slices 8` を明示。Linux x86-64 本体 `e4ed61d3e47556e9060efbdb8a8a83e80e4e9bf0ceb63e12fc097c97ee7190d2`。仲介がワーカーのシグナル 9 による終了を検出して 255。CPU 上限と整合するが、シグナルだけでは原因を断定できない。公開状態の変更なし、登録 0、サービス 1060、ファイル 3。

2026-12-29。PE 探索短縮後の本体 `688b65dfbd1fc6dfc435dd2b2509af62389a04a754dbdebdd44216a42c870025`。1.106.6 amd64、専用 8 枠、同じ事前試験とインストール手順。シグナル 9、終了 255。公開状態の変更なし、登録 0、サービス 1060、ファイル 3。

2026-12-29。空照会の省略後の本体 `969e1b0fac604f08f71bf59693c60834b334dedb57b768d26e94c9d2b396474d`、1.106.6 amd64、専用 8 枠。事前に直接システムコール拒否、3 構成の 4 セッション隔離と自作 DLL 群を再検証。今回はアクション呼び出しから復帰し、生存スレッドを検出して解放前に停止。終了 255、公開状態の変更なし、登録 0、サービス 1060、ファイル 3。アクションの成功や後続の実行は確認できない。

2026-12-29。Linux x86-64、1.106.6 amd64、専用 8 枠、`--install-usage`、本体 `941bd620bf1d4161c14d99383f23fc610d3efe1e297c4b52861051b27a32b5fa`。再度、生存スレッド検出で解放前に停止。隔離開始からインストーラー回収まで 1,304,160,149 ns、当該子のユーザー CPU 740,000 µs、システム CPU 80,000 µs、最大 RSS 26,056 KiB、許可済み 2 枠、終了 255。公開状態の変更なし、登録 0、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64、1.106.6 amd64、専用 8 枠、`--install-usage --retain-msi-dlls`、本体 `5e23ef30fdfcd1d31f0be399c2cd83f652aa683634afb9c4eca6116f74c7abfc`。事前に自作 DLL 保持・解放、4 構成の 4 セッション隔離、直接システムコール拒否を再検証。アクションから復帰しインストーラー終了時まで保持。`CheckServiceDependencies` (599、Type 257) で失敗。MSI の汎用エラー 1603、クライアント終了 1。個別の失敗理由は未確定。隔離開始からインストーラー回収まで 1,256,780,166 ns、当該子のユーザー CPU 840,000 µs、システム CPU 70,000 µs、最大 RSS 25,548 KiB、許可済み 2 枠、子の終了 0。公開状態の変更なし、登録 0、サービス 1060、ファイル 3。Tailscale の起動、認証、RDP 到達は未確認。

2026-12-29。前項と同じ 1.106.6 amd64 専用構成、Linux x86-64 本体 `3f4133dda48d28fddbdacc5801977f6aca690c0a119effe3bdd01cf8c3294630`。`CheckServiceDependencies` で 1603、クライアント終了 1。仲介側の照会拒否分類は `manager-access`。インストーラー回収まで 1,556,253,555 ns、当該子のユーザー CPU 840,000 µs、システム CPU 80,000 µs、最大 RSS 26,192 KiB、2 枠、子の終了 0。登録 0、サービス 1060、ファイル 3、公開状態不変。[Tailscale の 2026-02-18 検証済み手順](https://tailscale.com/docs/reference/troubleshooting/windows/windows-install-error) が挙げる Dnscache、iphlpsvc、netprofm、WinHttpAutoProxySvc は専用構成で停止中。権限と実際の稼働状態を分けて検証する。

2026-12-29。Linux x86-64、本体 `89a59d2f102def880f197dd35534c0876da069af73d51ee72b72b989c738d232`。1.106.6 amd64 に対し、前項の専用 8 枠の指定から `--installer-only` を外し、末尾を `--install-with-peers tests/msioption/x86_64.exe guest/installer/x86_64.exe guest/network/x86_64.exe` とした。外部ネットワーク遮断。4 サービスの受付開始後も `CheckServiceDependencies` で 1603、`manager-access`、終了 1。隔離開始からインストーラー回収まで 1,407,592,424 ns、当該子のユーザー CPU 770,000 µs、システム CPU 70,000 µs、最大 RSS 26,728 KiB、2 枠、子の終了 0。ネットワーク担当は 1,400,719,975 ns、ユーザー CPU 10,000 µs、システム CPU 0 µs、最大 RSS 12,812 KiB、終了 0。登録 0、サービス 1060、ファイル 3、公開状態不変。各プロセスの最大 RSS はセッション全体のピークを表さない。

2026-12-29。Linux x86-64、本体 `33671e61c7cb0fd6b0d9c8ae350ad3c4045fd7fe2d7ca0edf7f9fcb8b48568c6`、1.106.6 amd64。分離サービス構成に `--install-catalog` を追加。`CheckServiceDependencies` は引き続き 1603、`manager-access`、クライアント終了 1。隔離開始からインストーラー回収まで 1,328,961,970 ns、当該子のユーザー CPU 830,000 µs、システム CPU 70,000 µs、最大 RSS 26,144 KiB、2 枠、子の終了 0。登録 0、サービス 1060、ファイル 3、公開状態不変。個別権限の試験だけでは網羅できない汎用権限の対応へ進む。

2026-12-29。汎用権限対応後、外部通信を遮断した Linux x86-64、1.106.6 amd64、前項と同じ 3 プロセスの構成。本体 `c75da3d91eb322c2784a85dd045bc7acc5760f54609750628f556ac5d0b7e93d`。Direct syscall と svc 拒否、両 ABI、6 構成の 4 セッション隔離を確認してから実行。2 回とも `CheckServiceDependencies` で 1603、標準出力 `MsiInstallProduct=1603`、クライアント終了 1 の後で本体がシグナル 9、シェルの終了値 137。原因は未確定。インストーラーの計測行と照会結果は回収できず。各回とも外部からの状態照会で登録 0、サービス 1060、ファイル 3、公開状態不変。

2026-12-29。Linux x86-64、1.106.6 amd64、同じカタログ構成、6 構成の隔離と直接 syscall・svc の拒否を再確認。本体 `eb4e7f2e8fcbf11afb683643e214449132d5b505cf89d95d973501b0a27ace07` で `CheckServiceDependencies` は 1603、終了 1。全子プロセスの回収に成功し、管理権限拒否の診断はなかった。互換層内で処理した API の未対応や他の失敗の可能性は残る。インストーラー回収まで 2,173,115,111 ns、当該子のユーザー CPU 930,000 µs、システム CPU 50,000 µs、最大 RSS 26,688 KiB、2 枠、子の終了 0。登録 0、サービス 1060、ファイル 3、公開状態不変。後続の ValidateProductID は自作試験のみ。

2026-12-29。Linux x86-64、1.106.6 amd64、同じカタログ構成、本体 `0dd2cf065f31ca96294317fa09af6a048f5f99902e3fe57c43a2876bbb270548`。隔離試験後のオフライン実行は終了 137。出力と計測行は空で、処理段階と停止原因は未確定。状態は不変で登録 0、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64、1.106.6 amd64、本体 `236a02885800b1002a980db7aa6222db5f2d97e20e686ab0021022ff7a46f23a`、同じオフラインカタログ構成。インストーラーは回収まで 1,366,755,143 ns、ユーザー CPU 900,000 µs、システム CPU 100,000 µs、最大 RSS 25,960 KiB、2 枠でシグナル 9。合計は CPU 上限 1 秒に達した。親終了 255、状態不変、登録 0、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64、本体 `bc581d21ee78f0d24ee614d195e1b5ccde7ef7481b46e7961b8a611cc7ef90da`、1.106.6 amd64、同じオフライン構成。599 番の DLL 呼び出しが完了し、600 番 `LaunchConditions` で 1603、完了 30、条件不成立 36。仲介側で拒否と停止中のサービスの検出なし。インストーラーは回収まで 1,146,425,434 ns、ユーザー CPU 650,000 µs、システム CPU 70,000 µs、最大 RSS 25,964 KiB、2 枠で終了 0。クライアント終了 1、製品登録 0、サービス 1060、ファイル 3、状態不変。599 番がプロパティに残した判定の内容はこの結果だけからは分からない。

2026-12-29。Linux x86-64、1.106.6 amd64、本体 `c1f94854586b88354eb89e9d8cea02b6cd6939270eb6e1cd55eb47af1499cc19`。前項と同じ構成で再試行すると計測行が出る前に終了 137。状態不変、登録 0、サービス 1060、ファイル 3。前項で到達した位置まで常に進む保証はない。

### パッケージ割り当て後の実行

2026-12-29。Linux x86-64、1.106.6 amd64。照合済みの私有 MSI に対して自作の `tests/msilaunch` と `tests/msicode` をそれぞれ両 ISA で実行し、宣言された前提条件 6 行とパッケージ識別子を相互照合した。どちらのプログラムも製品の処理を呼ばない。前者は条件に含まれる引用文字列を伏せる。割り当てに使う識別子は、承認済みの版の記録と比較してから指定する。

本体 `1549ae2eb731c5b33ac68bbd5b5cc197ea08c2799d50e4038bf8f68986ff9009`。自作の割り当て試験、6 構成の隔離、直接 syscall・svc 拒否を確認した後、前項の専用カタログ構成に `--assign-msi '{FD4E711C-6964-4BAC-B270-52FA016A1524}'` を指定した。オフラインで依存関係、LaunchConditions、CostInitialize 手前の処理を通過し、`stage=table-set` で未対応 50、クライアント終了 1。要求を処理したインストーラーは回収まで 1,254,110,041 ns、ユーザー CPU 790,000 µs、システム CPU 50,000 µs、最大 RSS 26,220 KiB、2 枠で終了 0。状態不変、登録 0、サービス 1060、ファイル 3。ログイン・RDP 到達は未確認。

2026-12-29。Linux x86-64 で本体 `b656fd9be8bae4e9bb57961da8779081cb953601e6c5d1626a0fb7d4d2281089` と `--msi-media "$file" --args private tests/msitablelist/$cpu.exe`。1.106.6 amd64 の読み取りだけを行った。両 ISA の自作 PE で 43 表の一覧が一致。ファイルとサービスに加え、レジストリ、環境変数、ショートカット、アクセス制御、他のシーケンスなどがある。表の存在だけから有効な処理や実行順は決めない。

2026-12-29。上記と同じ x86-64、専用カタログ、割り当て、1.106.6 amd64、外部通信禁止。実行ファイル SHA-256 `f4b725f09973a2f5a066ab78352675c1ff46c0d1d017251c73457782c5176611`。自作 MSI と隔離 6 構成、直接 syscall・svc 拒否を再確認してから実行した。原価計算を 3 行とも完了し、1001 の SetClientGUI で型 51 未対応 50、クライアント終了 1。インストーラーは回収まで 1,271,342,550 ns、ユーザー CPU 720,000 µs、システム CPU 30,000 µs、最大 RSS 25,148 KiB、2 枠、終了 0。公開状態は不変。製品 0 件、サービス 1060、ファイル 3。未導入。

2026-12-29。Linux x86-64、同じ 1.106.6 amd64、専用カタログと割り当て。実行ファイル SHA-256 `9f3d0c643c437fc5ee8a68b708d98d6e35527054c3c7e5ffe664a9f9aeff920d`。自作の両 ISA パス試験と 6 構成の隔離後、オフラインで SetClientGUI と InstallValidate 手前までの条件処理を通過。`stage=table-set` で 50、クライアント終了 1。インストーラーは回収まで 1,272,182,326 ns、ユーザー CPU 830,000 µs、システム CPU 50,000 µs、最大 RSS 25,892 KiB、2 枠、終了 0。登録 0、サービス 1060、ファイル 3。公開状態不変。トランザクション以降は未検証。

2026-12-29。外部通信を遮断した Linux x86-64 上で、検証済みの 1.106.6 amd64 媒体を自作の両 ISA の `tests/msiactionform` で読み取り専用照会。宣言の分類は両者一致。SetClientGUI は型 51 のファイル参照。後続には型 35 と即時・遅延実行の異なる DLL 操作が定義されている。操作の宣言だけでは適用条件が成立するかは確定しない。

2026-12-29。x86-64 上の同一私有 1.106.6 amd64、専用カタログ、同じ割り当て。実行ファイル SHA-256 `19ae53e99e7fc8459797d971c463f642ea928861f6d305e841ef46798dc02600`。隔離 6 構成、直接 syscall・svc 拒否、両 ISA の実行順序を検証後にオフラインで実行。事前検査は InstallValidate と InstallInitialize の条件を通過し、更新・削除時の 1501–1503 は条件不成立。1600 の [ProcessComponents](https://learn.microsoft.com/en-us/windows/win32/msi/processcomponents-action) が未対応で 50。クライアント終了 1。インストーラーは回収まで 1,165,406,958 ns、ユーザー CPU 650,000 µs、システム CPU 130,000 µs、最大 RSS 24,944 KiB、2 枠、終了 0。公開状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64 の b658c196 相当、1.106.6 amd64。`--query-msi-media "$file" --args +TS_WINUI=0 tests/msirowplan/x86_64.exe` と ARM64 PE で AppSearch 後の原価計算と照会のみ。ファイル 4/8、RemoveRegistry 0/4、RemoveFile 6/20（うち導入時対象 2）、CreateFolder 4/6、Shortcut 2/2、Registry 9/35、Environment 1/3 の行が選択コンポーネントに対応した。MsiLockPermissionsEx 3 行、MsiFileHash 1 行。AppSearch なしでは 8 ファイルが選択される差があり、比較時は初期化順も記録する。条件を通過した実インストールやファイルの保存は未確認。

### 2026-12-29 部品・フォルダーとファイルの選択

Linux x86-64 で 1.106.6 amd64 を外部通信禁止、同じ割り当て、専用カタログ、`TS_WINUI=0` で再試験。初回の開発版 `f92017015cc9b0794f482b65db9c8c087f3bdeafc549bc68a34690036ad0c845` は 128 MiB、並行試験中に 137、診断なし。原因未確定。先頭の公開状態と照会結果に変更なし。

原本と選択ファイルの合計が 128 MiB を超えるため、`--package-mib 256` を自作 MSI の両 ISA で検証して採用した。従来の合算容量不足時の 1603 を戻した本体 `af935cde32d81dab8c382fd5784515737ee5a223992ef93bf4720ab14fc48f1b` で、隔離 6 構成、直接 syscall・svc 拒否、割り当て、実行順序、登録、選択、キャッシュの回帰を確認後、単独で再試験。CPU、メモリ空間、IPC の制限は維持した。事前検査で 1600 ProcessComponents を通過し、4500 [CreateShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/createshortcuts-action) で未対応 50（処理 14、条件不成立 7）。ファイル展開やサービスの確定前。クライアントは `MsiInstallProduct=50` を出力して終了 1。インストーラーは回収まで 1,259,575,682 ns、ユーザー CPU 640,000 µs、システム CPU 80,000 µs、最大 RSS 25,108 KiB、2 枠、終了 0。公開状態不変、製品 0、サービス 1060、ファイル 3。端末登録と RDP はまだ利用できない。

2026-12-29。読み取り専用の `tests/msirowplan` を拡張し、検証済みの 1.106.6 amd64 に両 ISA の照会 PE を使用。`--query-msi-media "$file" --args +TS_WINUI=0` で 2 件の Shortcut はどちらも 11 文字の式を持ち、CostFinalize 直後には展開結果が空。引数ありは 1 件、両方に作業フォルダーと 139,692 バイトのアイコン参照がある。インストール中に後続のプロパティ設定を適用してから解決する必要がある。サイズだけを照会し、私有素材の抽出と配布はしていない。

2026-12-29。Linux x86-64、同一の専用カタログと割り当て、`--package-mib 256`、公式 1.106.6 amd64、`TS_WINUI=0`。本体 SHA-256 `379ced125f587ea0496f9d75124ddea07b98bb55925dfc98d85086c500b67088`。両 ISA の自作ショートカット、原本キャッシュ、隔離 6 構成、直接 syscall・svc 拒否を再確認後、並行試験終了後に外部通信を遮断して実行。4500 の計画作成を通過し、5000 [WriteRegistryValues](https://learn.microsoft.com/en-us/windows/win32/msi/writeregistryvalues-action) が未対応で 50（処理 15、条件不成立 7）。クライアントは `MsiInstallProduct=50`、終了 1。インストーラーは回収まで 1,189,604,843 ns、ユーザー CPU 680,000 µs、システム CPU 60,000 µs、最大 RSS 24,860 KiB、2 枠、終了 0。公開状態不変、製品 0、サービス 1060、ファイル 3。ショートカットやアイコンも保存前。

2026-12-29。公式 1.106.6 amd64、Linux x86-64、ネットワーク遮断、前回と同じカタログ、割り当て、256 MiB、`TS_WINUI=0`。本体 SHA-256 `ee41c8299b2f56da3ece6a6fc78a7601bde534c85d5f8237b0f02afed278d5bb`。両 ISA の自作レジストリ導入と読み戻し、6 構成の隔離、直接 syscall・svc 拒否を通した。5000 の書き込み計画を作成し、5001 SetProcessMitigations（3170）が未対応で 50、処理 16、条件不成立 7。クライアントは `MsiInstallProduct=50`、終了 1。インストーラーは回収まで 1,135,118,704 ns、ユーザー CPU 740,000 µs、システム CPU 30,000 µs、最大 RSS 26,216 KiB、2 枠、終了 0。公開状態不変、製品 0、サービス 1060、ファイル 3。レジストリを含め未確定、外部接続なし。

2026-12-29。Linux x86-64、自作 `tests/msiexecform` の AMD64 と ARM64 から 1.106.6 両 MSI を `--query-msi-media "$MSI" "tests/msiexecform/$arch.exe"` で照会。5001 は作業先 INSTALLDIR、ファイル参照を代入するプロパティを実行パスとして使用。正しいパスとバイト列の承認が必要。両方の固定済み 128 MiB 展開先を `--inspect-state` で各 ISA の `tests/filelink`、`tests/loadmeta`、`tests/installstate` から照合。`PFiles64\Tailscale\tailscale-ipn.exe` はどちらも AMD64、29,770,232 バイト、SHA-256 `a79c78b2e193d157ce5c3d073cdc8cf3dbcdc32cb272be634eb2c63918f7865b`、静的インポート 50、未解決 0。仮想長 63,741,952、ゼロ領域を除く長さ 29,859,840 バイトで、従来の 26 MiB の対象外。起動・動的 API 解決・認証は未確認。比較用 Windows では `./tests/installer-signature.ps1 -FetchPublicMedia -ComparePrograms` が署名された MSI のプログラム 3 件を起動せずに検査する。実行許可を自動で発行しない。

2026-12-29。Linux x86-64、1.106.6 の独立した AMD64 と ARM64 の MSI で `ClientGUIx64` の 29,770,232 バイトが一致。両アーキテクチャの Service と ClientCmd も各自の `tests/msidigest/programs.txt` と一致。比較ツールはプログラムを実行しない。

```bash
source tools/workspace-env
tools/cabinet-source
tools/compare-msi-member "$MSI_AMD64" 9b7bef47bc3b6eb717118fc591413321eb0737c59b801c5347ec71dd25cab38b \
    "$MSI_ARM64" a1eee062b29e7cb4464e212d29aa7f2c7dad526ba2ac710d1d8070515e0b0e99 \
    cab1.cab ClientGUIx64 29770232 a79c78b2e193d157ce5c3d073cdc8cf3dbcdc32cb272be634eb2c63918f7865b
```

2026-12-29。[Windows Server 2025 の比較ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52519618104/job/162485436932)で、公式 1.106.6 amd64 MSI の ClientGUIx64、Service、ClientCmd は 3 件とも登録したサイズと SHA-256 が一致。Windows の署名判定、発行者、認証局は Valid。GUI の補助的なオフライン検査では失効状態を確定できない。各 PE の実行は行っていない。

Linux x86-64 の本体 SHA-256 `49cf99aba0de858be66cf5055ac48aef0277196434355876cac19b54f36f3786`。保管済みの両 MSI の展開先をそれぞれ `--package-mib 128 --state-scope "private/$cpu" --inspect-paged-program "$volume" 'PFiles64\Tailscale\tailscale-ipn.exe'` で検査。いずれも Machine 8664、ファイル 29,770,232 バイト、SizeOfImage 0x3cca000、例外関数 23,309 件、終了 0。これで型 34 の実行、サービス起動、認証を確認したことにはならない。

2026-12-29。`09e9f2db`、Linux x86-64。自作ゲストで直接の OS 呼出拒否、70 件のポリシー、6 構成の並行隔離、署名とハッシュを確認してから、依頼対象の私有 1.106.6 amd64 で通常の起動を試した。`--large-exe --args version` の CLI と `--paged-exe` の GUI は両方ともマニフェスト検査で終了 255、標準出力なし。両方に複数の `maxversiontested`、GUI には高 DPI と共通コントロール v6 の宣言がある。公式コードのトレースや改変は行わなかった。導入や端末登録は未完了。

2026-12-29。Linux x86-64 で 1.106.6 AMD64 の `ClientGUIx64` と `ClientCmd` を外部通信のない別々のワーカーで起動した。Windows 側の署名・発行元判定、独立媒体間の一致、ローカルのサイズと SHA-256、隔離試験を確認済み。起動時のマニフェスト処理を通過し、GUI はプライベート領域の常駐ページ確保、CLI の `version` は例外スタック検証で停止した。試験時本体 SHA-256 `349a2dd0dab18ffdafc45b7f6fb4ebbb673c2fde442e1fe37b6f4360488767d6`。インストール、サービス登録、認証、RDP 到達はいずれも成功に含めない。

2026-12-29。公式 1.106.6 AMD64、`TS_WINUI=0`、専用の非公開ボリューム、外部通信なし。両 MSI の公開テーブルを自作の両 ISA リーダーで照合した。署名と独立媒体間一致を確認した `ClientGUIx64` の長さ、SHA-256、引数、引用形式とディレクトリを明示許可した。試験時本体 `ef8083bab264685ca873ff23d9d8e078ba287c212ab1afccf4c78a20bc5110da`。`SetProcessMitigations`（5001、3170）の計画を通過し、`WriteEnvironmentStrings`（5200）で 50、計画 17 件、条件による除外 7 件。遅延 EXE は起動前。公開状態不変、製品 0、サービス 1060、ファイル 3 を独立に確認した。

2026-12-29。Linux x86-64 のオフライン実行で 1.106.6 AMD64 の CLI `version` と GUI 通常起動が個別に 100 万命令の既定上限に到達した。標準出力なし、終了 255。以前のスタック・常駐ページの診断は再発しなかった。MSI の遅延処理・デーモン起動はこの試験に含めていない。

2026-12-29。署名確認済み 1.106.6 AMD64 の CLI `version` と GUI 通常起動を `--startup-slices 8` で個別に試験。本体 `81cbf0e3673cc1d654f0abf5bae5df6b8c6cf4fa8d5fa13884723ac3ec99deeb`。いずれも外部通信なしで実行し、書き込み時に `private resident page capacity`、続いて例外復帰時のスタック検証で停止。出力なし、終了 255。アカウント情報は使用していない。

2026-12-29。1.106.6 の 27 表を同じセッションで連続照会した際、AMD64 媒体の Environment と ARM64 媒体の Registry で発生した 1620 を修正。両媒体を両 ISA の読み取り専用 PE で最後まで照会した。Linux x86-64、本体 `3a817d0dc4f516f09e62d5d9dee24e8c21152486870cb55150bf43eeb3de32b6`。割り当て済み AMD64 媒体で `TS_WINUI=0`、`--install-slices 8 --startup-slices 8` のオフライン試験は `SetupServiceFailureActions`（5802、3073）で 50。計画 20 件、条件除外 7 件。遅延処理の開始前に停止。仮想ボリューム不変、製品 0、サービス 1060、ファイル 3 を再確認した。

2026-12-29。AMD64 1.106.6 の署名確認済みゲスト、本体 `09c99d1c7c79beb7ecd985aa616df1533148ec612902e7eb312766163f8d5a5e`。Linux x86-64、外部通信なし。`--startup-slices 8 --paged-exe` で通常起動した GUI は `unsupported CreateFileW options` に到達。`--large-exe --startup-slices 8 --args version` の CLI は引き続き `private resident page capacity` で停止した。どちらも標準出力なし、終了 255。サービス・認証・リモート操作は未成立。

2026-12-29。1.106.6 AMD64、前回と同じ割り当て、`TS_WINUI=0`、Linux x86-64 で外部通信を遮断。本体 `c4c746045544834354292979ba747cea57f383e97a6aca7de15073604f8468a0`。`SetupServiceFailureActions` のキー・直接エクスポートを検証し、`RegisterUser`（6000）で 50。計画 22 件、条件除外 7 件、遅延 DLL と EXE の実行前。公開状態不変、製品 0、サービス 1060、ファイル 3。インストール・認証は未成立。

2026-12-29。Linux x86-64 で 1.106.6 AMD64、本体 `288eb63396d1d78712fbca9f92eb370047568eed16e73cbbc61b030e1e86b1ef`、前回と同じ引数。GUI の未対応属性は 0x1、CLI はページに空きがある状態で非連続の書き込みを要求したことをエラーの分類から確認した。いずれも標準出力なし、終了 255。

2026-12-29。Linux x86-64、外部通信なし、本体 `f52e565abb40d336c6f951e3472dc9cbec71edfcbf94c6148d734c201273128a`。1.106.6 AMD64 の計画はユーザー登録と製品の公開順序、削除対象がないことの確認を通過。`TSCARestartAppArg`（6595）の条件評価で 13。計画 28 件、条件除外 7 件、公開前に停止。製品 0、サービス 1060、ファイル 3、公開状態不変。

2026-12-29。1.106.6 AMD64、Linux x86-64、外部通信なし、`cfa83113c7c79193814d9a5f28f6a0c314c8462874d7e49a6ff569fe761fa606`。CLI の `version` は非連続常駐ページでの停止を通過し `secur32.dll` 未提供により終了 2。GUI は同時ビルド中に終了 137、単独再試験でワーカーのシグナル 9 を観測。原因未確定。公開済みのサービス、認証、RDP 用の名前はない。

2026-12-29。Linux x86-64、外部通信なし、`5d7319aee01fc79e789e49a08a3c1650b8f6fdbcafbbaa6df4acfddea999d915`。1.106.6 AMD64 に [公式 MSI のオプション](https://tailscale.com/docs/install/windows/msi) `TS_WINUI=0 TS_NOLAUNCH=1` を明示した。Windows App SDK を使う UI はこの構成では利用できず、サイレント導入時の GUI 自動起動も無効。サービスや必須のカスタムアクションは除外していない。初回 137。単独再試験で 6595 の判定を通過し、対応テーブルの検査 `table-set` で 50。媒体には ServiceControl が一行あり、現在の独立ネットワーク構成はサービス開始と組み合わせられない。状態不変、製品 0、サービス 1060、ファイル 3。インストール未完了。

2026-12-29。自作 MSI で、インストール中にサービスを起動し別プロセスの依存先四つと動作させる試験が通った。1.106.6 AMD64 の導入には大型の遅延 EXE とサービスの同一トランザクションでの検証、[MsiLockPermissionsEx](https://learn.microsoft.com/en-us/windows/win32/msi/msilockpermissionsex-table) の適用が残る。これらを省略した状態を導入成功としない。

2026-12-29、1.106.6 AMD64、Linux x86-64、外部通信なし。`eaa62344b0f6a43600a521f709583585bb9f4b46af4e3ebabecb4063fcb438dd` に SSPI パッケージ照会を追加。`--startup-slices 8` で CLI の `version` は終了 137、ページ方式の GUI はワーカー停止で 255。別のビルドが動いていない条件でも再現。導入、ログイン、Tailscale のホスト名取得には至っていない。

2026-12-29。外部通信を遮断した Linux x86-64、`d47354e3d7eb2f99f69a26504dfeff90a658c1ea453530c23efec04b134f1673`。1.106.6 AMD64 と ARM64 の承認済み MSI を各々 `--query-msi-media FILE --args 'TS_WINUI=0 TS_NOLAUNCH=1' tests/msirights/ISA.exe` で照会。自作 PE 両 ISA とも出力 SHA-256 は `e7eeefcab1272ed91567e8c5c670ffc2111dfedd0437d4a2eb142ec636a1c8cf`。有効な権限指定はサービス 1 件、フォルダー 2 件。サービスには失敗監査、フォルダーには保護と子への継承が必要。権限の適用と導入は未完了。

2026-12-29。Linux x86-64、`592e0a6d726f5fac47ce48d24b837811226ac9f002b6a05fd3bc460eba517f2c`。1.106.6 AMD64 の媒体、サービス、遅延実行の承認情報を指定した。`--process-image-dir 3 'PFiles64\Tailscale'` が単一階層の検査で起動前に拒否され、終了 255。公開済みの状態は不変、製品 0 件、サービス 1060、ファイル 3。次は各階層を通常のゲストパスと同じ条件で検証する。

2026-12-29。手元の Linux x86-64、`7894c79db5fb378d9fa3aca6376bbb33189be59546a80b8e8ad737c5653c23f5`、外部通信なし。同一の承認済み 1.106.6 AMD64、`TS_WINUI=0 TS_NOLAUNCH=1`。`--msi-service-pin` と `--process-image-dir 3 'PFiles64\Tailscale'` で起動し、テーブル検査を通過、ファイル配置計画 `stage=files` で `MsiInstallProduct=1603`。クライアント終了 1、インストーラーは回収まで 1,237,259,436 ns、CPU 640,000 + 80,000 µs、最大 RSS 28,844 KiB、2 枠、終了 0。呼出元全体の終了は 137。公開状態不変、登録 0、サービス 1060、ファイル 3。権限適用やサービス開始には未到達。`tests/msiplan/x86_64.exe` の layout 照会では別の Directory キーが同じ対象ディレクトリを表す。配置時の重複と収容数を自作 MSI で検証する。

別試験で前の本体 `592e0a6d726f5fac47ce48d24b837811226ac9f002b6a05fd3bc460eba517f2c`、1.106.6 AMD64 の CLI version と GUI は `--startup-slices 2` で両方とも命令上限、終了 255。4 枠では両方 137、原因未確定。出力は空。利用可能な端末は未作成。

2026-12-29。`40914ec73cf50d492ddde13c8cb555f31017c93f7a43d573536e1e6787adceb7`、Linux x86-64。同じ承認済みの 1.106.6 AMD64 と条件で `stage=files` を通過。サービス行とコンポーネントリンクの検査後に `stage=services-product-cache` で `MsiInstallProduct=50`、全体の終了 1。インストーラー回収まで 1,106,209,202 ns、CPU 630,000 + 60,000 µs、最大 RSS 28,852 KiB、2 枠、終了 0。登録済み状態不変、製品 0、サービス 1060、ファイル 3。次は通常の製品登録とローカルキャッシュ条件を区別する。

2026-12-29。`85e1e214404b333713f45c0cfa67cd376392bac38df6f509c6da4bbb0bd8b041`、Linux x86-64 上で `--query-msi-media "$file" tests/msiarp/ISA.exe`。1.106.6 の AMD64 と ARM64 を両 ISA の自作 PE から照会。公開プロパティの設定有無と長さの出力 SHA-256 はいずれも `5f1e2d5823c40f3ea71a509de64c901794b9d6c466ddff7c5a9c6d200ac081f6`。表示対象、変更不可、アイコンあり、全ユーザー向け。外部のプログラムやスクリプトを起動しない照会である。

同じ AMD64 媒体と割当でオフライン導入を再試験。`services-product-cache` の計画を通過し、`permissions-descriptor-1943` で `MsiInstallProduct=50`、終了 1。公開状態不変、製品 0、サービス 1060、ファイル 3。インストーラー回収まで 1,254,344,257 ns、CPU 800,000 + 60,000 µs、最大 RSS 28,876 KiB。権限記述子の未対応部分を確認してから再試験する。未対応部分を読み飛ばして製品を公開しない。

2026-12-29。Linux x86-64 で 1.106.6 AMD64 の読み取り専用 MSI を照会。権限の制御語を自己相対形式で確認。サービスは `0x8014`、フォルダー 2 件は `0x9404`。媒体の識別子や記述子本文は出力しない。自作 PE の再現手順は `tools/msirights-probe`、`build/inchiki --query-msi-media "$file" --args 'TS_WINUI=0 TS_NOLAUNCH=1' tests/msirights/x86_64.exe`。

本体 `bd1650e67a3a7def2bfde77b25b4249a4c1c9de76c94ca33b751415b8034ff01` で同じ AMD64 版、割当、起動承認、外部通信遮断を維持して再試験。2 回とも 137、標準出力・標準エラーなし。2 回目のシェル計測は経過 1.475 秒、ユーザー 0.860 秒、カーネル 0.170 秒。公開部分不変、登録 0、サービス 1060、ファイル 3。CPU 制限付近で終了したが信号だけでは中断箇所も原因も確定しない。インストール、起動、認証、接続は成立していない。

2026-12-29。AMD64 1.106.6 と同じ条件。保管領域の診断を追加した `4aba589b65a4dc0c26ebb22ade6f998286d7628f71b02c6788d61b53e94f7fad` も標準出力・標準エラー 0 バイトで 137。シェル計測は経過 1.519 秒、ユーザー 0.850 秒、カーネル 0.270 秒。公開状態不変、製品 0、サービス 1060、ファイル 3。

2026-12-29。Linux x86-64、同じ承認済み Windows 1.106.6 AMD64、外部通信なし。本体 `752b6f55145367d07565ae45bc0028df9c41b92c511dd5dbd324196810dd82db`。`TS_WINUI=0 TS_NOLAUNCH=1`。保存準備に到達した時点で転送 0 バイト、仲介の累積 CPU 時間 910 ms。次の 32 MiB 境界の報告前に 137 で終了。CPU 上限への接近を確認したが、終了原因はこの記録だけでは断定できない。公開スロットは不変。再読込で登録 0、サービス 1060、ファイル 3。認証、ノード名、SSH、RDP は未到達。自作の同規模キャッシュの合格だけでは導入を判断できない。保存前の媒体アクセスと通信回数を次に調べる。

2026-12-29。読み取り配送を共通化した本体 `72145a2c9bfa1eb0c7f0925b06ae8fa577f57521e933aaeb0da11355632db52c`、Linux x86-64 上で同じ Windows 1.106.6 AMD64 と同じ導入設定をオフラインで試した。2 回とも保存準備までにメタデータ 1116 回 41512 バイト、パッケージ 67 回 3822864 バイトを転送した。初回は 32 MiB の中間進捗を確認し、再試行はその前に停止した。仲介の終了値は 255。インストーラー側の `wait4` は 2 回ともシグナル 9、ユーザーとシステムの CPU 時間の合計 1 秒だった。いずれも公開領域は不変、登録 0、サービス 1060、ファイル 3。媒体への書き込みや公開の確定、Tailscale の認証と接続は行っていない。

2026-12-29。手元の Linux x86-64 で同じ Windows 1.106.6 AMD64 の導入を再試行。本体 `dc08a72b98899ccbfb15ace069ca900a961da454f66eb1ef440aeeb5fb6bfce7`。保存準備完了時の全役の通信合計は 3586 回、うち待機 1198 回、時刻 458 回。仲介 CPU 910 ms。インストーラーはユーザー 910 ms、システム 90 ms、シグナル 9。終了 255。公開状態は変化せず登録 0、サービス 1060、ファイル 3。複数の役の累積回数であり、アプリの特定動作や各呼び出しの処理時間は判定していない。

2026-12-29。2 行ずつ転送する Linux x86-64 用 `160898620d8e0ab229b7d827689a06067c673caeaf4458449cbdd7d1f3b6f3ca` で同じ Windows 1.106.6 AMD64 をオフライン導入。保存準備時点で仲介 CPU 900 ms、全 3254 要求中、待機 1226 回、時刻 294 回。シェル計測で経過 3.246 秒、ユーザー 0.880 秒、システム 0.730 秒、終了 137。公開領域は不変、登録 0、サービス 1060、ファイル 3。終了値だけで原因は断定できない。未導入で接続用の端末名はない。

2026-12-29。手元の x86-64 用 `781bd1297df9cfb6ac9a23b522acec2a47e68bb19a286741b60f0372d1b1f44d` で同一の Windows 1.106.6 AMD64 と起動引数。保存準備時に 3203 要求、待機 1237 回、時刻 258 回、仲介 CPU 770 ms。公開前の 32 MiB の時点で仲介 CPU 880 ms。シェル計測の経過 6.412 秒、ユーザー 0.960 秒、システム 0.460 秒で終了 137。再照会で公開領域不変、登録 0、サービス 1060、ファイル 3。製品の導入も接続も未成立。

2026-12-29。Mini FAT の連結と配列の移動後の x86-64 用 `8e5ccc48b76140641ce72ac1db373ac36122a0f984d0765ceefe74ed89f526d8`。先に自作 PE で隔離と導入の回帰を通し、他の大容量試験と分けて同一 MSI を実行。保存準備までにメタデータ転送は 1019 回 41512 バイト、パッケージ 67 回 3822864 バイト。全 3009 要求、待機 1198 回、時刻 232 回。仲介 CPU は 840 ms。経過 1.919 秒、ユーザー 0.890 秒、システム 0.350 秒で終了 137。公開領域不変、登録 0、サービス 1060、ファイル 3。同じメタデータ量を 97 回少ない転送で読めたが、導入完了には至っていない。

2026-12-29。Linux x86-64 用 `b42f1c2a9edcacc153c02c72824d04a69e43b5833a92482cb799ec2bb00c0ee0`、同一の AMD64 1.106.6 のオフライン試験。保存準備までのメタデータは 797 回 41512 バイト、パッケージ 67 回 3822864 バイト、全 3052 要求中、待機 1228 回、時刻 339 回。仲介 CPU 780 ms。インストーラーは 2 個目の命令枠を取得し、ユーザー 940 ms、システム 60 ms、最大 RSS 28732 KiB でシグナル 9。ランチャーは 255。公開領域は不変、製品登録 0、サービス 1060、ファイル 3。認証、接続なし。

2026-12-29。待機ヘッダーを更新した本体 `39d78b7ad8b2b86a3db15db668a4046353d31f8cf55d9b8d958956a81c30ecef`、Linux x86-64 上で Windows 1.106.6 AMD64 を同じ条件で試験。保存準備時は全 2792 要求、待機 1199 回、時刻 230 回、メタデータ 797 回 41512 バイト、仲介 CPU 590 ms。32 MiB の一時書き込み後の仲介 CPU は 860 ms。インストーラーはユーザー 930 ms、システム 70 ms、最大 RSS 28736 KiB、シグナル 9。全体の経過 4.547 秒、終了 255。公開部分は不変、登録 0、サービス 1060、ファイル 3。Tailscale の端末名は未発行。

### AMD64 版の起動承認と再照会の再現

Linux x86-64 上の私有試験用。Windows 1.106.6 AMD64 の利用許諾を確認し、上記の署名・独立媒体の照合に成功した場合に限る。`tools/check` で対象コミットの自作ゲスト、隔離と負の試験に合格していること。実行中はゲストの外部通信を遮断する。`MSI_AMD64` を原本、`UTILITY` と `PRODUCT` を独立に照合して取り出した Wix4UtilCA_X64、TSCA の私有ファイルに設定する。いずれも 0400、当人所有の通常ファイルで、複製を公開しない。以下のハッシュ確認は署名や権限の審査と独立した取り違え防止用。

```bash
set -euo pipefail
source tools/workspace-env
umask 077
tools/preflight build/inchiki
test "$(sha256sum <"$MSI_AMD64")" = '9b7bef47bc3b6eb717118fc591413321eb0737c59b801c5347ec71dd25cab38b  -'
test "$(sha256sum <"$UTILITY")" = '54febbd1f0a3875df16a4b88621cc0a10729b3c94b9a68639aab27d36fe39381  -'
test "$(sha256sum <"$PRODUCT")" = '50a53c0406dab879b41acb99a008ca6269201f16688cadd328814dec2935cc2e  -'
for d in tests/msioption tests/installstate guest/installer guest/network; do
    (cd "$d" && sha256sum --check --strict --quiet SHA256SUMS)
done
dir=$(mktemp -d build/isolated.XXXXXXXX)
vol=$dir/fresh.state
opts=(--package-mib 256 --state-scope isolated/amd64)
build/inchiki "${opts[@]}" --create-state "$vol"
rc=0
timeout 92 tools/large-exe "${opts[@]}" --state "$vol" \
    --msi-media "$MSI_AMD64" \
    --msi-action Wix4UtilCA_X64 --dynamic --peer-dll "$UTILITY" \
    --msi-action TSCA --peer-dll "$PRODUCT" \
    --assign-msi '{FD4E711C-6964-4BAC-B270-52FA016A1524}' --startup-slices 8 \
    --msi-program-bare 3170 SetProcessMitigations 'PFiles64\Tailscale\tailscale-ipn.exe' \
    29770232 a79c78b2e193d157ce5c3d073cdc8cf3dbcdc32cb272be634eb2c63918f7865b \
    /setprocessmitigations \
    --msi-service-pin 26631160 f3fd064ea705f36b073a54dee231f1ac16f265e3b01baaa9552bc17dc75f1bc5 \
    --process-image-dir 3 'PFiles64\Tailscale' --install-catalog \
    --install-slices 8 --install-usage --retain-msi-dlls \
    --msi-property TS_WINUI=0 --msi-property TS_NOLAUNCH=1 --args 'TS_WINUI=0 TS_NOLAUNCH=1' \
    --install-start-with-peers tests/msioption/x86_64.exe guest/installer/x86_64.exe \
    tailscaled.exe guest/network/x86_64.exe </dev/null >"$dir/out" 2>"$dir/err" || rc=$?
printf 'directory=%s exit=%s\n' "$dir" "$rc"
build/inchiki "${opts[@]}" --inspect-state "$vol" \
    --args 'Tailscale Tailscale PFiles64\Tailscale\tailscaled.exe' \
    tests/installstate/x86_64.exe </dev/null
```

試行ごとに別のボリュームを作る。途中で失敗しても非公開ページに断片が残り得るため、ディレクトリ全体を私有物として管理する。実行結果、サービス状態、ファイルの照合、端末登録、SSH と RDP の到達は別に判定する。

2026-12-29。展開プロセスを分離した本体 `8b7ca3f106e475285e7a9856a88cd98120f97548016130f7a808a3e72f2a64bd`、Linux x86-64 上、同一の AMD64 用 1.106.6 で上記のオフライン手順を実行。保存準備までに全 2713 要求、待機 1166 回、時刻 216 回、メタデータ 797 回 41512 バイト、仲介 CPU 740 ms。一時書き込み 32 MiB 時点で仲介 CPU 940 ms。その後、経過 2.770 秒、ユーザー 0.880 秒、システム 0.640 秒、終了 137。公開領域不変、登録 0、サービス 1060、ファイル 3。子ごとの最終計測は得られず、展開完了、導入と接続は未確認。
