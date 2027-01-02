# 検証記録

2027-01-02の最新実装は `5f8820333862628e4537ffe9624c72f8db44e0ac`。手元の [同一PEの176件](console-5f882033-local.tsv) は再計算して通過した。x64 / ARM64の各88件で、経過時間の中央値22.428699 / 24.3077565 ms、CPU中央値はいずれも30 ms、最大のピークRSS10920 / 10832 KiB。x86-64上で双方を自作インタープリターにより実行した。`tools/verify-records --console 5f8820333862628e4537ffe9624c72f8db44e0ac docs/console-5f882033-local.tsv` で再検証できる。

一つ前の `16c8280d` と最新の `5f882033` は、いずれもCIのLinux両CPUで全体試験とRDP回帰が成功した。最新の [CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53320794077) はServer 2025の補助比較も成功し、Windows ARM64は進行中。未完了のジョブを成功には数えない。下記の版ごとの証拠は混在させない。

最新の [Linux 4セル352件](cells-5f882033-ci.tsv) も各ホストの176件を独立に再計算した。同じ列は同一SHA-256のPEを使う。両CIホストはUbuntu 24.04、Linux 7.0.0-1020-azureのVMで、x86-64はAMD EPYC 9V74 80-Core Processor、ARM64はimplementer 0x41 / part 0xd49と報告した。ベアメタルの4セルの合格には加えない。

| CI Linuxホスト | PE | 件数 | 経過中央値 ms | CPU中央値 ms | 最大のピークRSS KiB |
|---|---|---:|---:|---:|---:|
| x86-64 | AMD64 | 88 | 0.941685 | 1.0465 | 1296 |
| x86-64 | ARM64 | 88 | 0.909858 | 1.0125 | 1360 |
| ARM64 | AMD64 | 88 | 1.223853 | 1.3155 | 1068 |
| ARM64 | ARM64 | 88 | 1.191773 | 1.285 | 1088 |

CLI全体の測定。CPUは計測器が待つプロセスと子の合計で、RSSは同時利用の合算値ではない。4設定・共通13入力・各設定の未知9入力を含む。保存したデータの検証は次のとおり。`--cell` は作業ツリーのHEADを要求するため、過去のCIを読むここではコミットを明記した `--console` を使う。

```sh
source tools/workspace-env
test "$(wc -l <docs/cells-5f882033-ci.tsv)" = 353
for host in x86_64 aarch64; do
  awk -F '\t' -v h="$host" 'NR==1 || $2==h' \
    docs/cells-5f882033-ci.tsv >build/ci-cell-host.tsv
  tools/verify-records --console 5f8820333862628e4537ffe9624c72f8db44e0ac \
    build/ci-cell-host.tsv
done
```

記録のみを追加した `f3313873` の変更のないツリーで、両CPUの [OCIを再生成](deploy.md) し、全レイヤーと表示文を照合した。ホスト側試験器による両ゲスト各88件と `tests/pod-desktop` 全項目が通過した。保存、再起動、同時表示、独立セッションのファイル・クリップボード・HTTP・通知をローカルで検査し、実クラスタでの合格には加えない。実行本体は前記 `5f882033` と同じSHA-256を保持した。

2027-01-02、`10edf4e1` の [CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53306761801) では Linux x86-64 と ARM64 の両方で `tools/check` と RDP の回帰が通過した。手元の全体実行は同じ版の単体75項目、コンソール176件、後続のAPI試験まで実行した後、重複検査を整理して公式MSIの再試験へ進むために終了シグナルで中断した。手元の全体合格としては数えない。手元の独立した隔離・待機・大型MSI試験は下記のとおり通過している。

同CIはWindowsの補助比較も含め4ジョブすべて成功した。[Linux 352件](console-10edf4e1-linux.tsv) と [Windows 104件](console-10edf4e1-windows.tsv) を独立に再計算し、同一PE・同一入力の208組の標準出力と終了値が一致した。WindowsはServer 2025 24H2 26100.34034 en-US x64とWindows 11 Enterprise 25H2 26200.10251 en-US ARM64で、対象の日本語26H2とは異なる。全ログの再取得は最後のLinux ARM64の転送で接続時間切れになったため、同じジョブから取得済みの3ログと新しく取得したWindows ARM64のログを使った。GitHub APIで4件のジョブ番号、コミットと成功状態を再照合してから集計した。

この版の [手元コンソール176件](console-10edf4e1-local.tsv) も独立に再計算して保存した。x64 / ARM64は各88件、経過時間の中央値は21.8786455 / 22.130982 ms、CPUの中央値はいずれも30 ms、各列で最大のピークRSSは11012 / 10984 KiB。実行本体は下記の `d2bb6850…`。`tools/verify-records --console 10edf4e1e6afb7cd84cedfc8c9766ed1e42871dc docs/console-10edf4e1-local.tsv` で再検証できる。

同 CI の [RDP 文書画面](rdp-10edf4e1-ci.tsv) と [通信モニター](traffic-10edf4e1-ci.tsv) の全測定を保存した。後者の1セッションは同一デスクトップの x64 / ARM64 の2プロセスを含む。接続相手は自作のRDP試験クライアントで、標準 mstsc の操作画面到達を示さない。両ホストともVMであり、ベアメタルの性能表には加えない。

| CI Linux | セッション | 起動 ms | 操作中の合計 RSS KiB | 入力 p50 / p95 ms | 再接続 ms | 接続待機 / 操作 / 切断待機 CPU ticks |
|---|---:|---:|---:|---:|---:|---:|
| x86-64 | 1 | 354.122 | 96600 | 5.959 / 7.249 | 44.871 | 0 / 26 / 0 |
| x86-64 | 2 | 419.303 | 192124 | 9.146 / 11.280 | 63.030 | 0 / 58 / 0 |
| x86-64 | 4 | 621.645 | 387772 | 15.297 / 19.253 | 120.635 | 0 / 130 / 0 |
| ARM64 | 1 | 329.836 | 92508 | 5.041 / 5.858 | 38.700 | 0 / 20 / 0 |
| ARM64 | 2 | 337.269 | 186216 | 7.360 / 8.741 | 58.029 | 0 / 42 / 0 |
| ARM64 | 4 | 474.529 | 375196 | 11.434 / 14.596 | 97.652 | 0 / 80 / 0 |

各1回の標本。CPU は100 Hzのカウンターの差分で、0は測定粒度内で増えなかったことを表す。待機の測定区間は約500 ms。RSS はゲスト、仲介と試験用転送プロセスの和で、共有ページを重複して含み得る。PSS は欠測。入力件数、各区間の経過時間と画像の転送バイト数はTSVに保持した。保存した測定は `tools/rdp-records --traffic saved-ci 10edf4e1e6afb7cd84cedfc8c9766ed1e42871dc` にTSVを標準入力から渡して検証できる。現行ホストでの再測定は `tools/rdp-profile --traffic`。

最初の要求全体の進捗は [作業表](goal.md) に記録する。

待機マスク修正、専用ワーカーの交替間隔とFAT保持を加えた同日の本体は、x86-64用 `7c5565fa3f17924aabd124b49b2093a394851f3c991ea0ba8f91d59c9380a44f`、AArch64用 `d2e736fd6ac0bf3afe9e0ed7a40c126a8128ce45929a41ec9cdb3cb15e6f968e`。仮想メモリ768 MiBのホスト作業上限で直列にビルド・試験した。単体75項目、`tests/{isolation,installer-slices,thread-stacks,wait-packets,system-services}` と `tests/install-coupled --cache-start` が通過し、x64 / ARM64の164 MiB原本と全CRC、サービスと別ISAの遅延プロセスを確認した。ソースと静的ELFの依存監査も通過。AArch64ホスト用はクロスビルドとELF監査までで、この環境での実行はしていない。

この本体の [私有Tailscaleの試行](tailscale-offline.md) は終了255。64 MiBの未公開書込み後、CABヘルパーが既存のCPU上限で停止し、製品・サービスは未登録だった。待機・媒体アクセスの削減だけで一般の導入の合格にはしていない。

続いてMSZIPの周期2 / 4の展開を変更した本体はx86-64用 `efb7acf521005b28b1bd65296f97c3e11534f125daf372e877ff80439cc59823`、AArch64用 `96c83d8e454f22c9ac4bc3133e4794fad5539bd9e5a51fc5f8575ccc4a421cb3`。x86-64上で `-Os` / `-O2` / `-O3` のMSZIP単体、実FDの隔離、自作MSIの両ISAの164 MiB全体と全CRC、壊れたPE、相互運用、顧客分離、仮想機器とドライバーの回帰が通過した。両ホスト用ELFをビルド・監査したが、この環境でAArch64 ELFは実行していない。Windows版Tailscaleはこの本体でも未導入で、直近の再試行は終了137だった。

[MSZIPの自作データ24標本](mszip-20270102.tsv) はLinux 4.19.0-gvisor x86-64、Ubuntu LLVM 18.1.3の `-Os`。各32000ブロック、1000 MiB（1048576000バイト）を展開し、各パターン3回、プロセスCPU時間を測った。変更前は `16c8280d` の実装、変更後は上記の周期展開。テスト用ELFのSHA-256も全行に保持する。

| 16バイトの距離4コピー前のリテラル数 | 変更前CPU中央値 ms | 変更後CPU中央値 ms | 減少率 |
|---|---:|---:|---:|
| 4 | 2730 | 2330 | 14.7% |
| 8 | 3510 | 2970 | 15.4% |
| 16 | 4260 | 3970 | 6.8% |

同じ圧縮ブロックを繰り返す合成試験で、一般のCABの速度ではない。単純格納ブロックの対照も生データに含み、中央値170 / 160 msの差をこの変更の効果にはしない。時計の粒度は約10 msで、ホスト負荷の統制と物理機での測定は未実施。計測を先に約1 GiBと説明したが、正確なサイズは1000 MiBである。

変更後の再現は、既存のビルド環境で以下を実行する。変更前は `16c8280d` のソースをワークスペース内の別ディレクトリに `git archive` で展開し、`tests/mszip.c` の任意計測の3200回を32000回にそろえて同じコマンドで生成する。PEは再生成しない。

```sh
source tools/workspace-env
tools/toolchain
clang -Os -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function \
  -Wno-unused-const-variable -ffreestanding -nostdinc -nostdlib \
  -fno-stack-protector -static -fuse-ld=lld tests/mszip.c -o build/mszip-profile
for trial in 1 2 3; do build/mszip-profile --profile; done
```

2027-01-02。`20a6bb70dfaaa6aa049571a1c0950da81d18210e`、Linux 4.19.0-gvisor x86-64。CPU表示は GenuineIntel、family 6、model 85、4 論理 CPU。物理ホストと Kubernetes の証明はない。ホスト用本体の SHA-256 は `7724c82ee90942d9c966f6a6d1d19d0621cbd73fc8e229007b5a460088e8fa20`。`source tools/workspace-env` の後、`tools/unit`、両ゲストの `tools/cell x86_64 GUEST`、`tests/{negative,interop,isolation,tenants,devices,driver-service}` を実行した。全75単体項目と各回帰が通過した。CPU の実行方式は双方ともローカルの自作インタープリター。

[全176行](console-20a6bb70-local.tsv) に入力、同一の承認済み PE のハッシュ、終了値、経過時間、CPU、ピーク RSS を記録した。各 ISA は4最適化設定、各設定に共通13入力とビルド後の未知9入力。`tools/verify-records --console 20a6bb70dfaaa6aa049571a1c0950da81d18210e docs/console-20a6bb70-local.tsv` で全行を再計算して検査できる。`ABC` は `198 / 198`、`zzzz` は `488 / 237`。

| 手元のゲスト | 件数 | 経過時間の中央値 ms | CPU 時間の中央値 ms | 最大のピーク RSS KiB |
|---|---:|---:|---:|---:|
| AMD64 | 88 | 21.1714235 | 30 | 11040 |
| ARM64 | 88 | 22.4799535 | 30 | 10936 |

CLI 全体の測定で、プロセス木の同時メモリ合計やデスクトップ応答遅延ではない。今回、物理 ARM64、物理 x86-64 の Kubernetes、および日本語版 Windows 11 26H2 26300.10253 の参照比較は実施していない。既存の CI / Windows の比較記録は別のコミットの証拠として維持する。

同日、期限付きポーリングの変更後の x86-64 用本体は `d2bb68508645c45b570537641f5768009d2a0a140e2ffa37559cb818897fc4a2`。`mailbox`、`localwait`、`boundary`、`boundary --zip-fds` で期限、再利用回数、状態変更、実ページの権限を検査した。`tests/{isolation,lock-pool,wait-packets,thread-copies,many-waiters,system-services}`、`tests/native-entrypoints --pool`、`tests/install-coupled --cache-start` が通過。自作 x64 / ARM64 の MSI は両方とも164 MiBの原本キャッシュが全バイトと全CRCで一致し、サービスと遅延EXEの承認・起動も通過した。速度の改善量はこの試験からは記入しない。AArch64 用 `44efe5566f55cf8b4dc18163b82d11d4c564febdaa88a541974c1cd4f896fe47` はクロスビルドとELFの監査までで、今回の手元では実行していない。

2026-12-28 UTC、[b2c104d3](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/b2c104d33363fa1e93decd78c83c729fcc115c82)、[実行ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52214545528)。目標は日本語版 Windows 11 26H2 ビルド 26300.10253。テスト環境のOS、CPU表示、対象判定はログに残しています。

b2c104d3 の手元での全体試験は `tests/folio-ui formmodal` 実行中に親シェルが終了シグナルを受けた。元のログを保持し、同じコミット、同じタイムアウトで同項目から最終項目まで再実行して通過した。

## 実行範囲

| 実行環境 | AMD64 PE | ARM64 PE |
|---|---|---|
| 物理x86-64 Linux、Kubernetes | 未検証 | 未検証 |
| 物理ARM64 Linux、Kubernetes | 未検証 | 未検証 |
| 手元のLinux 4.19.0-gvisor、x86-64、GenuineIntel family 6 model 85 | 88/88 | 88/88 |
| GitHub Ubuntu 24.04 x86-64 VM、AMD EPYC 7763 64-Core Processor | 88/88 | 88/88 |
| GitHub Ubuntu 24.04 ARM64 VM、implementer 0x41 part 0xd49 | 88/88 | 88/88 |
| 日本語版 Windows 11 26H2 26300.10253 | 未検証 | 未検証 |
| 補助 Windows Server 2025 Datacenter 24H2 26100.34034 en-US x64、AMD EPYC 9V74 80-Core Processor | 52/52 | 対象外 |
| 補助 Windows 11 Enterprise 25H2 26200.10251 en-US ARM64、Cobalt 100 | 対象外 | 52/52 |

CPUはOSが公開した値です。ベアメタルへのアクセスはなく、物理CPUの同一性は証明できません。Linuxは全セルでホスト向けELFがその場で解釈実行。英語版の補助試験は対象ビルドの合格に算入しません。Windowsは同一ISAのPEを直接起動しました。Linuxの動作経路にWindowsは入りません。クロスビルドは各Linux環境から両アーキテクチャの静的ELFとOCIを生成する試験で、実行件数に含めません。

- [手元176件](local.tsv)・[Linux CI 352件](linux.tsv)・[Windows 104件](windows.tsv)。入力、ハッシュ、コミット、出力、終了値、時間を1実行1行で保存しました。時刻とCPUは各ランナーの報告値です。手順は [README](../README.md) にあります。
- 各PEに共通13入力と各Linuxセルの生成時未知入力9件。後者はビルド済みPEの検証後に乱数を生成します。共通分は `tools/compare` で同じSHA-256と入力に対する標準出力と終了値を照合し、LinuxとWindowsの208組が一致しました。固定例は改行なしで `ABC → 198 / 198`、`zzzz → 488 / 237`。NUL、0xffの128連続、16バイト境界を含みます。
- [SHA-256一覧](fixtures.sha256) は各列で共通です。[DLL試験](../tests/dll/SHA256SUMS) は別集計です。ホスト用検査器は実行コードから独立し、合計はゲストが命令で計算します。通常の試験はパイプに書き終えて閉じます。分割書込みも試しますが、スケジューラによる合流はあり得ます。
- Linuxでは両プロセスのseccomp設定と拒否検査の完了後にPEを解析します。WindowsではWindows Firewallの有効状態と個別遮断規則を確認してから開始します。いずれもネットワーク機器による独立したパケット監査は未実施です。

## 性能

`ABC`、`-Oz` 各1回。CLI全体の経過時間で、デスクトップの応答遅延ではありません。

| Linux環境 | ゲスト | 経過 ms | ピークRSS KiB |
|---|---|---:|---:|
| 手元 x86-64 | x64 | 20.094 | 6704 |
| 手元 x86-64 | ARM64 | 14.872 | 6848 |
| CI ARM64 | x64 | 1.042 | 676 |
| CI ARM64 | ARM64 | 0.965 | 716 |
| CI x86-64 | x64 | 0.836 | 876 |
| CI x86-64 | ARM64 | 0.803 | 860 |

[測定器](../tests/measure.c) はCLIの生成前からwait4完了までのCLOCK_MONOTONICと、rusageのユーザー＋システムCPU時間、ru_maxrssを取得します。RSSはプロセス木の同時合算値ではありません。RSS が 0 と報告された行と取得不能な Windows ピーク値は空欄です。ごく短い実行で CI が報告するピーク値とデスクトップの合算値は測定範囲が異なります。Windowsの時間はProcess.Start前からWaitForExit後までで、Linuxとの差を性能優劣とは解釈できません。

[最初期の測定](baseline.tsv) と比較する場合は、未知入力、ホスト負荷と実装機能の差に注意してください。デスクトップの追加測定は下記に別掲します。

## 合否を分ける項目

| 項目 | 確認範囲 | 残る確認 |
|---|---|---|
| 起動 | 自作コンソール、同一 ISA の自作 DLL、GUI、仮想サービスの開始・停止 | 一般アプリ、インストーラー、システムサービス、シェル |
| 操作 | 仮想キー、かな漢字変換、クリップボード、クリック、左右へのドラッグ、端末からの切断と再接続 | 純正 IME との差、実マウスの高精度ホイール、外部からの認証済みリモート操作 |
| 保存と再読込 | ファイル共有、共有違反、EOF、別 PE で日本語のメモを再読込、HKCU | 実アプリのフォルダー、アクセス制御、更新の耐障害性 |
| 再起動 | セッション全体を終了し、保存したファイルと設定を新しいプロセスから読込 | 物理機再起動、Pod の再配置、電源断 |
| 同時利用 | x64とARM64をパイプで両方向接続し198→162、8並列の独立I/O、同一画面で2プロセス、名前付きイベント | 同じウィンドウへの複数クライアントからの同時更新 |
| 顧客間の隔離 | フィルタ拒否、外部 FD、命令上限、syscall/SVC 拒否、別セッションの設定・ファイル・サービス名・画面・クリップボード、8 組のイベント・ミューテックス・パイプ・共有ページ | 顧客別Pod、ボリューム・ネットワーク・IPC・共有メモリ・カーネル境界の実地検証 |

壊れたヘッダー、セクション、IAT、再配置、未知API、異種DLL、ARM64EC/X、未対応SIMD・不正LOCK・不整列アトミック、ゼロ除算等は[拒否試験](../tests/negative)と[相互運用試験](../tests/interop)で検査します。命令単体ではCBZ/CBNZ、レジスターADD、更新付きSTR、算術フラグ、ページ境界、ハンドル失効を検査します。未対応命令の拒否は命令の互換性を示しません。

### 別集計のファイル試験

[同じPE 2本](../tests/file/SHA256SUMS)を用い、Linux CIの4セル、手元の2セル、Windows補助試験の対応する2セルで [client.c](../tests/file/client.c) の各検査を通過し、終了値0を確認。最初の書込み中に読取ハンドルを開く場合と、既存読取りに対して共有を許可しない場合の両方でエラー32を検査した。Linuxでは同名のホストファイルが変更されないことも確認。Windowsでは専用一時ディレクトリで実ファイルの内容が16進で `13 12 0c 15` になることを照合した。ARM64で必要になった32ビットのSTP/LDPには単独の回帰試験もある。

### 追加の比較試験

- [ファイルとイベント](../tests/session/pair.c) は Linux で読書きの CPU と起動順を変えた 8 組、および同一名を使う独立した 4 セッションで成功。英語版 Windows の補助機では各機の同一 ISA ペアで照合した。ゲスト同士がやり取りする UTF-16LE の値は「日本」。
- [日本語](../tests/nls) の CP932・UTF-8 と UTF-16 変換、[TLS](../tests/tls) の初期値・通知とスロット、[GUI](../tests/gui) の自動終了版は両 Linux と両 Windows 補助機で成功した。Linux の全 Unicode スカラーと文字表の単体試験は内部整合性の検査で、対象 Windows での全数照合は未実施。
- [同時表示試験](../tests/desktop) は両 Linux と手元で成功。異なる ISA の GUI を同じ画面で左右入れ替えてそれぞれキー入力を送り、4 枚の画像の長さ、ヘッダーと最終画面の 5 点の画素、両プロセスの正常終了を検査した。ネイティブの Windows デスクトップとのピクセル比較や遠隔での操作は未実施。

### 2 ウィンドウの操作と再接続

各セッションは左に x64、右に ARM64 の同じアプリを配置しました。各 PE は全ホストで共通です。表は上記のコミットに対する 1 回の標本であり、負荷保証ではありません。

#### 320 × 96 のキー入力

[同一の 2 PE](../tests/gui/SHA256SUMS)、[手元の全行](desktop-local.tsv)、[CI の全行](desktop-ci.tsv)。各セッションで 128 キーを送ります。

| Linux | セッション | 初期表示 ms | 操作中の合計 RSS / PSS KiB | 入力 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 113.756 | 23000 /  | 1.910 / 7.751 | 5.478 |
| 手元 x86-64 | 2 | 122.505 | 50980 /  | 2.482 / 7.407 | 11.871 |
| CI ARM64 | 1 | 1.737 | 3092 /  | 0.179 / 0.198 | 0.179 |
| CI ARM64 | 2 | 2.077 | 6304 /  | 0.249 / 0.292 | 0.368 |
| CI x86-64 | 1 | 1.797 | 3324 /  | 0.254 / 0.301 | 0.387 |
| CI x86-64 | 2 | 2.425 | 6696 /  | 0.320 / 0.376 | 0.240 |

| CPU の差分（1・2 セッションの順） | 接続待機 ticks | 操作 ticks | 切断待機 ticks |
|---|---:|---:|---:|
| 手元 x86-64 | 0・0 | 5・20 | 0・0 |
| CI x86-64 | 0・0 | 2・4 | 0・0 |
| CI ARM64 | 0・0 | 0・1 | 0・0 |

#### 1024 × 384 の日本語メモ「文机」

[同一の 2 PE](../tests/folio/SHA256SUMS)、[手元の全行](folio-local.tsv)、[CI の全行](folio-ci.tsv)。各セッションで左右の「新規」の押下と解放を交互に送り、計 32 イベントを測ります。

| Linux | セッション | 初期表示 ms | 操作中の合計 RSS / PSS KiB | 入力 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 160.341 | 31732 /  | 13.327 / 23.660 | 15.728 |
| 手元 x86-64 | 2 | 203.718 | 65588 /  | 13.698 / 26.171 | 5.172 |
| CI ARM64 | 1 | 5.612 | 9544 /  | 0.988 / 1.412 | 0.389 |
| CI ARM64 | 2 | 6.751 | 19084 /  | 1.110 / 1.344 | 0.764 |
| CI x86-64 | 1 | 7.379 | 9748 /  | 1.054 / 1.189 | 0.488 |
| CI x86-64 | 2 | 9.497 | 19460 /  | 1.438 / 1.949 | 0.921 |

| CPU の差分（1・2 セッションの順） | 接続待機 ticks | 操作 ticks | 切断待機 ticks |
|---|---:|---:|---:|
| 手元 x86-64 | 0・0 | 11・12 | 0・0 |
| CI x86-64 | 0・0 | 1・2 | 0・0 |
| CI ARM64 | 0・0 | 0・0 | 0・0 |

#### 1024 × 384 のインストール済み「仕分け箱」

[EXE と DLL](../tests/tray/SHA256SUMS)、[セットアップ](../tests/traysetup/SHA256SUMS)、[手元の全行](tray-local.tsv)、[CI の全行](tray-ci.tsv)。各セッションで左右のリストを交互にクリックし、Enter で文書を計 32 回移動します。入力遅延は Enter の送信から移動先のフレームを検査するまで。操作中の CPU と経過時間には選択も含めます。

| Linux | セッション | 初期表示 ms | 操作中の合計 RSS / PSS KiB | 入力 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 110.902 | 47400 /  | 74.388 / 123.404 | 2.368 |
| 手元 x86-64 | 2 | 125.422 | 99448 /  | 77.194 / 136.669 | 6.034 |
| CI ARM64 | 1 | 11.749 | 11924 /  | 3.503 / 3.969 | 0.377 |
| CI ARM64 | 2 | 13.559 | 23848 /  | 4.547 / 5.331 | 0.779 |
| CI x86-64 | 1 | 14.095 | 12112 /  | 3.926 / 4.341 | 0.466 |
| CI x86-64 | 2 | 17.207 | 24208 /  | 5.374 / 6.162 | 0.816 |

| CPU の差分（1・2 セッションの順） | 接続待機 ticks | 操作 ticks | 切断待機 ticks |
|---|---:|---:|---:|
| 手元 x86-64 | 0・0 | 227・354 | 0・0 |
| CI x86-64 | 0・0 | 27・58 | 0・0 |
| CI ARM64 | 0・0 | 20・39 | 0・0 |

#### 4 プロセスの「仕事の流れ」

[2 本の PE](../tests/kanban/SHA256SUMS)、[手元の全行](kanban-local.tsv)、[CI の全行](kanban-ci.tsv)。x64、ARM64 の順に交互に配置し、32 回のカード移動で移動元と移動先が揃うまでを測定した。

| Linux | セッション | 初期表示 ms | 操作中の合計 RSS / PSS KiB | 入力 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 131.609 | 57408 /  | 66.249 / 85.923 | 4.235 |
| 手元 x86-64 | 2 | 136.988 | 107376 /  | 74.042 / 110.988 | 5.111 |
| CI ARM64 | 1 | 11.605 | 14820 /  | 2.743 / 3.030 | 0.420 |
| CI ARM64 | 2 | 14.491 | 29644 /  | 3.738 / 4.189 | 0.800 |
| CI x86-64 | 1 | 14.214 | 15132 /  | 2.959 / 3.805 | 0.473 |
| CI x86-64 | 2 | 17.561 | 30300 /  | 4.339 / 5.194 | 0.802 |

| CPU の差分（1・2 セッションの順） | 接続待機 ticks | 操作 ticks | 切断待機 ticks |
|---|---:|---:|---:|
| 手元 x86-64 | 0・0 | 159・221 | 0・0 |
| CI x86-64 | 0・0 | 18・33 | 0・0 |
| CI ARM64 | 0・0 | 11・22 | 0・0 |

#### 導入済みの文書一覧とメモ帳

[一覧](../tests/letterbox/SHA256SUMS)、[メモ帳](../tests/inkpad/SHA256SUMS)、[導入](../tests/inksetup/SHA256SUMS)、[手元の全行](inkpad-local.tsv)、[CI の全行](inkpad-ci.tsv)。文書を開き、日本語 8 文字を置換して保存し、一覧とメモ帳が共に更新されるまでを各組 32 回測った。SSH と RDP クライアントの時間は含まない。

| Linux | セッション | 初期表示 ms | 操作中の合計 RSS / PSS KiB | 入力 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 252.961 | 37188 /  | 92.797 / 125.079 | 2.551 |
| 手元 x86-64 | 2 | 209.974 | 79248 /  | 114.670 / 145.522 | 6.018 |
| CI ARM64 | 1 | 13.304 | 11440 /  | 5.350 / 5.614 | 0.370 |
| CI ARM64 | 2 | 16.915 | 22884 /  | 7.937 / 8.556 | 0.754 |
| CI x86-64 | 1 | 15.358 | 11656 /  | 6.815 / 7.236 | 0.507 |
| CI x86-64 | 2 | 19.396 | 23284 /  | 9.291 / 10.482 | 0.955 |

| CPU の差分（1・2 セッションの順） | 接続待機 ticks | 操作 ticks | 切断待機 ticks |
|---|---:|---:|---:|
| 手元 x86-64 | 0・0 | 267・430 | 0・0 |
| CI x86-64 | 0・0 | 27・59 | 0・0 |
| CI ARM64 | 0・0 | 18・42 | 0・0 |

`tools/host && tools/unit && tools/profile && tools/profile --folio && tools/profile --tray && tools/profile --kanban && tools/profile --inkpad` で再現できます。[検査器](../tests/profile.c) が起動前から両領域の初期画素を受け取るまで、各イベントの送信から応答フレームの確認まで、再接続開始から全セッションの直近画面受領までを単調時計で測ります。同時操作時は読み出す順を交互に変えます。通信は同じホスト内です。端末描画や外部ネットワークの遅延を含みません。

CPU は各セッションの表示仲介、OS 仲介と 2 つの実行プロセスで [/proc/PID/stat](https://man7.org/linux/man-pages/man5/proc_pid_stat.5.html) の utime と stime の合計差分を取り、[AT_CLKTCK](https://man7.org/linux/man-pages/man3/getauxval.3.html) と共に記録します。接続中と切断中の待機は各約 500 ms。今回は 1 tick が 10 ms なので微小な CPU 使用量や短い区間の比率は評価できません。初期表示までの CPU 時間は空欄です。

メモリは各区間直後の [smaps_rollup または smaps](https://www.kernel.org/doc/html/v6.8/filesystems/proc.html) の合算で、RSS は共有を重複計上し、PSS は按分します。ダンプ保護で読めないプロセスは VmRSS を使い、セッションの PSS 欄は空にします。ピーク値と区別してください。手元の gVisor と CI のカーネルの報告値には大きな差があります。`tools/ci-log 52214545528 | tools/profile-log --folio` でホスト別の重複や欠落も検査できます。

### クリップボードの比較で検出した差

最初の記録では両 Windows 補助機でコピー元が時間切れでした。[両側を記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51922581171) すると、貼り付け側の手順 18 が先に失敗していました。移動可能なハンドルを渡した側と、データを取得した側のメモリ形式が一致するとの仮定が誤りでした。[変更後の Windows ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51922741782) では両方とも、読取側でポインターとハンドルが同じ、ロック数 0、GlobalUnlock が非ゼロ、最終エラー 0 となり、通知を含めて両プロセスが 0 で終了しました。この回の Linux は TEST AL,AL で停止したため、最小試験を加えて命令を実装しました。

### 仮想領域の確保方法

手元の gVisor で 1 MiB のヒープと 2 MiB の仮想領域を ELF のゼロ初期化領域から非実行・非共有の匿名領域へ移したところ、コンソール 88 件の平均ピーク RSS は [ef549bf で 6,636 KiB](before-arenas.tsv) から [1d0df0b で 3,689 KiB](after-arenas.tsv) に減少しました。同じ実行の平均経過時間は 19.50 ms と 19.59 ms でした。未知入力は各回で異なります。ベアメタルでの差は未測定です。

## 今回の追加検証

| 検証 | Linux 2 ホストの CI と手元 | 英語版 Windows 補助機 |
|---|---|---|
| [整数 SIMD・原子的な更新](../tests/parallel) | 各ゲストが 11 項目を確認。排他予約の失効も命令試験で確認 | 同一 ISA 各 1 本で成功 |
| [スレッド](../tests/threads) | 静的・動的 TLS、終了値、失効ハンドル、イベント、2 スレッドで合計 1,026 回の加算。異種 PE の同時起動も成功 | 同一 ISA 各 1 本で成功 |
| [自作 DLL](../tests/modules) | プロセス・スレッドの開始と終了で `aAbMiIjTdDeXfFg`。初期化拒否時は EXE に入らず停止 | 両方の通知列が一致 |
| [日本語メモ](../tests/notepad) | 左右を入れ替えた 26 画面のハッシュ、変換中の切断・再接続、全プロセス終了後のファイル読込に成功 | IME、画面は未検証 |
| [設定](../tests/settings) | 全 4 組で同時利用、起動順反転、権限制約、別の保存先からの不可視性、再起動後の再読込を検査 | HKCU の同時利用、連続起動で成功 |
| [保存先](../tests/persistence) | 交互に起動した PE のカウンター、別ファイル、排他、破損拒否、未確定世代の無視を検査 | 専用フォルダーで同一 PE を 4 回起動。出力と「訪問.bin」の値は 1、2、3、4 |
| [仮想サービス](../tests/control) | 制御側とサービス側の全 4 組で `CDRIPSX`。同じサービス名を使う同時セッションでも照合 | ホストのサービス制御は実行対象外 |

`tools/verify-records` で 19 表のコンソール 632 件、デスクトップ 120 件、文字変換負荷 120 件、ことづての描画 12 件、部分更新の比較 18 件の整合性をオフラインで検査できます。`tools/summary` でこのページの数値表を再出力します。再測定時は同じコミットで `tools/check` を終えてから、完了済みの4ジョブのログを `tools/ci-log RUN_ID | tools/collect` に渡します。3 環境の OCI ダイジェストが揃った場合に `build/report/` へ書き出し、元の測定記録は上書きしません。

これは自作 PE に限った結果です。対象の日本語版 Windows 11、物理 Kubernetes、顧客アプリの許諾と隔離についての合否は確定していません。

### 追加のスタック復元試験

[0a9c563 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51931121315) で [同一 PE](../tests/unwind/SHA256SUMS) の 2 段の戻り先を Linux 4 セルおよび Windows 比較機の各ネイティブ ISA で照合した。両方とも終了値 0。比較機のビルドは x64 が 26100.34034、ARM64 が 26200.10251、どちらも en-US。対象ビルドの一致確認は未実施。

### RaiseException の差分と回帰試験

[初回](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51931495870) は Linux のみ終了値 0、両 Windows は 2。記録のフラグが 0 だと予想した試験と実装の双方に誤りがあった。[独立した観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51931720116) では 2 台の Windows で `e1230042 80 1 3 12345678abcdef 54321 0 1` となり、フラグだけが 0x80 異なった。順に例外コード、フラグ、発生位置の有無、引数個数、3 引数、コンテキストの有無を 16 進で記録した。[EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record) のソフトウェア由来フラグはシステム用。数値はこの観測に基づく。処理継続の禁止はビット 0 で判定する。

[元の PE](../tests/veh/SHA256SUMS) はバイト列を保持し両 OS で終了値 2 を要求する。新たに期待フラグ 0x80 の設定を [一度だけ生成](../tools/ordered-probe) して配送順と再開も試す。[tests/handlers](../tests/handlers) が 2 つの設定と独立観測の全 8 フィールドを照合する。日本語版の対象機では要再確認。

[修正後の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51931941238) では e2cfbb9 の全 4 ジョブが通った。Linux 4 セルと Windows 比較機 2 台で 8 項目の一致、初回 PE の終了値 2、修正版の配送順試験の終了値 0 を確認した。

### メッセージキューと入力待ち

[69d9ac9](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51932506913) と [a57ba8e](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51932634108) の Linux 4 セルと Windows 両比較機で [通知・タイマー試験](../tests/pump) が終了値 0。後者はタイマーのない単一 UI スレッドで、空キューからキー取得までを仲介側への 1 往復にまとめ、受信時刻も同時に渡す。

`tools/profile` のキー入力から描画受信までの p50（ms）。[手元](pump-local.tsv) は各 3 回の p50 の中央値、[CI](pump-ci.tsv) は各 1 回。各回の操作数はセッション数 × 128。起動、待機、切断、再接続の計測もリンク先に収録。

| 場所 | 1 セッション変更前 | 変更後 | 2 セッション変更前 | 変更後 |
|---|---:|---:|---:|---:|
| 手元 x86-64 | 2.058 | 2.145 | 2.263 | 1.956 |
| CI x86-64 | 0.257 | 0.228 | 0.321 | 0.266 |
| CI ARM64 | 0.253 | 0.236 | 0.319 | 0.293 |

環境ごとの変動があり、手元の 1 セッションは増加した。実機、ネットワーク越しの入力遅延、一般アプリの短縮率は評価していない。

### 日本語ファイルの置換

[d95eec3](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51933161642) で Linux 両 CI と Windows 両比較機の各 ISA が [同一 PE](../tests/storage/SHA256SUMS) を実行した。Windows の一時ディレクトリ内では 2 回とも `保存.bin` のみが残り内容は `41 42 00 00 51 5a`。Linux は一方で作成し他方で検査・置換し元の ISA でもう一度開く手順を両方向で確認した。

### 同期オブジェクトと共有ページ

[853bdd7 の実行記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51933851897) で単独の複数待機と 2 プロセスのミューテックス放棄を確認。Linux 仮想ホスト 2 台の各ゲスト 4 組で出力 `AB`、終了 0。Windows 補助環境は各ネイティブ PE で両役の終了 0 を確認した。

[ba1501d の初回比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51935341182) は Windows 両 ISA が手順 5 で停止。最後のハンドルを閉じた後も名前を残していた誤りを修正した。[e39e54f の再比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51935689621) では、Linux 2 台の両 ISA と Windows 各ネイティブ PE が、[元の単独起動](../tests/sections/SHA256SUMS) で終了 5、[名前の寿命](../tests/lifetime/SHA256SUMS) で終了 0 に一致。[ハンドルを保持する 2 プロセス版](../tests/sharing/SHA256SUMS) は Linux 各 4 組で合計 128 と出力 `AB` を検査して終了 0。Windows はプロセスごとに出力を回収し、2 役が各 1 回で両者終了 0。これらはベアメタルと日本語版の比較には計上しない。

### 子 PE の作成

[0ebff56 の実行記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51936363298) で、Linux 仮想ホストごとに親子の ISA の組み合わせ 4 通りを確認した。Windows 補助環境の x64 と ARM64 はそれぞれ [同じ PE](../tests/launch/SHA256SUMS) を親子で実行した。両 OS で親は終了 0。子の 32 ビット終了値 `0x12340042`、日本語引数、再開前の非シグナル状態、プロセスとスレッドの ID を親が検査した。Linux の場合は許可したファイル名の不一致も検査した。

### 仮想装置の I/O と状態値

[41b8be4 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51937408270) と手元の全体試験で [自作 PE の 4 組](../tests/device/SHA256SUMS) を並行実行した。Linux の両仮想ホストで全組が終了 0。装置への書き込み、短い出力バッファ、未対応の制御番号、4 バイトの交換、閉鎖・再オープン、書き込み権限の拒否、日本語の再読込、ハンドルを残した終了を確認した。種別とインポートが矛盾する PE は起動拒否。[14 種の状態値の変換](../tests/ntstatus) は Windows 補助環境でも両 ISA が終了 0。Windows 上にはドライバーを登録していない。実機・UMDF・日本語版の比較は未検証。

### セットアップと削除

[3f828e7 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51938095870) の Linux 各ホストで両 ISA、Windows 補助環境で各ネイティブ版の [同じ試験 PE](../tests/installer/SHA256SUMS) を実行。初回導入と起動、二重導入の拒否、起動 2・3 回目の終了 42・43、日本語の設定と削除を確認。Linux はさらに異なる承認用 PE での拒否と失敗時の巻き戻し、保存ファイルに含まれる PE のバイト一致を検査した。これはアプリとランタイムを起動し直す試験であり、OS 再起動や MSI の検証は含まない。

### ポインター入力

[6821377 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51939111188) と手元の全体試験で、左右に異なる ISA の [メモ](../tests/buttons/SHA256SUMS) を並べ、入れ替えて再試験した。初期表示、ファイルなし、「日本語」の保存と読込、「東京」の貼付を [10 枚の全画素](../tests/buttons/frames.sha256) で照合。押下中に他方へドラッグした場合と、切断した場合に保存を取り消す試験も通過した。Windows 補助環境ではこのマウス試験は行っていない。

### ブラウザー接続の通信試験

[48b4ea7 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51940159581) と手元で [通信試験](../tests/browser) が通過。入力の分割、接続の拒否・再開、古い識別子の拒否、同一メモ画面のハッシュを確認した。手元では通信試験を修正後 30 回連続で実行した。さらに開発環境で実際の JavaScript と模擬 DOM を使い、2 本の PE の「日本語」保存、切断、接続し直して読込までを 10 回確認した。ブラウザー本体・SSH 転送・顧客端末での操作は未検証。

### パイプの観測値

初版の [送受信 PE](../tests/pipes/SHA256SUMS) は [Windows 両補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51940491178) で終了 4・21。サーバーのフラグを 5 と予想したため、接続前にサーバーが終了し、相手が待機期限に達した。[別の観測 PE](../tests/pipeinfo/SHA256SUMS) でサーバー接続前・後・クライアントの 4 項目とエラー番号 4 個を [実測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51940685096) すると、両環境とも `13 64 64 1 / 13 64 64 1 / 12 64 64 1 / 535 231 121 233` だった。初版の不成立は負例として保存した。正常系の合格条件は、ローカル指定を含めた [別設定の送受信 PE](../tests/duplex/SHA256SUMS) の双方が検査を完了し、終了 0 になること。

[feca355 の送受信試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51941114083) では、Linux 仮想ホストごとにサーバーとクライアントの 4 組を同時に実行した。両 Windows 補助環境もそれぞれネイティブの送受信 PE が 0・0 で終了。日本語の部分読み取り、メッセージ境界、接続相手の ID、フラッシュと切断が通過した。

### スレッド間ストリーム

[341c502 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51941444825) は両 Linux 仮想ホストと Windows 補助環境で [同一の匿名・名前付きバイトパイプ試験](../tests/channel/SHA256SUMS) を通過した。読み取り待ちの間に別スレッドが書き込み、残りを読み出してから切断 109 を取得した。名前付きバイトパイプでは待機しないモードの 232 と返信を確認。手元の両 ISA で各 20 回繰り返した。

### バッファを確保する時期とメモリ

[341c502](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51941444825) と [fb6832a](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51941721852) の独立したチェックアウトで `tools/check` を実行した。後者で `tools/paired 変更前のディレクトリ .` を使い、手元の x86-64 gVisor で 2 つの実行順を交替させた。両 ISA、両最適化、ABC と zzzz の全件で出力・終了値が一致した。時間は CLI 生成から終了までの平均、メモリは各回のピーク RSS の平均。

| 条件 | 各版の件数 | 変更前 ms | 変更後 ms | 変更前 KiB | 変更後 KiB |
|---|---:|---:|---:|---:|---:|
| [全体試験と並行](buffers-busy.tsv) | 64 | 19.39 | 18.11 | 3934 | 4162 |
| [単独で 3 回、連番で記録](buffers.tsv) | 192 | 18.95 | 18.34 | 4044 | 4317 |

`llvm-size` で x64 の .bss は inchiki が 620812 → 292524 バイト、seat が 312574 → 35624 バイト。パイプ・描画・レジストリの領域を仲介側で分岐後に確保するため、ゲストの実行プロセスはその領域を持たない。この測定環境でピーク RSS は増えており、常駐量の削減効果は未確認。上記の差を物理ホストの性能見積もりには使わない。

### 親子の標準入出力

[cb51a6b の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51943258129) では [転送用の親 PE](../tests/redirect/SHA256SUMS) が [最初の合計計算 PE](../tests/pe/SHA256SUMS) を子に指定した。Linux 各仮想ホストで 4 組 × 2 設定 × 5 入力、Windows 補助環境それぞれで同一 ISA の親子 2 設定 × 13 入力が一致。手元でも Linux 40 件が通過した。親は 7 バイトずつ読み、標準入力と出力を別々のパイプに転送して子の終了値を返す。親子 2 本の PE は独立したアドレス空間で実行した。

[be7e457 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51943611689) で [ファイル位置を確認する親 PE](../tests/filechild/SHA256SUMS) も同じ件数を通過した。先頭 1 バイトを読み飛ばす入力と、親が先に書いた 1 バイトに子が追記する出力を指定した。両側の現在位置、全出力と子の終了値を確認した。

### 画面の転送量

[215e822 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51944622463) と手元の x86-64 上で [ボタンの試験](../tests/pointer) が作る 5 枚の保存画面を [順番に送信形式に変換](../tests/updates) した。左右の ISA を入れ替えた場合も同じ値。各画面を別の C コードで復号し全画素を比較した。

| 画面 | 初期 | ファイルなし | 保存 | 読込 | 貼付 | 計 |
|---|---:|---:|---:|---:|---:|---:|
| P6 バイト | 92174 | 92174 | 92174 | 92174 | 92174 | 460870 |
| 圧縮後バイト | 11657 | 493 | 1251 | 1202 | 1965 | 16568 |

試験用画像データと形式ヘッダーの合計は 96.4% 減。HTTP、SSH、入力、中間の再描画を含む回線全体の測定は未実施。手元でソケット試験を 15 回繰り返した。別途、開発用の模擬 DOM で実際の JavaScript に 10 種の分割長、打ち切り、不正な 8 パターン、無圧縮画像を入力して確認した。実ブラウザーでの比較は未検証。

### 手元の日本語 IME で確定した文字

[3d2ac28 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51945118716) の Linux 両環境と手元で、端末とブラウザーの通信経路から「日本語」を保存し、ゲストのローマ字変換で得た画面と全画素が一致した。手元では端末とブラウザーの通信試験を 10 回ずつ繰り返した。欠字 U+E000、Q、!、日 の [保存・再起動試験](../tests/composed) は x64 版で保存して ARM64 版で再読込し、欠字の外枠・内側の画素と元の UTF-16 バイト列を確認。端末とブラウザーからの入力は Windows 参照機での比較を含まない。

### メモリアクセス例外

[d730a4a の Windows 参照試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51945436521) で [両 ISA の PE](../tests/faults/SHA256SUMS) はそれぞれ補助環境で終了 0。変更前の手元では先頭のアクセス違反で終了 255。命令単位での拒否と例外の配送を実装後、両 PE で 3 種とも通過して終了 0 になった。再現は `tests/handlers`。

[648fed5 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51946321328) は成功。両 Linux 環境と手元の OCI インデックス 2 種の一致、コンソール 316 件と画面操作 30 件の記録も再照合した。

[ガードページの参照試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51946431788) は Windows 補助環境の両方で終了 0。初回読取、別ページの初回書込、再設定後の読取の順に、フラグ、引数数、操作、アドレス一致、現在の保護を観測した。3 回の組は順に `0 2 0 1 4`、`0 2 1 1 4`、`0 2 0 1 4` で初期保護は 260。手元でも実装前は終了 2、実装後は同じ [2 本の PE](../tests/guard/SHA256SUMS) で 16 値と終了 0 が一致した。命令取得とページをまたぐ書き込みは [ホスト単体試験](../tests/arena.c) で別に確認した。

[6c4c716 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51946798469) では Linux 2 環境と Windows 2 環境でガードページの 16 値が一致した。

### EXE と DLL のメモリ情報

[9f16430 の Windows 補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51946951725) と手元の両 ISA で [試験 EXE](../tests/dll/REGIONS.sha256) と [既存の math.dll](../tests/dll/SHA256SUMS) を使用。EXE ヘッダー、関数、定数、データ、DLL ヘッダー、DLL 関数、スタック、ヒープの順に、初期保護と現在の保護は `128 2 / 128 32 / 128 2 / 128 4 / 128 2 / 128 32 / 4 4 / 4 4` で一致した。両 ISA とも終了 0。手元で止まった x64 の PUNPCKLQDQ と ARM64 の BFI は命令単体の再現試験を追加した。再現は `tests/regions`。

[6ed38eb の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51947433927) では両 Linux と両 Windows の 16 値も一致。手元の同じコミットと合わせて 316 件、画面操作 30 件と OCI の照合も通過した。

### 2 プロセスでファイルを変更して再起動

[初回の Windows 記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51947652457) は両プロセス終了 0 の後に参照試験側のファイル照合で失敗した。ファイル名は「共同作業.bin」、[作成済みの PE](../tests/diskview/SHA256SUMS) が本文に出すのは U+5171 U+5408 と U+4F5C U+696D。試験側が本文の 2 文字目をファイル名と同じ「同」U+540C と誤っていた。PE は変更せず各プロセスが書いた 2 文字ずつを別々に照合するよう訂正した。

手元では `tests/diskviews` を 10 回反復。各回で同時に 4 組を起動し、1 回目は AB、プロセス順を交換した 2 回目は CD。各回で永続領域の最新世代を選びファイル名、長さ、本文、最終 4 バイトを照合した。別セッションにはそれぞれ別の永続領域を渡した。実際の顧客認可は未検証。

[af395fb の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51948002656) でファイルマッピングは両 Windows と両 Linux で成功。Windows の観測順は x64 で BA、CD、ARM64 で AB、CD。Windows の順序は起動したプロセスの並びである。Linux は標準出力に届いた順。手元との照合は 104 組と両 OCI で一致。

### 日本語の暦と時刻

[862a4fd の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51948252177) で明示した ja-JP の [45 項目](../tests/calendar/records.tsv) は両 ISA で一致した。手元では ARM64 版と、MOVSXD と 16 ビット即値 MOV の未対応を修正した x64 版が両方とも一致。再現は `tests/japanese`。出力は UTF-8 の 1 行 1 項目で、先頭が ! の行は最終エラーの 4 桁表記。曜日、うるう年、元年表記、時刻部分の無視、不正な日付も含む。

最初の観測用 [calendar](../tests/calendar/client.c) では [LocalFileTimeToFileTime](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-localfiletimetofiletime) に同一アドレスを渡した。両補助環境で動作したものの、公開仕様では別々の領域を要求する。[独立した試験](../tests/timezone/client.c) では別の領域を使用し、同じ UTC 時刻が時差により令和元年または平成 31 年になることを検査する。手元で両 PE とも終了 0。[単体試験](../tests/dates.c) は 1601 年から 30827 年の最終日まで全 10,674,942 日の日付・曜日と 23 時 59 分 59 秒 999 ミリ秒への変換を検査した。

[b66cde2 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51949061725) で日本語の 45 項目と独立した時差試験は両 Windows と両 Linux で成功した。手元の記録と合わせて 104 組、コンソール 316 件、画面操作 30 件と両 OCI の照合も通過した。

### 部分再描画

[8dd23ae の Windows 補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51949306449) は x64 と ARM64 でともに終了 0。手元では [両 PE](../tests/paint/SHA256SUMS) の BeginPaint が未対応だった。実装時に ARM64 で確認した CMEQ、MVN、UMAXV は [NEON の再現試験](../tests/parallel.c) を追加した。手元で `tests/repaint` は単独、両 ISA 同時起動、左右の入れ替えに成功。各組の最終フレームで全 30,720 画素を独立に照合した。Windows はゲスト内の通知と指定画素の検査まで。領域の加減算は [単体試験](../tests/dirty.c) で 862 操作の各段階を画素別の結果と照合した。

[6ff98b9 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51949712750) では両 Linux の描画試験も成功。手元と CI の 104 組、コンソール 316 件、画面操作 30 件と OCI の再照合に成功した。

### 2 プロセス間のウィンドウ通信

[a50ea3c の Windows 補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51950002360) では [同じ ISA の 2 プロセス](../tests/copydata/SHA256SUMS) が x64、ARM64 とも終了 0。手元で最初に停止した FindWindowW などを実装した。Linux x86-64 で `tests/deskmail` を実行し、同一名の 4 組を同時起動した。各組で日本語の文字列「東京から大阪へ」、タイトル変更、64 ビットの返信値、投稿時の送信状態をゲストが確認した。ホストで最初の受信側の描画と返信後の両側の描画を各 30,720 画素比較した。[仲介の単体試験](../tests/mailbox.c) は他者のハンドルを使った偽装、誤った返信、サイズ上限、循環、受信側の終了を検証する。

[18a8beb の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51950704644) で Linux 2 環境と Windows 2 環境の通信試験が成功した。手元も含む既存 316 件、操作時の測定 30 件と OCI のハッシュを照合した。

### クリティカルセクション、SRW ロック、条件変数

[ad6a7ad の Windows 補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51950918307) で [4 スレッドの試験 PE](../tests/locks/SHA256SUMS) は両方とも終了 0。実装前は両 ISA とも AcquireSRWLockExclusive の解決で停止した。手元では実装後に `build/inchiki --session tests/locks/{x86_64,aarch64}.exe` を 32 回反復し、すべて終了 0。[単体試験](../tests/localwait.c) では別スレッドがロックを保持したまま期限を過ぎた場合、再取得後に ERROR_TIMEOUT が記録されることも確認した。

[4ff7d22 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51951256366) が両 Linux と Windows 補助環境で成功。手元との記録照合、通常用と試験用の OCI の一致も確認した。

### 起動時の保護と測定

ダンプを禁止した実行では外部測定器が [smaps](https://man7.org/linux/man-pages/man5/proc_pid_smaps.5.html) を開けない場合がある。各プロセスの RSS を [status の VmRSS](https://man7.org/linux/man-pages/man5/proc_pid_status.5.html) から取得した場合はカーネルの近似値であり、PSS は空欄とする。全プロセス分がそろわない欄も空欄。起動時の CPU 時間は引き続き未測定。フィルタの拒否試験、既存の 8 並列、再接続、ブラウザー、確定文字、壊れた PE は手元で通過した。

[7dd3ab0 の Linux 両 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51951784672) は通常試験の後、Pod 用試験器の PE 読み込みに失敗した。入力の FD も早期に閉じていたためである。[再現試験](../tests/isolation) ではパスを削除済みの自作 PE を開いた FD で渡し、修正前のエラー 2 と修正後の出力・終了値 198 を確認した。手元で修正後の Pod 用試験器は 2 列各 44 件を通過した。

手元の `tests/tenants` では [固定した 2 種の PE](../tests/tenant/SHA256SUMS) の 8 セッションが各 2 回、別セッションのファイル・HKCU・イベント・ミューテックス・共有ページ・名前付きパイプの参照でエラー 2 を返し、自分の値だけを読み出した。2 回目は ISA を交換した。これは Linux 内の仮想資源とテスト用保存先の結果であり、実顧客の識別や Pod ごとの通信拒否は未検証。

[7ab58cc の再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51952126191) で両 Linux の Pod 用試験器とセッション間の参照拒否は成功。手元を含むコンソール 316 件、デスクトップ 30 件と両 OCI を照合した。

### アドレス待機と初期化の再試行

[7fb918c の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51952368104) は両 ISA で [16 個の観測値](../tests/once/client.c) が一致した。未開始での確認、競合する非同期完了はともに失敗とエラー 31、失敗したコールバックのエラーは 4312、成功までの呼出回数は 2。手元は最初に InitOnceBeginInitialize で停止。実装後の ARM64 で `lsl x8, x20, x8` の未対応を検出し、[単体試験](../tests/bits.c) でこれと 64 ビット ASR の符号の誤りを再現した。修正後はシフト 4 種 1,536 通りの独立計算に一致し、`tests/initialize` の 16 回すべてで両 ISA の観測値が Windows と一致した。

[71b9656 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51952807538) でアドレス待機と初期化を両 Linux と両 Windows で再確認した。手元との既存記録 316 件、30 件と両 OCI の照合も通過した。

### DLL から別の DLL を呼ぶ場合

[最初の Windows 実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51953077365) は両 CPU とも `aAbBcMjJiIkgGfFh`、終了 31。子スレッドでも依存先が先に初期化されるという試験側の想定が外れた。元の [chain.exe と relay.dll](../tests/modules/CHAIN.sha256) を固定し、同じ [ibhelper.dll](../tests/modules/SHA256SUMS) と実行する [visits.exe](../tests/modules/VISITS.sha256) を追加した。[2 回目の Windows 実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51953360644) では後者が両 CPU で `aAbBcVjJiIk1eEdDlXjJiIk1eEdDlYgGfFh`、終了 0。数字 1 は relay 側の TLS が 201 であることを表す。手元の `tests/chains` は 2 ISA × 提示順 2 通りで各 PE の記録と終了値が一致し、不正な組合せと転送先も各 ISA で 10 通り拒否した。

[4818286 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51953850526) で両 Linux の両ゲストについて DLL 通知と失敗例が通過。両 Windows 補助環境の通知列も一致した。手元を合わせたコンソール 316 件、デスクトップ 30 件と両 OCI の照合も通過した。

### 関数名と公開表からの動的検索

[固定した PE](../tests/resolver/SHA256SUMS) を [638dacb の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51954081588) で実行し、両 ISA とも無出力、終了 0。手元の x86-64 Linux でも同じ。取得した関数を呼び出し、所有モジュールと VirtualQuery、ntdll の PE 表を照合する。[単体試験](../tests/systems.c) では、全ユーザー向けモジュールの両 ISA の入口を実行し、公開表の順序、参照権限、CP932 の日本語名、解放後の拒否を検査した。純正 DLL バイト列の一致は試験に含まない。

[30793c4 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51954785735) は動的関数検索を両 Linux と両 Windows 補助環境で再確認した。手元との比較では共通入力 104 組、コンソール記録 316 件、デスクトップ記録 30 件、両 OCI が一致した。

### 現在のプロセスのモジュール一覧

[986f01f の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51954943639) と手元の x86-64 Linux で [同一の PE](../tests/loaded/SHA256SUMS) が両 ISA とも無出力、終了 0。`build/inchiki tests/loaded/aarch64.exe` などで再現できる。EXE、ntdll、kernel32 と追加した user32 のモジュール情報を公開フィールドと照合し、参照解放後に EXE を再確認した。独立した単体試験では一覧を 3、4、3 件と変化させ、ゲスト内のリストを破損させても列挙結果を変更できないことを確認した。

[78f63fd の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51955269972) は両 Linux の 4 セルと両 Windows 補助環境で列挙を再確認した。手元と CI のコンソール 316 件、デスクトップ 30 件と両 OCI も照合済み。

### トップレベル例外フィルター

[最初の Windows 観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51955438739) は両 CPU とも最初の未処理例外 0xe1240201 で終了し、正常終了という試験の想定を外れた。[同じ自作ソース](../tests/filters/client.c) で非リーフ関数の [巻き戻し表を生成した構成](../tests/resumed/SHA256SUMS) を加え、[8b1828c](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51955613273) で両方を再確認した。巻き戻し表がある場合は各 ISA とも終了 0。例外ハンドラーを 1、フィルターを 7、前後の続行ハンドラーを 2 と 3 に割り当てると、呼出順は 123、1723、12、172、73。手元の Linux でも両ゲストで全 16 値が一致した。[表のない構成](../tests/filters/SHA256SUMS) は元の例外コードを診断に出し、シェルは下位 8 ビットの 1 を返す。再現は `tests/handlers`。

[828df3c の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51955927434) で、表の有無に応じた上記 2 結果を両 Linux と両 Windows で確認。コンソール 316 件、デスクトップ 30 件、両 OCI の照合も通過した。

### C の例外フィルターと終了処理

[固定した PE](../tests/seh/SHA256SUMS) を [f5dd945 の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51956129702) と手元の Linux で実行した。両 ISA とも [16 値](../tests/handlers) が一致し終了 0。通常続行 1329、外側で捕捉 1346、内側で捕捉 1345 をそれぞれ 2 回記録した。読み取り不可の自作ページから発生する 0xc0000005 を捕捉し、解放と正常読み取りにも成功した。例外表の範囲、件数、分岐先、コールバック等を壊した [各 ISA 7 例](../tests/negative) は実行前に拒否した。

[a8867e2 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51956660210) は両 Linux の 4 セルと両 Windows 補助環境で C の例外記録が一致した。手元との比較ではコンソール 316 件、デスクトップ 30 件、両 OCI も照合済み。

### スタック上のレジスター保存位置

[97cc283 の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51956801514) の [各 ISA の記録](../tests/walk/records.tsv) を手元の Linux と比較した。種類 0〜3 の順に各 4 値で、ハンドラー RVA、データ RVA、復元前 SP からのフレームの差、保存位置が返ったレジスターのビット列。x64 は種類 0 の時だけハンドラーとデータが 0、ARM64 は 4 回とも同じハンドラー。アドレスを相対化した 16 値が各 ISA で一致し終了 0。実行は `tests/handlers`。

[d71ed19 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51957193172) で両 Linux と Windows 補助環境の戻り値、手元とのコンソール 316 件、デスクトップ 30 件と両 OCI を照合済み。

### 単精度・倍精度と混在引数

[自作 PE](../tests/real/SHA256SUMS) を [a3bda0c の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51957368565) で実行した。最初の Windows x64 ジョブでは先行の diskview が段階 12 でタイムアウトした。再試行で通過したが原因は未特定。次回から同時に起動した両プロセスの開始時刻差と終了値、出力を失敗時に記録する。

[計算プログラム](../tests/real/client.c) は整数と倍精度が混在する 5 引数の呼出し、各精度の四則演算、変換、最小非正規数、ゼロ除算と NaN の比較を行う。手元 Linux の両ゲストで Windows の各 CPU と同じ 16 値を確認、終了 0。実行は `tests/reals`。期待値は [Linux 側](../tests/reals) と [Windows 側](../tests/reference.ps1) にあり、ランタイムには渡さない。

[bf52896 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51959193940) で、両 Linux の両ゲストと Windows 補助環境の各 ISA で浮動小数点演算の 16 値を確認した。

[スレッドと例外をまたぐ PE](../tests/rounds/client.c) は子スレッドで負方向に丸め、親は正方向の設定で RaiseException を呼び出す。ハンドラーでゼロ方向に変更し、復帰後に読み出す。[e95e827 の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51959348618) の先頭 4 値は x64 が 0、256、514、3、ARM64 が 0、512、257、3。丸め制御ビットの割り当てが逆で、ベクトル演算の残り 12 値は共通。手元で ARM64 の FADD V0.4S が停止したため再現試験を加え、修正後は [両 ISA の実測値](../tests/rounds/records.tsv) と全項目が一致した。再現は `tests/reals`。

[3929b5b の検査](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51959718216) と [23c8759](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51959872703) では、実装済みの FADD V0.4S を拒否する旧試験が両 Linux で失敗した。先頭を置換した命令自体は実行され、次の命令でスタック参照が範囲外になった。同じ 0x4e20d400 の先頭・末尾レーンを [演算試験](../tests/floatops.c) に追加し、[拒否試験](../tests/negative) は Q=0、sz=1 の予約形式と両 ISA の未対応トラップ設定に変更した。

### 環境変数と子プロセス

[23c8759 の Windows 補助環境の 2 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51959872703) では、親から継承、UTF-16 指定、ANSI 指定の [3 構成の両 PE](../tests/variables/SHA256SUMS) が成功した。Linux ジョブで起きた旧 FADD 試験の失敗は上記のとおり。未定義の変数は取得時に 203、削除時には成功して直前の値を保持し、名前に等号を含む場合は 87。日本語 3 文字の値の必要容量は 4、読み出した長さは 3。展開は再帰せず、未知の名前が残った。

手元の `tests/varmatrix` は、呼出元と子をそれぞれ x64 と ARM64 に切替え、3 構成で計 12 通りが全 16 値で一致した。Linux 側に同名のダミー変数を設定した状態で親には未定義、保留中に親が変更しても子は生成時の値、再開した子が変更しても親は以前の値を保持した。[単体試験](../tests/envunit.c) では容量超過時の値の保持、複製を誤った API で解放した場合、CP932 のバイト数、破損した終端を検査する。英語 Windows では GetACP が 932 の場合に限る検査を通らないため、日本語環境での確認が別途必要。

[5e17123](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51960122060) と [c0a5561](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51960438155) は全ジョブ成功。各コミットの手元の結果と CI でコンソール 316 件、デスクトップ 30 件、両 OCI を照合した。後者は両 Linux で親子の環境変数の 12 通りも検査済み。

### 日本語フォルダーへの保存と再起動

[初回の Windows 試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51960736613) は両 ISA で段階 2 で終了。容量照会と実際の文字数の差を常に 1 と仮定していた。[追加の測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51960955224) では `.\資料\仮\..\保存\記録 A.TxT` に対する GetFullPathNameW の必要容量は作業ディレクトリの長さに 23 を加えた値。正規化後の文字数は 15 だけ長く、ファイル名の開始位置は 7 だけ後ろ。正規化後の文字数に 1 を加えたバッファでも容量照会と同じ戻り値だった。元の PE は終了 2 を確認する差分試験として保持した。

[実行試験](../tests/dirwalk) で手元の両ゲストについて容量、保存、再読込の各 16 項目が Windows 補助環境の値と一致。保存側と読込側の ISA の 4 組で、初回のコピーと移動、次回のデータ・明示した時刻・検索結果の確認、削除後の再作成が通った。列挙の終端は 18、空でないフォルダーの削除は 145。チェックサムが正しい不正レコード 6 例を拒否し、旧形式の訪問回数 17 を 18、19 と更新できた。時刻追加で保存位置を読み違えた共有ファイル・インストーラー・IME 試験は新しいフラグと位置を明示して、保存した実データを再照合した。

[bd98c3d](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51961605801) では 4 ジョブが成功し、Windows の各 ISA と両 Linux の両ゲストの容量照会、フォルダーの初回保存と再読込が一致した。

### 継承と明示指定した作業ディレクトリ

[cef678f の Windows 補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51961791760) で両 CPU とも継承、W 版で指定、A 版で指定の 3 構成が正常終了した。手元の `tests/workdirs` では各構成について親と子の ISA を切り替えた計 12 組で、子が生成時の作業ディレクトリに書き、親が別のフォルダーから FindFirstFileExA で名前・データ長を読み、削除できた。OS の ANSI コードページが違うため共通の観測値には ASCII の名前を採用した。[仲介側の検査](../tests/child.c) は不正な名前、存在しない指定先、ハンドル継承前の失敗、副作用と起動保留中の削除を検証する。

### 1024×384 の日本語メモ

[7c3a139 の試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51964901849) で x86-64 と ARM64 の Linux CI 仮想環境はそれぞれ左右 2 配置を完走した。[メモ](../tests/folio/SHA256SUMS)で 48 種類の画面、競合、押下中の切断と再接続、終了後の 2 ファイルの内容と再起動後の再読込を確認。Web との接続は Unix ソケット内。手元の x86-64 では JavaScript を模擬 DOM と実際のソケットにつないだ補助確認も行った。物理 Linux、実ブラウザーと SSH を含む操作、対象の日本語版 Windows の描画は未検証。

### 操作用 PE からの再読込

[13ae2c8](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51965464238) では各 Linux CI が操作側 2 ISA × メモ側 2 ISA を完走し、補助 Windows の x64 と ARM64 は対応する操作用 PE とメモを実行した。いずれも 1 回目は「東京の予定」と「後三時」の 2 行、再起動後は 2 行目の末尾に「に出発日本。」を追加。文字コード、署名、改行とファイル末尾を確認した。Windows の 2 工程とも制御側と GUI は終了値 0。Windows のフォントと画面全体の一致は判定していない。

この回の x86-64 Linux CI は後続の 2 セッション計測で接続に失敗し、実行全体の合格には含めなかった。ソケット名の有無を使った起動待ちには [bind](https://man7.org/linux/man-pages/man2/bind.2.html) と [listen](https://man7.org/linux/man-pages/man2/listen.2.html) の間に [connect](https://man7.org/linux/man-pages/man2/connect.2.html) が先に進む競合がある。Linux man-pages 6.20 を参照し、`seat --notify serve` で listen が完了したときに標準出力へ R と改行を 1 度送るよう変更した。起動時間の計測ではその後に左右の初期画面を受け取る。

`tools/profile --folio` は文机を左右に配置し、1 セッション 32 回、新規ボタンの押下・解放を 1 組ずつ左右交互に送る。ポインターの入力開始から応答画面の全画素を受け、ボタンの色が切り替わったことを検査するまでを計る。外部ネットワーク、Web デコードと表示機器はこの応答時間に含まれない。接続待機、操作、切断待機、再接続の CPU とメモリは小画面と同じ計測方法。単独・2 セッション同時を別々に記録する。

`tools/profile --kanban` は仲介・中継と x64 2 本、ARM64 2 本の計 6 プロセスを 1 セッションとして集計する。測定前に「文」を入力し、左右の欄を順にクリックしてカードを 32 回移す。操作時間は送信直前から移動先にカードが出て他の 3 欄が空になった画面を受け取るまで。2 セッションでは双方に送ってから受信順を交互に変える。最初の表示、接続・切断中の各 500 ms、再接続を分け、終了後に別の検査プログラムで 3 列目の 1 件、ID、文字、残りの空き領域を確認する。外部回線とブラウザー描画の待ち時間は含まない。

[8a359d3 の再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51965905809) は手元と両 Linux CI および 2 種類の Windows 補助環境で成功した。コンソール 316 件、デスクトップ 60 件、共通入力 104 組と両 OCI の一致を `tools/collect` で検査した。内部転送量を削減する前の測定。

### 「文机」の内部転送と描画

[d111d83 の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51966936386) と手元でコンソール 316 件、デスクトップ 60 件、OCI 2 種が一致した。CI の 1 セッションの操作 p50 は x86-64 で 2.870 ms、ARM64 で 2.219 ms。8a359d3 の 2.297 ms と 2.333 ms から両ホストの CPU 表示が変わったため、この差から転送変更の効果は断定できない。

[同じ手元環境での追加測定](rows-local.tsv) は、両コミットを別ディレクトリに用意し、それぞれ `tools/host && tools/unit` 完了後に `tools/profile --folio` を 旧・新・新・旧 の順で 2 周した。各回の p50 の範囲は 1 セッションで旧 17.35〜22.47 ms、新 18.01〜20.29 ms。測定前にホストの再ビルドと重なって起動に失敗した試行は破棄し、全組を取り直した。転送量は `tests/rowstream` で別に検査できる。

[579a802](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51967802178) で描画命令の転送、文字幅の計算と矩形処理を変更した。上と同じ手順の[手元の再測定](draw-local.tsv)は d111d83 と 579a802 の順で比較。1 セッションの各 32 イベントで p50 の範囲は 16.21〜17.25 ms から 6.12〜6.98 ms、CPU は 58〜61 ticks から 19〜25 ticks。2 セッションでは同じ順に 15.58〜18.40 ms と 5.55〜7.10 ms、112〜142 ticks と 31〜50 ticks だった。CI の新しい版の 1 セッションは x86-64 で 0.759 ms、ARM64 で 0.791 ms。手元と CI のコンソール 316 件、デスクトップ 60 件、OCI 2 種の照合も成功した。

### メモリ DC とビットマップ

[97122fc](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51968009388) で [raster](../tests/raster/client.c) の同じ 64 項目を Windows 補助機の x64 と ARM64 から取得した。[観測値](../tests/raster/observed.txt) は両方で一致。`tests/bitmaps` が Linux で同じ [PE](../tests/raster/SHA256SUMS) の出力を検査する。手元では ARM64 の `0x1400012b8` にある `REV64 V0.2S,V0.2S` で停止したため [単体試験](../tests/parallel.c) で再現し、修正後に両 PE で 64 項目が一致した。実際のディスプレイや顧客データを読まない試験である。

[画面への転送](../tests/blit/client.c) は両 PE が最初の BitBlt で終了値 14 を返すところから始めた。手元では [tests/blitting](../tests/blitting) で単独の読戻し、両 ISA の左右入替え、各回の最終 30,720 画素の RGB を確認した。背景と画像の色を ISA ごとに変え、穴のあるクリップ、3 バイトの行末余白、重なる領域、反転、個々の画素も別計算で検査した。仲介単体でも不正なサイズ、別の表示領域に及ぶ転送、所有者範囲外を拒否した。

[6fa633f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51968871159) の 64 項目と、[1ef1f3f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51969204240) のメモリと画面の転送は、手元、両 Linux、両方の同一 ISA Windows 補助機で成功した。各コミットでコンソール 316 件、デスクトップ 60 件、両 OCI を照合済み。画面全体の RGB 照合は Linux のみで、Windows では PE が読んだ画素と戻り値を検査した。

### 対話入力を続けたときの制限

手元で既定の「文机」に 1 文字ずつ確定入力すると、175 回の描画を確認後、960 文字に届く前に 100 万命令で停止した。対話指定で [tests/sustain](../tests/sustain) を実行し、左 x64 に「日本語A」、右 ARM64 に「東京B。」を 240 回ずつ入力した。両方の描画を待ってから次の 1 文字を送った。手元の開発ビルドで 1,926 回の画面更新を確認し、保存後に新しいプロセスで両ファイルの各 1,922 バイトを照合した。所要時間 11.55 秒は起動・終了・検査を含む 1 回の標本。ブラウザーや SSH の遅延は含まない。

[6eed950 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51969932814) でも Linux の両 CPU で 1,926 回の更新と保存内容が一致した。同じコミットの手元の結果と合わせてコンソール 316 件、デスクトップ 60 件と両 OCI のダイジェストを検査した。

### 管理端末への画面転送

手元で [tests/tunnel](../tests/tunnel) を 8 回実行。毎回、小画面 P6 の 92,174 バイトに対して初回 3,537 バイト、左側の色の変更 273 バイトの IB データがパイプを通った。送信プロセスを停止して再接続し、切断前の全画素と一致した。`tests/folio-ui tunnel` では 1024 × 384 の画面を左右の配置ごとに 24 枚、計 48 枚照合した。いずれも同じ Linux 内の試験で、ネットワーク分の転送量を含まない。

[e3a6f3d の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51971296568) では両 Linux で直接接続、中継、切断、保存再開と Pod 定義の検査を通過した。小画面で 3,537 バイトと 273 バイトを再現し、手元と合わせコンソール 316 件、デスクトップ 60 件、両 OCI を照合した。

### NT と Win32 の間でのファイル共有

[5b71b9b での Windows 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51971546688) で、ARM64 の Windows 11 25H2 26200.10251 en-US、x64 の Windows Server 2025 26100.34034 en-US とも [80 項目](../tests/ntfile/observed.txt) が一致した。試験は名前の長さを超えた位置に `!` を置き、「手紙.Txt」を NT 側から作成、Win32 側で大文字小文字の異なる「手紙.txt」を開き直す。共有拒否、指定位置と末尾への書き込み、現在位置、部分読み取り、EOF、切り詰め、再作成、2 度目の閉鎖、削除を含む。

手元の実装では初回に `NtClose` の未対応、次に既存の標準出力が 320 バイト中 256 バイトしか転送しない問題が出た。分割書き込みを行い、入力の短い読み取りは維持した。Windows でファイル末尾の読み取りが IO_STATUS_BLOCK の Status を 0xc0000011、Information を 0 に変えることを確認して反映し、両 PE が 80 項目を満たした。厳密な対象ビルドと NTFS の物理割当量は未比較。

[42bf9f3 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51972147410) で Linux の両 CPU × 両 PE と補助 Windows の両 CPU の計 6 記録を照合した。ファイル試験の全項目が一致した。

### NT の同期と待機

[de1cb08 の Windows 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51972352302) の両 CPU で [同じ 82 項目](../tests/ntsync/observed.txt) が得られた。格納領域は 96 個の 32 ビット整数で、未使用部分と末尾の有効項目数を含む。手元では x64、ARM64 を各 5 回実行して一致。初期状態、失敗した全待機でのシグナル保持、自動・手動のリセット、セマフォの上限、待機・変更権限、閉鎖後の利用、期限切れ、別スレッドの通知と終了値、エラー変換を検査した。実時間の誤差や APC の順序は比較していない。

[2d1dec4 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51972780474) で Linux の両 CPU × 両 PE と補助 Windows の両 CPU の計 6 記録が一致した。手元と合わせコンソール 316 件、デスクトップ 60 件、両 OCI を検査した。

### 名前付き同期と標準入出力

[8cf2d54](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51973042139) で同期の 70 項目は両 Windows とも [同じ記録](../tests/syncex/observed.txt) になった。英語版では ASCII 名を使用する。手元では CP932 の「日」を付加し、同じオブジェクトを A/W から操作できた。手元の 2 本の PE は通知後に待機し、別スレッドの終了値 73 を観測した。

同じ実行で、Windows の標準入力への同期 1 バイトと続く非同期 8,449 バイトの送信を検査した。終了値 0、受信長 8,450 にもかかわらず比較に失敗した。[b3b5348 の診断](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51973243248) は両 CPU で最初の出力が入力の 2 バイト目から始まることを示した。Windows の試験器で各書き込み後に [Flush](https://learn.microsoft.com/en-us/dotnet/api/system.io.filestream.flush?view=net-10.0) を追加した。PE の変更はない。Linux は [tests/stream-io](../tests/stream-io) で分割したパイプと通常ファイルを両方照合する。

[56510b3 の再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51973363579) の Windows x64 で全バイトの一致を確認した。

同じ再試験で Windows ARM64 でも全バイトが一致した。[da386a0](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51973766061) の Linux 両 CPU × 両 PE と補助 Windows 2 環境で同期の 70 項目が一致し、大きな標準入出力も通過した。

### セッションに保存した 16,513 バイトの文書

[c2ea4c3 の補助 Windows](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51973956989) で両 CPU とも 1 回目に同じ長さのファイルを 2 件確認、2 回目の起動で照合して削除した。手元では初めに両 PE が 12,293 バイトの WriteFile で終了値 10 になった。実装後、[tests/large-files](../tests/large-files) で両 PE の書込側 × 読込側の 4 組すべてを 2 往復し、途中の NT 書き込み、マップ中の別ファイルの拡張、元ファイルと控えの全バイト、切り詰めと再拡張、終了後の削除を照合した。保存形式ごとの破損は [tests/dirwalk](../tests/dirwalk)、容量超過は [tests/contents.c](../tests/contents.c) に含めた。

### インストール先からのデスクトップ起動

[666f479](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51975280750) で手元と両 Linux CI が [同じ 2 本のインストーラー](../tests/package/SHA256SUMS) を実行しました。既存ファイルを残す処理、インストール失敗時の取り消し、再実行と削除を両補助 Windows でも確認しました。Linux では CRC を付け直した 1 バイトの変更による起動拒否、保存先からの同時起動、[左右 2 配置の計 48 枚](../tests/folio/frames.sha256)、再起動と削除後の 2 文書の内容も確認しました。Windows での画素比較は未検証です。

[dfecd9b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51975721079) で両 Linux CI が Pod 設定から取り出したインストーラーの両版で初期化と再開を検査しました。Pod の稼働は未検証です。

### NT と Win32 で共有するメモリ

- [686e34c](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51976143401) の Linux CI の 4 通りと Windows 補助機の同一 ISA 2 通りで [95 項目](../tests/ntmem/observed.txt) を照合しました。失敗した範囲の保護変更で以前の保護を受け取る変数に 1 を書く動作を [単体試験](../tests/arena.c) にも残しました。
- [55d05b6](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51976373081) で両 Windows 補助機が [共有領域の 85 項目](../tests/ntviews/observed.txt) で一致しました。匿名領域、名前付き領域、通常ファイルで別々にビューの寿命と権限を観測しました。2 種類とも 96 個の 32 ビット値に詰めています。最後の値が観測数、間の未使用欄はゼロです。

[338f0b4](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51976879411) の Linux CI 4 通り、手元 2 通り、両 Windows 補助機で共有領域の全 85 項目が一致しました。Linux の単体試験では、CP932 と UTF-16 で同じ「日本」という名前を開き、指定アドレスの競合を拒否し、最大 64 KiB の再利用時に全バイトがゼロであることも検査しました。

### システム情報

[61162b7](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51977181518) の補助 Windows の [x64 記録](../tests/platform/x86_64.txt) と [ARM64 記録](../tests/platform/aarch64.txt) を別々に保存しました。71 項目を観測し、固定長の最終欄に件数を入れています。CPU 数や絶対アドレスが機種で変わる項目は値の関係を検査します。手元では各 PE が各機種の記録と一致しました。

[5e65082](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51977725340) で両 Linux CI の 4 通りと両 Windows 補助機でも 71 項目が一致しました。

### キー状態とメッセージ順

[6b3c9db](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51977947827) で両 Windows 補助機から [85 項目](../tests/keymap/observed.txt) を採取しました。押下状態の SHORT は 0xff80、矢印の VK_TO_VSC_EX は下位バイトのみでした。各スレッドで以前の状態を復元します。手元の 2 通りでも一致しました。[入力試験](../tests/key-input) は Linux 用で、同時に起動した 2 個の PE で Ctrl+Shift+C、Shift+A、左矢印、両方向のホイールを左右入れ替えて検査します。

[6855b75](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51979226175) で両 Linux CI の 4 通りと両 Windows 補助機でキー状態と変換の全 85 項目が一致しました。両 Linux CI では入力試験も通過。手元のキー操作版では [48 枚](../tests/folio/frames.sha256) のハッシュと 2 文書の再起動後の内容が従来版と一致しました。JavaScript は模擬 DOM と実際の Unix ソケットでの追加試験まで。実ブラウザーや物理キーボードは未検証です。

[00e0414](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51980280653) の両 Linux CI でも、文机のショートカット、スクロールと再起動の試験を通過しました。

### 動的な DLL の寿命

[b3a243f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51980530202) で両 Windows 補助機の [同じ EXE と DLL](../tests/dynamic/SHA256SUMS) から `cWaAbBjJiIkTeEdDlXgGfFYaAnNmMfFZaAbBgGfFRaASf!Fh` と終了値 0 を観測しました。手元でも両 ISA で DLL の指定順 6 通りすべてが一致しました。`Y` と `Z` の間は失敗した初期化の取り消し、`!` はプロセス終了時の予約引数が非 NULL だったことを示します。単体試験では、DLL を取り外した後にも ARM64 の排他予約が残る状態を再現し、失効を検査するようにしました。

[363a958](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51981729133) で両 Linux CI と両 Windows 補助機も上の通知列で一致しました。Linux では指定外の DLL が EXE の隣に存在しても使用されず、動的に指定した DLL と静的な依存先を合わせた 4 本でも未使用の DLL に通知しませんでした。

### PE の文字列とデータ

[6105b91](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51982068928) から両 Windows 補助機で同一の [91 項目](../tests/resources/observed.txt) を採取。手元でも両 ISA が一致しました。テーブル内の空欄と未登録のブロックはともに文字数 0、出力先の先頭 0 ですが、前者は最終エラーを維持し後者は 1814 となりました。英語の補助環境では明示的な日本語と英語の入力、言語中立の文字列を比較し、CP932 の日本語への変換はこの照合に含めていません。手元の [破損試験](../tests/negative) は 16 箇所を ISA ごとに変えて起動前の拒否を確認しました。

[0333fb6](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51982637713) で 4 通りの Linux CI と 2 通りの Windows 補助環境でリソース 91 項目が一致しました。

### ファイルの版情報

[d4a5666](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51982840425) の両 Windows 補助機と手元で [87 項目](../tests/fileversion/observed.txt) が一致しました。試験用のファイル版 3.1.4.15 と製品版 2.7.18.28、翻訳表の日本語と英語、文字列の内容と位置を含みます。568 バイトの元データで要求されたバッファーは 1,140 バイトでした。

[80b6e3b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51983221662) の両 Windows 補助機は [18 種類のサイズと 5 種類の検索パス](../tests/versionbounds/observed.txt) でも一致。手元では短縮されたサイズだけを有効と考えていたため、128 バイトのバッファーの 61〜92 バイト目に差が出ました。値を持たない親項目には終端 NUL のアドレスが返ります。

[6ed0e57](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51983579960) と [d3a3ef0](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51983701136) で、書き込みと成功の境界はそれぞれ 92 と 96 バイトでした。両補助機と手元で 0〜132 バイトの [81 項目](../tests/versionedge/observed.txt) および異なる長さ 4 組の [全 384 バイト](../tests/versionbytes/observed.txt) が一致しました。`tests/native-entrypoints` で再現できます。

### アプリの宣言で変わる版番号

[b0bcb37](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51983931610) で、Windows Server x64 はビルド 26100、Windows 11 ARM64 は 26200 を返しました。製品種別は順に 3 と 1、スイートは 400 と 256。各機で版の比較、サービスパック、戻り値と最終エラーも検査します。実際の OS に依存する値は [Win32_OperatingSystem](https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-operatingsystem) から独立に取得します。[b4b53a7](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51985828145) で ARM64 のクライアント機では CIM が 272、ユーザーモードの RtlGetVersion が 256 を返し、初回の検査が失敗しました。クライアントの場合は CIM のビット 0x10 を除いた値を期待し、サーバーでは全ビットを比較します。

| EXE の宣言 | 補助 Windows の GetVersionExW | ランタイム | ランタイムの RtlGetVersion |
|---|---|---|---|
| [対応宣言なし](../tests/osversion/classic.txt) | 6.2.9200 | 6.2.9200 | 10.0.26300 |
| [8.1](../tests/vercheck/observed.txt) | 6.3.9600 | 6.3.9600 | 10.0.26300 |
| [10 と 11](../tests/osversion/current.txt) | 10.0.26100 と 10.0.26200 | 10.0.26300 | 10.0.26300 |

[2be2117](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51984469115) で、283 バイトと申告した十分な領域に対し、Win32 は書かずにエラー 122、NT は基本項目だけを書きました。文字列末尾の余白と予約バイトの差も検査しています。[1504cc3](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51984765444) は [31 組の比較と条件ビット](../tests/vermasks/client.c) が対象です。厳密な日本語版の結果は未検証です。

[caf1a8e](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51985033716) の手動マスク、[a715d07](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51985347790) の API 出力を使う比較は各 384 通り。[1baa5d7](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51985450088) では単一フィールドを変えました。これらの両補助 Windows と手元の両 PE で出力が一致しました。

### ウィンドウの位置と状態

[d9f302b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51986073720) で [位置の 92 項目](../tests/placement/observed.txt)、[bef7a55](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51986858845) で [状態の 94 項目](../tests/windowstate/observed.txt) を Windows Server x64 と Windows 11 ARM64 で取得。手元の x64 PE と ARM64 PE の結果と一致。`tests/native-entrypoints` に両方を含めました。

生成時の座標は (31, 37)、128 × 72。変更前の通知でアプリが (52, 29)、88 × 67 を修正し、最終位置は (47, 31)、92 × 67 でした。変更後の通知をアプリが処理して既定手続きを呼ばない場合、移動とサイズの追加通知はありませんでした。繰り返しの無効化、表示中の再表示、破棄後の照会を含めて検査します。

### 可動ウィンドウ試験

`tools/host && tools/unit && tests/folio-ui panels` で [操作列](../tests/panels/exercise.sh) を再生。手元の x86-64 Linux で、x64 → ARM64 と ARM64 → x64 の両方の起動順で [16 場面](../tests/panels/frames.sha256) の画素が一致した。初期表示、前後の重なり、ドラッグ、負座標、画面端、中断、切断と再接続、入力先の移動、保存と他方での読み込み、クリップボード、新規文書、片方の終了を含む。検査用の別プログラムで保存した 2 ファイルの UTF-16LE、BOM、CRLF、本文を照合した。

画像は自作の直接出力を目視確認して作った回帰試験。Web 側ではローカル Unix ソケットと HTTP の試験クライアントを使った。日本語版の対象 Windows や物理ホスト、実際のブラウザーを使った比較、ウィンドウの位置の永続化、顧客間の境界の検証は含まない。

### フォーカスと最終画面

[Windows 補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51990810888) で [19 操作](../tests/focus/client.c) の戻り値、エラー、通知順、コールバック内外の状態を記録した。無効なハンドルは 1400、無効化された窓と不正な GUITHREADINFO サイズは 87。非表示時にフォーカスが消えた後のアクティブ状態には差があった。

| 参照環境 | アクティブ化中の WM_NCACTIVATE | 非表示後 | Linux 上の再生条件 |
|---|---|---|---|
| [英語版 Server 2025 x64](../tests/focus/observed.txt) | 真 | 両方なし | 単独で開始 |
| [英語版 Windows 11 25H2 ARM64](../tests/focus/inactive.txt) | 偽 | アクティブのみ残る | 別プロセスが前面を維持 |

`tests/native-entrypoints` と `tests/focus-queues` を手元で実行。両 ISA の単独起動で 1 行目と一致。両方の PE を同じセッションで動かす[追加の同期試験](../tests/focuspair/pair.h)で 2 行目と一致。x64 同士、ARM64 同士、両方の混在順で確認した。Windows では前面を制御していないため差の原因は未確定。参照側でどちらかの完全な記録と一致することを検査し、ISA 別に結果を固定しない。

表示仲介ではゲストの終了時に最終画面を途中で閉じる競合があった。手元の可動モードの終了試験で 10 回中 9 回失敗。送信中の画面と最後の確定画面を合計 1 秒まで送る修正後は 20 回すべてで 1,179,664 バイトの最終画面を受信した。[Pod のローカル試験](../tests/pod-desktop) も 1 窓だけ残る画面と背景だけの画面を[ハッシュ](../tests/panels/closed.sha256)で検査する。受信が止まった場合は期限後に接続を閉じる。

### クリックによる切替

[自作 PE](../tests/mousefocus/client.c) で `MA_NOACTIVATEANDEAT`、`MA_NOACTIVATE`、`MA_ACTIVATEANDEAT`、`MA_ACTIVATE` の順に応答し、前面、フォーカス、押下と解放の数を検査した。フォーカスを外した状態の A がシステム文字になり、戻した後の B が通常キーになることも確認した。[tests/mouse-activation](../tests/mouse-activation) はゲスト自身が描く画素を待って次の入力を送る。手元で起動順 2 種類を 5 回ずつ完走。実マウスや日本語版参照機の試験は未実施。

手元の `9e92ac2` では [行差分の試験](../tests/rowstream) が前面切替後の 5 枚目を待って 2 回停止した。押下で生じた 4 枚目のヘッダー直後に受信を 250 ms 遅らせて再現した。出力の完了前は押下した窓が SetCapture を呼べず、移動先の窓に入力が届いていた。前面切替の同期出力を待ち時間から外した後、同じ遅延で 4 回連続して 9 枚目まで通過した。`tests/folio-ui panels` の両方の起動順と `mailbox` の期限・再使用拒否も確認した。

### NT 文字列、整数、UTF-8 と日本語

[6070428 の Windows 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51992651100) と [77fda9f の不正列の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51993051866) で Windows Server 2025 x64 26100.34034 と Windows 11 ARM64 26200.10251 の英語環境から同じ記録を取得。[長さと比較](../tests/rtlstrings)、[数値](../tests/rtlnums)、[バッファ](../tests/rtlcodes)、[UTF 変換](../tests/rtlutf)、[不正列 23 例](../tests/rtlbad) の結果は、手元の Linux x86-64 環境で両 PE とも全ワードが一致した。

- `ED A0 80` では最初の 2 バイトで置換 1 個、最後の 1 バイトで置換 1 個。範囲外の続きバイトを別々に置換していた初回の差を修正。出力が足りないときは UTF-16 の上位サロゲートだけが入る例と、UTF-8 の文字の途中で書き込まない例を分けて検査する。
- [CP932 専用](../tests/rtljp) は「日本語」、半角「ｦ」、途中の NUL と ASCII の往復と解放を 540 回繰り返す。手元で両 PE の終了コード 0。指定の日本語版 Windows 11 では未検証。英語環境ではこの試験をスキップする。

### NT と Win32 のヒープ

[5aff945](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51993995140) の初回試験は Windows 11 ARM64 で手順 13 に失敗。移動禁止での縮小が常に可能だと仮定したため。そこで、[別の PE](../tests/shrink) で 1,573 バイトから 21 バイトへの縮小を行い、成功時はアドレスが変わらず先頭の値を保存し、失敗時は元のサイズ、先頭と末尾の値を保存することを確認した。

| [1cd8931 の測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51994362832) と手元での比較 | 初期ヒープ | NT の追加ヒープ | 上限 64 KiB、直列化なし | Win32 の追加ヒープ |
|---|---|---|---|---|
| 補助 Windows Server 2025 26100.34034 x64 | 成功 | 成功 | 成功 | 成功 |
| 補助 Windows 11 26200.10251 ARM64 | 失敗 | 失敗 | 成功 | 失敗 |
| 手元の Linux x86-64、両 PE | 成功 | 成功 | 成功 | 成功 |

移動を許した場合の [95 項目の記録](../tests/ntheap/observed.txt) は両補助 Windows と手元の両 PE で一致した。作成、ヒープ数の増減、短い列挙先への書き込み、再確保でのゼロ初期化、サイズ、検査、別の API からの解放と破棄を含む。移動禁止の結果には表の差がある。CPU と Windows の版・ヒープ構成が同時に異なるため、原因を CPU に限定できない。

[単体試験](../tests/arena.c) は別ヒープからの操作、上限、解放後の再利用、破棄済みヒープ、壊れた整列・使用量の検出と、破棄した領域の読み取り拒否も扱う。

[205b9ea の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51994618076) では [Local と Global の 92 項目](../tests/globalmem) が両補助 Windows と手元の両 PE で一致。固定メモリの LocalUnlock では失敗と最終エラー 158、GlobalUnlock では成功と直前のエラーの維持を観測した。移動可能メモリでは二重ロック、再確保、サイズ 0 への変更、破棄状態からの再確保と解放を検査した。

### NT のキーと値の列挙

[569e71f の補助 Windows 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51995444021) で x64 と ARM64 の 4 組の記録が一致。手元の Linux x86-64 上で両 PE を実行した結果も [キーの寿命 92 項目](../tests/ntkeys)、[情報クラス 93 項目](../tests/ntvalues)、[短い出力先 92 項目](../tests/keybounds)、[値の列挙 87 項目](../tests/valueindex) の計 364 項目が一致した。試験用の HKCU キーが開始前と終了後に存在しないことも確認する。

[保存と再読込](../tests/key-storage) は手元で x64 と ARM64 の書き手・読み手の全 4 組が成功。初回の NT 呼び出しで「設定」に「明朝」を保存。別の起動で名前の大小を変えて Win32 から「書体」に更新。3 回目は元の表記を確認してから削除し、削除後の再起動時と新しいセッションでキーが見つからないことを確認した。

### 最適化した合計ループと共有メモリ

[ce60ba8 の実行ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51997793007) で、O0、Oz、O2、O3 の PE 8 本に対する共通 13 入力を両 Linux と同一 ISA の補助 Windows で照合し、208 組が一致しました。Linux 各環境では O2 と O3 の 4 本で 1〜128 バイトの全長検査も通過しました。512 件の追加検査は計測表と別集計です。

[共有カウンター](../tests/atomicpair/client.c) は 128 ビットの下位 64 ビットに更新回数、上位にその符号反転を保持します。2 プロセスが 48 回ずつ比較交換して、失敗時に読んだ値の整合性、最後の 96 回、8〜64 ビットの更新も検査します。手元で 4 通りの PE の組を同時に起動する試験を 3 回行い、各組の出力は AB、終了値は 0 でした。

[0c63cde の実行ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51998438831) で、Linux 両 CPU の各 4 組と Windows 補助機での同一 ISA の各組が成功しました。Windows はプロセスの起動順で役割を表示し、x64 は BA、ARM64 は AB。Linux は共通の出力先へ書いた順です。

### キー情報と子キー

[84ef83b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51998709988) の [情報配置](../tests/keylayout)、[短いバッファ](../tests/keylengths)、[Win32 の各出力](../tests/subkeys)、[順序とアクセス権](../tests/keyorder) と、[594300b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51999107825) の [最大長](../tests/keypeaks) について、補助 Windows 両機と手元の両 ISA で 89、95、82、78、60 項目が一致した。NT の名前を返すバッファに 1 バイトだけ余裕がある例では、名前の先頭 1 バイトも変化した。子が 4 個から 3 個になるとき最大名長は 5 のままで、最後の子が消えると 0 になった。

[時刻の確認](../tests/keytimes) は時刻そのものの機種間比較を避け、子の更新時刻を親の値に保存し、別プロセスで NT の照会・列挙と Win32 の情報・列挙を照合した。補助 Windows 各機で 3 プロセス、手元で作成・更新の ISA の組 4 通り、削除後と別セッションからの再オープン失敗を確認した。

### ファイルの属性、権限と ID

[5 種の照会・変更](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52000147503)、[属性権限と再オープン](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52001876071)、[NT の権限](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52002394245) を Windows の補助環境で記録した。手元の Linux x86-64 では x64 と ARM64 の各 PE で 526 項目を照合した。内訳はハンドル情報 93、短い領域 87、変更 58、移動とコピー 33、削除 75、Win32 の権限 90、NT との比較 90。パディングと件数欄を除外した。いずれも対象の 26H2 日本語版での確認は残る。

Windows で `CreateFileW` の希望権限ゼロは 0x100080、同期の `NtOpenFile` に SYNCHRONIZE だけを指定した結果は 0x100000 だった。後者のハンドルでは従来の情報照会が失敗し、ID の照会は成功した。最初の実装ではこの差を再現できず、アクセスマスクの展開と仲介側の検査を修正した。`tests/file-identity` は手元で 2 種の PE の 4 通りの起動順と逆順を検査した。`tests/dirwalk` では CRC を再計算した不正な ID や属性も拒否した。

### ディレクトリと相対名

[初回 8 試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52003743071) では Windows x64・ARM64 の 589 項目が一致した。手元の x86-64 Linux では最初に両 PE が NtQueryDirectoryFile の未対応インポートで停止した。実装後の比較で、短い領域、検索条件変更、先頭の仮想項目の後の位置に差が出た。[追加の 154 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52004210749) で前後の列挙位置を記録した。修正後に手元の両 PE で 743 項目を照合した。通常の列挙と 1 件指定の違い、NT と Win32 の混用、複製後と独立オープンの位置、短い領域を拡大した後の再試行を含む。

追加試験を記録した Windows x64 ジョブの初回は、その後の未処理例外試験 `filters` で 5 秒を超えた。終了の遅延原因は未確定。比較スクリプトはこの例外試験の上限だけを 20 秒にし、引き続き終了コード 0xe1240201 と空の標準出力を必須とする。

仲介側では相対名に対するデバイスとパイプの経路を閉じた。別プロセスの RootDirectory、閉じたハンドル、`..`、ドライブ指定、デバイス名、不正なパターン、ディレクトリへの書き込みやマッピングの拒否を検査した。これは単体試験の結果で、顧客間の隔離全体は未検証。

Windows ARM64 ジョブの列挙条件と境界の 154 項目も x64 と一致した。`63b2256` の全試験で仮想メモリ単体の `tests/arena.c` がファイルのエラー定数を参照できなかったため、定義を独立したヘッダーに移した。単独コンパイルと実行で終了値 0 を確認した。

### ファイル名からの照会、削除と移動

[名前指定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52005051145) の Windows ジョブで属性 72、削除 32、改名 60、相対名 47 項目を記録した。この時点の Linux ジョブは前述のヘッダーの問題で失敗し、[修正後](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52005107794) は 4 ジョブと手元の `tools/check` が成功した。ディレクトリ試験の [旧コミットの例外試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52004210749) も元の 5 秒上限での再実行では成功した。

手元では未対応の NtQueryAttributesFile と NtDeleteFile のインポートを診断して停止し、相対移動は移動先を開く際に終了値 78 となった。実装後、[名前の末尾と移動先](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52005399192) 42 項目と [終端付き Win32](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52005772426) 33 項目を加えた計 286 項目を、手元の x86-64 Linux で両 PE とも Windows x64 の記録と照合した。ファイル ID の維持、権限不足、共有違反、置換前の宛先、読み取り専用、削除待ち、失敗時の IO_STATUS_BLOCK の更新有無を含む。

`renamewin` は構造の申告範囲に NUL のない Win32 入力。Windows 補助機での[観測](../tests/renamewin/observed.txt) と手元の両 PE の[拒否結果](../tests/renamewin/strict.txt) は異なる。指定された領域を越える走査はせず、構造が短いときは 24、終端がないときは 87 を返して変更を拒否する。この試験を上の一致件数に含めない。

### 仮想ドライブ、容量と識別子

[Windows 補助環境での観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52006394354) は x64 と ARM64 で [容量](../tests/fsspace) 65、[NT のレイアウト](../tests/fswire) 50、[長さとハンドル](../tests/fsbounds) 89、[ドライブ名](../tests/fsnames) 34 の計 238 項目が一致した。手元の x86-64 Linux 上では実装前に両 PE とも未対応のインポートで停止し、実装後はそれぞれ同じ 238 項目に一致した。実際のディスク番号、ファイルシステム名やバイト数は環境間の一致を要求せず、その環境内の別 API との整合性を比較した。

[仮想ディスク専用の両 PE](../tests/fsquota) は 0、5、5,001、65,536 バイト使用時の残量、上限超過時のエラー 112、長さを 0 に戻した後の回復を確認して終了値 0。旧形式からの移行、再読込、CRC が正しくても作成時刻が 0 の状態の拒否は [dirwalk](../tests/dirwalk) に含めた。

### ドライブの別名、ハンドルの最終パスと短い出力

[最初の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52007894466) の Windows x64 と ARM64 では、ANSI、ルート指定、容量別の表記、4 種類の最終パス、大文字小文字と改名、マウント名、DOS デバイスの 7 試験で計 531 項目が一致した。手元の x86-64 Linux では最初に未対応のインポートを識別して両 PE とも終了値 255 で停止した。実装後に小文字のドライブ名、短い出力、最終エラー、改名後のパスを照合した。

[追加観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52008344855) は ANSI の長さと部分書き込み 68 項目、末尾の区切りとマウントの一覧 91 項目。手元の両 PE で上記と合わせて 690 項目が Windows x64 と ARM64 の記録に一致した。`tools/unit` の `aliases` は自分の GUID とドライブ文字で日本語の同じファイルを開く処理、境界ぎりぎりの入力、対象外の拡張名 15 件の拒否を検査する。

### 位置指定とハンドル複製を使う仮想装置

実装前は自作 [volume.sys](../tests/buffered/volume.c) の IoGetRequestorProcessId と [client.exe](../tests/buffered/client.c) の NtDeviceIoControlFile がそれぞれ未対応で停止した。実装後、手元の x86-64 Linux で `tools/host && tools/unit && tests/devices` の装置試験を実施した。EXE と SYS の各 2 ISA を組み合わせた 4 組で終了値 0、従来の journal.sys も 4 組で成功した。これらはプロセス間で仮想装置を操作する試験。ホスト ISA とゲスト ISA の表とは独立している。

`tests/buffered` で読み書き位置の共有と失敗後の維持、32 ビットで表せない位置、256 バイトの双方向制御、フラッシュ、独自エラー `0xe05700ab`、閉鎖保護、最終参照を閉じる場合とプロセス終了時の後処理を確認した。`tests/irp.c` は未発行の完了、重複、保留、転送量超過、位置の桁あふれ、無効なハンドル、アプリからの作成・終了要求を拒否する。試験 SYS は Windows に導入していない。機器、署名、実ドライバーの適合試験は未検証。

### 装置名による NT オープンとシーク

[ntdevice](../tests/ntdevice/client.c) と先に固定した [volume.sys](../tests/buffered/volume.c) を `tests/devices` で実行。手元の Linux x86-64 では最初に 4 組とも終了値 30。存在しない名前を未対応のパスと区別し、装置と DOS リンクを別々に照合した後、全組が終了値 0、標準出力なし。NT と Win32 の併用、4 GiB 超への移動、負の相対移動、拒否時の状態保持、再オープン後の内容を検査した。`ntname` と `irp` の単体試験はゲスト境界の終端にある文字列と、実体名・リンク名が異なる場合、ドライバー独自のオープン失敗値を含む。Windows では未検証。

### 仮想ドライバーの再起動

[tests/driver-service](../tests/driver-service) の導入時は未対応の実行形式で終了値 255。制御処理の実装後は x64 の制御 PE と両 ISA の SYS が通り、ARM64 の制御 PE がアドレス `0x140001540` の `0x4ea08c00` で停止。[単体試験](../tests/parallel.c) で同じ命令を再現し、CMTST 追加後に同じ PE を実行した。

手元の x86-64 Linux で制御 PE と SYS の 4 組がそれぞれ `CRISRIS` と終了値 0 を返した。装置へのアクセス拒否、開始、入出力、使用中の停止拒否、ハンドルを閉じた後の停止、再始動後の領域初期化と古いハンドルの無効化を検査した。異なる登録名で DriverEntry が 2 回失敗する場合は `F` と 0、サービス名を見つけられない場合は無出力で 3。Windows のサービスや物理デバイスでの実行は行っていない。

### 文節の移動と候補選択

ローマ字の `kyouhatenki` を変換する [単体試験](../tests/kana.c) は導入前に終了値 22。[試験 PE](../tests/reading/client.c) は両 ISA で未対応の ImmGetCandidateListA を診断して 255 で停止した。実装後、手元の Linux x86-64 で `tests/ime-query` を実行。両方の起動順で「今日は天気」の最初と最後の文節を選び直し、確定結果「キョウはてんき」と読み「きょうはてんき」を検査した。カタカナ入力での「ア」の確定、未確定の n の取消、無効な文脈と短いバッファーの拒否も通った。

| 変換直後の項目 | W | A |
|---|---|---|
| 本文の文節境界 | 0, 2, 3, 5 | 0, 4, 6, 10 |
| 読みの文節境界 | 0, 3, 4, 7 | 0, 6, 8, 14 |
| 先頭文節の候補開始バイト | 36, 42, 50 | 36, 41, 48 |
| 候補一覧の必要バイト数 | 58 | 55 |

この表は自作 IME の回帰試験。Microsoft IME の語彙や候補順位との一致は未検証。

### 候補を表示できる文机

[表示と選択](../tests/choices/menu.h) をゲストの Win32 アプリに追加した。手元の x86-64 Linux で両方の起動順を使い、直接出力から取得した[18 場面](../tests/choices/frames.sha256)が一致することを確認。`tests/folio-ui choices` は HTTP 試験クライアントと表示仲介でも同じ画素を照合する。クリック途中の切断と再接続、矢印での文節移動、数字と上下キーでの候補選択、Enter での確定、ほかの窓からの再読込、変換の取り消し、再起動を検査した。保存内容は `dirunit Choices` で BOM と UTF-16LE の「キョウはてんき」を独立に確認した。

`tests/pod-desktop` では 3 種類の CPU 指定と 3 種類の保存方式のマニフェストを検査し、ConfigMap から取り出した 2 本が共通 PE とバイト一致することを確認した。復元した PE を手元で同時起動し、同じ候補一覧を確認。最初は終了キーを一度に 2 回送って同じ窓に届き、片方が残った。現在は一方の窓の消滅を画素で確認してから次の終了キーを送る。実 Pod、日本語版 Windows と実ブラウザー上の試験は別に必要。

### コードページと文字の境界

[ca82217 の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52013898695) と [f5f9813 の追加試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52014451732) では、同じソースから作った 12 組計 24 個の PE を使用。`tools/charset-probe` は生成手順、`tests/native-entrypoints` は既存ファイルのハッシュと結果を照合する手順。各ファイルの 96 語を比較し、下表の件数には末尾の記録長と余白を含めない。英語の Windows では 932 を番号で指定し、既定が 932 の場合だけ OEM と既定値の別名も照合する。

| 試験 | 実データの語数 | 比較項目 |
|---|---:|---|
| [pageinfo](../tests/pageinfo)、[pageorder](../tests/pageorder) | 136 | 構造体の数値、表示名の終端、初回の最終エラー、未定義の番号、予約引数 |
| [dbcs](../tests/dbcs)、[charstep](../tests/charstep)、[widewalk](../tests/widewalk) | 226 | 各 256 バイトの分類、文字の途中からの移動、結合記号、サロゲート |
| [mbedge](../tests/mbedge)、[sjisstrict](../tests/sjisstrict)、[utfchars](../tests/utfchars) | 276 | 不正な後続バイト、終端、厳密変換、途中まで書かれた UTF-16 |
| [wcedge](../tests/wcedge)、[defchars](../tests/defchars)、[nlsflags](../tests/nlsflags) | 285 | 置換、出力長と書き込み位置、フラグ、バッファ不足 |
| [fallback](../tests/fallback) | 92 | 記号等の直接変換、近似と代替 |

手元の x86-64 上の両 PE と、Windows Server 2025 x64 26100.34034 en-US、Windows 11 25H2 ARM64 26200.10251 en-US の同一 ISA の各 PE で 1,015 語が一致。例えば CP932 の `82 20` は通常時に 2 バイトで「・」に変換される。厳密変換では同じ文字を出力した後にエラー 1113 になる。UTF-8 の 4 バイト文字の変換で 1 語しか空いていない場合は先頭サロゲートを書き込み、エラー 122 になる。2 バイトの代替文字を指定した場合は長さに 2 を足しても次の文字が 2 バイト目に書かれる例を検出した。この挙動に依存したバッファ確保は避ける。表示名の日本語表記、他の言語、Windows の近似変換全体は未検証。

[cf5ff0c](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52015305766) の Linux 両 CPU でも、上記 12 組の両 PE が通過した。同じコミットで手元と CI の 632 件、デスクトップの 60 件、双方の OCI の照合に成功。

### ロケール名とかなの変換

[最初の 16 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52015566286) と [追加 5 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52016101554) で Windows Server 2025 x64 26100.34034 en-US と Windows 11 25H2 ARM64 26200.10251 en-US の観測が一致。各組の有効な 32 ビット値は合計 1,885 語。戻り値、最終エラー、書き込まれた値と未変更の領域を含める。

| 試験 | 語数 | 観測内容 |
|---|---:|---|
| [localeid](../tests/localeid)、[lcnames](../tests/lcnames)、[lcwire](../tests/lcwire)、[lcneutral](../tests/lcneutral) | 346 | 別名、言語中立、既定値、無効な LCID と短い出力 |
| [lctext](../tests/lctext)、[lcnumber](../tests/lcnumber)、[lcformat](../tests/lcformat)、[lcansi](../tests/lcansi)、[lctype](../tests/lctype) | 458 | 国、言語、書式、数値指定、文字列指定、コードページ番号 |
| [lcwidth](../tests/lcwidth)、[lckana](../tests/lckana)、[lcvoice](../tests/lcvoice)、[lccase](../tests/lccase)、[lccomb](../tests/lccomb)、[lcflags](../tests/lcflags) | 546 | 全角と半角、ひらがな、カタカナ、濁点、結合文字、大小文字、併用フラグ |
| [lcbounds](../tests/lcbounds)、[lcbytes](../tests/lcbytes)、[pagememory](../tests/pagememory)、[lcside](../tests/lcside) | 355 | 容量不足と失敗時に出力先のどこまでが変更されるか |
| [ordinals](../tests/ordinals)、[ordfind](../tests/ordfind) | 180 | 空文字列、埋め込まれた NUL、逆方向、重なる一致、誤った引数 |

手元の x86-64 で両 PE とも 1,882 語がそのまま一致。残る 3 語は LCID 0x1000 を名前に戻すときの既定名。両補助環境で得た [en-US の実測](../tests/lcnames/observed.txt) と、ゲストの [ja-JP の期待値](../tests/lcnames/japanese.txt) は分けた。両環境で利用者・システム既定名と一致することを別の PE でも検査した。対象の日本語 26H2 での実測は未検証。

[負荷試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52016589821) の [nlsload](../tests/nlsload) は「パ」65,536 個を UTF-8 に変換した 196,608 バイト、半角変換した 131,072 単位、重なる検索の位置 0 と 1 を検査。両 Windows と手元の両 PE で 18 語が一致した。[単体試験](../tests/locales.c) では半角カナ 63 符号位置すべての往復、スタック末端での変換、出力直後の番兵、長い繰り返しと最終文字だけが違うパターンも検査した。

[スクリプト指定の試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52017267191) を追加。当初は ja-Jpan-JP の識別子を返しても名前に戻す表がなく、GetLocaleInfoEx で両 PE の実行プロセスが異常終了した。[lctag](../tests/lctag) で再現後、明示したスクリプトを保持し、結果を 90 語で比較。手元の両 PE と補助 Windows x64、ARM64 の両方で一致した。

[3c9c705](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52017906446) で 23 組の両 Linux CPU × 両 PE と両 Windows 組の結果を照合した。Windows の比較用作業ディレクトリと実行ファイルを分離した後も、75 組の判定は一致した。実行ごとにハッシュと受信・送信の遮断を検査した。最初の ntfile の出力から最後の lctag までの時間は x64 で 8.50 秒、ARM64 で 30.75 秒。各 1 回の標本。

### 文字変換時のメモリと CPU 時間

冒頭のコミットで [単一プロセスに 3 種類の文字処理を行わせた結果](../tests/nlsload/client.c)。表はすべて「別々の一時領域 / 1 領域を再利用」の順。各 10 回の中央値で、同じ版の ELF を用いて 1 回ずつ交互に先行させた。[手元の全 40 行](nls-local.tsv)、[両 CI の全 80 行](nls-ci.tsv)、[集計](../tools/nls-summary)。経過時間と CPU 時間は 1 起動の全体を含み、BSS は ELF のセクション長、ピーク RSS は wait4 の値。未取得のピークは空欄とする。

| Linux | PE | BSS バイト | 経過 ms | CPU ms | ピーク RSS KiB |
|---|---|---:|---:|---:|---:|
| 手元 x86-64 | x64 | 1814100 / 1355348 | 94.059 / 81.331 | 90.000 / 80.000 | 7404.0 / 7606.0 |
| 手元 x86-64 | ARM64 | 1814100 / 1355348 | 61.007 / 65.140 | 60.000 / 70.000 | 7178.0 / 7950.0 |
| CI ARM64 | x64 | 1813884 / 1355132 | 31.367 / 31.079 | 31.389 / 31.091 | 1956.0 / 1444.0 |
| CI ARM64 | ARM64 | 1813884 / 1355132 | 18.882 / 18.851 | 18.905 / 18.880 | 1868.0 / 1356.0 |
| CI x86-64 | x64 | 1814100 / 1355348 | 30.173 / 29.645 | 30.210 / 29.702 | 2156.0 / 1644.0 |
| CI x86-64 | ARM64 | 1814100 / 1355348 | 16.807 / 16.569 | 16.862 / 16.620 | 2140.0 / 1628.0 |

3c9c705 の初回測定は BSS が両 CPU で 458,752 バイト減少し、両 CI の各 PE のピーク RSS 中央値が 512 KiB 低下した。手元では x64 PE で 20 KiB 増、ARM64 PE では 76 KiB 減。BSS の縮小量だけから常駐量を推定できず、経過時間と CPU 時間の小さな差から速度向上も断定できない。ゲストの同一性、試行順、対照との BSS の大小、同一 ELF の維持や欠測の形式も [破損試験](../tests/nls-records) で検査する。

### クラスの登録とプロシージャ

[クラス対応版の実行結果](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52019254189) は Linux VM の 4 セル、補助 Windows 2 セルが成功。手元の Linux でも全試験を完了。

[初回](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52018277916) と [追加観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52018690161) で、Windows Server 2025 26100.34034 en-US x64、Windows 11 25H2 26200.10251 en-US ARM64、手元の x86-64 上の両 PE の最終 11 組 762 語を照合。初回の仕様にない位置からの読み出しは判定の根拠にできず、試験を classbytes に差し替えた。

| 試験 | 語数 | 検査内容 |
|---|---:|---|
| [classes](../tests/classes)、[classinfo](../tests/classinfo)、[classsize](../tests/classsize) | 195 | 別名、重複、使用中の登録解除、構造体サイズ、照会先の cbSize の維持 |
| [classbytes](../tests/classbytes)、[wndextra](../tests/wndextra)、[classresize](../tests/classresize) | 231 | 非整列、領域終端、クラス共有と窓固有の寿命、次の窓のサイズ変更 |
| [classexchange](../tests/classexchange)、[subclass](../tests/subclass) | 110 | 既存の窓と次の窓、2 段の手続き交換と復帰、メッセージ処理中の再入、破棄時の呼び出し |
| [classargs](../tests/classargs)、[wincreate](../tests/wincreate)、[classnames](../tests/classnames) | 226 | 引数の同一性、生成中のエラー、破棄通知の順序、名前の切詰めと短い出力 |

WM_NCCREATE で拒否すると WM_NCDESTROY を受け取った。WM_CREATE で拒否すると WM_DESTROY、WM_NCDESTROY の順。クラス登録名は大文字と小文字を変えても同じクラスを指定できた。クラス名の出力容量が 0 または 1 の場合は書き込まずエラー 122。[単体試験](../tests/classunit.c) は 0 から 256 バイトまでの全長で 4 バイト、8 バイトの最終有効位置と直後を検査。32 クラス同時登録、枯渇、廃止アトムの再使用拒否、ARM64 の非整列コールバックも検査した。

### 子ウィンドウの比較

[観測用 PE の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52019598425) は Windows Server 2025 x64 と Windows 11 25H2 ARM64 の補助機。両者の 11 組、各 ISA 計 721 項目が一致し、`observed.txt` に保存。手元の Linux x86-64 でも両 PE が一致した。固定長レコード末尾の件数と未使用領域も検査する。`tools/host && tests/native-entrypoints` で再現可能。

| 試験 | 項目 | 観測したこと |
|---|---:|---|
| [childtree](../tests/childtree)、[childprop](../tests/childprop) | 153 | 親・祖先、ID、プロセスとスレッド、可視性と有効状態 |
| [childlife](../tests/childlife)、[childabort](../tests/childabort)、[childmake](../tests/childmake) | 159 | 生成中の子の追加、作成拒否、通知先、孫までの破棄順と生存期間 |
| [childrect](../tests/childrect)、[childorder](../tests/childorder)、[childlocate](../tests/childlocate) | 240 | 親の移動、負の座標、兄弟順序、点と名前による検索 |
| [childtext](../tests/childtext)、[childqueue](../tests/childqueue)、[childenum](../tests/childenum) | 169 | 日本語の文字列、出力長、投稿と取出し、列挙を中断・変更した副作用 |

WM_NCCREATE 受信時は自分の ID を読めるが親からその ID で検索できなかった。WM_CREATE で拒否した子は作成完了の通知を送らず、親に破棄を通知した。親の暗黙の一括破棄では親・子・孫の WM_DESTROY が全て済むまで各 HWND は有効だった。[単体試験](../tests/classunit.c) では 32 枠、深さ 6、別の親を指定した並べ替え、退役した HWND、通番の上限も確認。この 11 組は非表示の親と自作クラスを使うため、既定コントロールの表示やマウス操作を評価していない。

[子の階層対応時の実行結果](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52020517109) で Linux VM 4 セルと補助 Windows 2 セルが通過。手元でも同じコミットで `tools/check` を完了した。

### 子の表示と描画の比較

[画面外の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52020885074) 11 組 642 項目と [画面内の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52021477015) 9 組 604 項目を比較。各組で x64 と ARM64 の補助 Windows が同じ値を返した。手元の Linux x86-64 でも両 PE の 1,246 項目が一致。`tools/host && tests/native-entrypoints` で再現する。

| 比較 | 項目 | 観測した挙動 |
|---|---:|---|
| [生成・破棄](../tests/childlinks)、[表示](../tests/childshow)、[移動](../tests/childmove) | 171 | WM_NCCREATE と WM_NCDESTROY の処理中は親から検索できず、IsChild は真。初回の WM_NCCALCSIZE 時点で検索可能 |
| [入力先](../tests/childfocus)、[非表示と無効化](../tests/childblur)、[捕捉](../tests/childcapture) | 149 | アクティブ化で親に一度フォーカスが移り、続いて子に移る。捕捉した子を明示破棄する時は WM_DESTROY 中もその HWND が見えた |
| [画面外での更新](../tests/childdirty)、[背景](../tests/childpaint)、[範囲](../tests/childclip)、[色](../tests/childdraw)、[順序](../tests/childsync) | 322 | 更新要求の矩形があっても画面外の DC は空。画素の読出しは CLR_INVALID |
| [画面内での更新](../tests/areadirty)、[背景](../tests/areapaint)、[範囲](../tests/areaclip)、[色](../tests/areadraw)、[順序](../tests/areasync) | 334 | 同じ処理を画面内でも実行し、親からはみ出した孫、更新範囲の穴、位置別の色を比較 |
| [同時に開く DC](../tests/areatwin)、[移動](../tests/areamove)、[範囲伝播](../tests/arearange)、[一部の重なり](../tests/areapiece) | 270 | 親と子 2 個の DC を同時に開いて描画。別の DC からの変更を読出し、子だけを先に解放しても残りは有効 |

[画素の単体試験](../tests/drawlist.c) は両方の画面サイズ、左右の両方で負の原点・範囲外・穴・未使用枠を検査し、隣の領域への書込みがないことを確認。この検査だけでは顧客間の隔離を保証しない。

[cccf2ea の全試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52022383197) で、両 Linux CI の x64 と ARM64 でも同じ値を確認。対象版の日本語 Windows での検証は残る。

### 孫の入力欄と異種プロセス間の短文

[操作手順](remote.md#ことづてで日本語の短文をやりとりする) と [2 本の PE](../tests/postcard/SHA256SUMS)。手元の Linux x86-64 で両方の起動順を試し、IME の未確定文字、確定、押下中の外への移動、再接続での取消、送信、返信、消去、英字、受信履歴など [19 場面](../tests/postcard/frames.sha256) を照合。送受信、長さの検査、履歴制御、ボタンの描き分けは PE 内で実行した。Windows で同じ操作をした場合の通知順と画素の比較は未検証。

`tools/host && tools/unit && tools/postcard-usage` は [同じ操作列](../tests/postcard/exercise.sh) を使い、全画面の送信を DC ごとに行う版と、まとめる版を比較する。切断の位置では入力の取消を直接送り、終了時までの全フレームを数える。合計バイト数は表示仲介へ渡す前の非圧縮 P6。通信回線の使用量は測っていない。壁時計は読み手の画像検査待ちを含む。CPU 時間とピーク RSS はランタイムを wait4 で回収したときの値で、RSS はプロセスの合計ではない。

[手元](postcard-local.tsv) と [両 CI](postcard-ci.tsv) で各 1 回。値は個別送信 / 一括送信の順。先に起動する PE も入れ替え、19 場面のハッシュが全て一致することを条件にした。フレーム数は両プロセスが描く順序でも変わる。

| Linux | 先に起動 | 送信枚数 | 合計バイト | 経過 ms | CPU ms | ピーク RSS KiB |
|---|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | x64 | 126 / 56 | 148637664 / 66061184 | 8981.55 / 4724.73 | 410.00 / 350.00 | 18788 / 20300 |
| 手元 x86-64 | ARM64 | 125 / 55 | 147458000 / 64881520 | 10119.45 / 3914.00 | 360.00 / 350.00 | 20076 / 18820 |
| CI ARM64 | x64 | 126 / 56 | 148637664 / 66061184 | 451.35 / 206.35 | 70.11 / 45.45 | 4932 / 4932 |
| CI ARM64 | ARM64 | 125 / 55 | 147458000 / 64881520 | 446.34 / 198.90 | 68.96 / 44.00 | 4932 / 4932 |
| CI x86-64 | x64 | 126 / 56 | 148637664 / 66061184 | 598.36 / 269.86 | 99.52 / 64.57 | 4868 / 4996 |
| CI x86-64 | ARM64 | 125 / 55 | 147458000 / 64881520 | 584.91 / 265.03 | 96.27 / 64.41 | 4868 / 4868 |

`tools/postcard-summary` は対照と配布版の ELF の区別、両 PE の同一性、全条件のそろった記録、一括送信時の枚数減少を確認して表にする。この計測だけで顧客端末までの遅延やピークメモリの削減は判断できない。

### ボタンとラベルの通知

[最初の 18 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52024108459) と [追加の 15 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52024763268) を両補助 Windows で実行し、使用したフィールドの値と順序が一致。アドレスやハンドルの実数値を残さず、同じ対象を指すかどうかや子の ID で比較する。

| 機能 | 組 | 項目 | 観測結果 |
|---|---:|---:|---|
| [クラス](../tests/btnclass)、[選択値](../tests/btncheck)、[自動選択](../tests/btnradio)、[キー](../tests/btnkey)、[通知](../tests/btnnotify) | 21 | 1,348 | 自動チェックは捕捉を解除する前に切り替わる。BN_CLICKED からは解除後の値が見える。手動のチェックと自動のチェックはクリック後の値が異なる。 |
| [ID 検索と送信](../tests/dlgcheck)、[移動](../tests/dlgroute)、[数値](../tests/dlgparse) | 7 | 555 | 移動時は無効な子を飛ばす。数字に続く文字があると数値部分を返して変換フラグを下げる。 |
| [表示](../tests/statictext)、[透明な領域](../tests/statichit)、[通知](../tests/staticnotify) | 5 | 399 | 図形用のスタイルでは WM_SETTEXT の後も元の文字列が残る。通知付きのラベルは有効化と無効化も親に知らせる。 |

[中断の試験](../tests/btncancel) ではマウスの押下中にフォーカスを移すとクリックが取り消され、[スペースの押下中](../tests/btnspace) はクリックの通知を受けた後に親がフォーカスの喪失を知る。どちらも WM_COMMAND の中で取得した状態を記録する。[整数の往復](../tests/dlgnumber) では補助環境の SetDlgItemInt で符号付き最小値が「-0」になった。[読み出し](../tests/dlgextent) では「-2147483648」を読んだときに値は 0x80000000 で変換フラグは偽だった。対象日本語版での再確認が必要。

手元の Linux x86-64 で 33 組 2,302 項目が両 ISA とも一致。`tools/host && tests/native-entrypoints` で実行できる。[追加のクラス照会](../tests/ctrlstyle) で、[GetClassLongW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclasslongw) の GCL_STYLE に含む CS_GLOBALCLASS を [GetClassInfoExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassinfoexw) の style には含めないと分かった。子の領域から入力先を決める [単体試験](../tests/classunit.c) では透明なラベルとグループ枠を加えたほか、符号、下限、上限付近の整数 655,360 通りを往復した。実際のマウス機器、標準テーマの画素、日本語版 Windows は未検証。

### 単一行の入力と通知

[初回の 21 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52025385610) と [追加の 17 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52027037639) は各組に x64 と ARM64 の自作 PE がある。両補助 Windows の記録、手元の Linux x86-64 上の両 PE で各 2,432 項目が一致した。末尾の要素数と未使用の埋め草は件数に入れず、比較時は 96 要素をすべて照合する。日本語版 Windows 11 指定ビルドは未検証。

| 操作 | 組 | 項目 | 観測結果 |
|---|---:|---:|---|
| [クラス](../tests/ctrlstyle)、[選択](../tests/editsels)、[変更と再入](../tests/editorder)、[上限](../tests/editlimit)、[履歴](../tests/editmerge)、[日本語入力](../tests/editwide) など | 21 | 1,406 | [親への通知](../tests/editbase) の途中にもゲストから最終エラー値を読み出せる。連続入力と明示的置換では元に戻す範囲が異なる |
| [編集コマンド](../tests/editclip)、[改行](../tests/editpaste)、[パスワード](../tests/editsecret)、[使用中のクリップボード](../tests/editclock) など | 9 | 519 | 単独の LF は残り CR で打ち切る。コピーの戻り値は選択の UTF-16 バイト数。空または使用中の貼り付けでも選択部分が消え、取り消せる |
| [余白](../tests/editmargin)、[位置](../tests/editwhere)、[キー](../tests/editmotion)、[上限を超えた文字列の置換](../tests/editsaturate) など | 8 | 507 | 結合濁点は矢印では前の文字と一緒に移動し、Backspace では単独で消える。入力上限を超える復元でも選択外の末尾は残る |

`tools/host && tests/native-entrypoints` で両 ISA を再試験できる。Windows の比較には `tests/reference.ps1` を使う。クリップボードを書く 9 組は使い捨ての比較環境で `-DisposableClipboard` を指定する。[単体試験](../tests/editunit.c) は内部上限の 32,767 符号単位、再初期化、サロゲートペアの途中の位置指定、別実装で正解を作る 65,536 回の置換と取消・再適用を検査する。文字位置は往復と範囲外を比較しており、フォントの形や文字幅の一致を条件に含めていない。

### DLL 4 本とメモリ制限

手元の Linux x86-64 で `5641ab8` を使い、[DLL 読み込み](../tests/runtime-libs) の EXE と DLL 4 本の組合せで匿名メモリの確保失敗を再現した。仲介と実行のメモリ予約を分離した後、同じ PE で x64、ARM64 ともに通常の 32 MiB と起動元が指定した 28 MiB でコールバックの順序が一致。16 MiB ではメモリ不足を診断し出力なしで終了コード 255。追加調査でこの環境の 26 MiB では通り、25 MiB で失敗した。値はプロセスごとの仮想アドレス空間の上限で、常駐量や全ホストの必要量を示さない。`tools/host && tests/runtime-libs` で通常、28、16 MiB を再試験できる。

### 標準コントロールを使った注文票

2026-12-26 に手元の Linux x86-64 で [注文票の 2 本](../tests/form/SHA256SUMS) を `--workspace` で同時実行。入力欄 2、ラベル 4、ラジオボタン 2、チェックボックス 2、押しボタン 5 を各プロセスに作成する。窓の位置は実行順に依存しない。直接出力で採った [37 場面](../tests/form/frames.sha256) と [HTTP 接続を使った試験](../tests/form/exercise.sh) が両方の起動順で一致した。検査は `tools/host && tools/unit && tests/folio-ui form` で再現できる。

| 項目 | 検証内容 |
|---|---|
| 起動と同時利用 | 東京店 x64 と大阪店 ARM64 の両方を表示し、前面と入力先を切り替えた |
| 操作 | 空の注文を拒否。変換中の下線、日本語確定、Tab で個数選択、右矢印で配送、至急を選択 |
| 切断と再接続 | 選択ドラッグ中に接続を切り、再接続後に同じ範囲を切り取り、取り消した |
| 相互運用 | 双方向の貼り付けと [WM_COPYDATA](../tests/form/record.h) による送信を確認した。受信文字列と数量を画面で照合した |
| 保存と再読込 | [別の検査器](../tests/dirunit.c) が、東京店「配送・至急 04 日本茶」と大阪店「店頭・通常 12 日本茶と紅茶」の BOM 付き UTF-16LE を長さも含めて照合した |
| 再起動 | 2 プロセスと仲介を終了して同じ保存先で再作成。両方の伝票の復元と再送信後の画面、2 ファイルの内容を確認した |
| 顧客間の隔離 | この 2 店は同一セッション。顧客間の隔離の判定には使わない |

自作アプリと独自描画の回帰試験であり、Windows のテーマ、フォント、IME やブラウザー実機での操作との完全一致は未検証。

[2026-12-27 の失敗記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52028443603) では両 Linux VM で ARM64 を先に起動した場合に限り、東京店へ「日本茶」が再度貼られた。Ctrl+C を省いた手元の画面の SHA-256 は両 VM の `62390ef6a1527009264128218189497331cfd27f4d38b17b4250caa620a6b2f8` と一致。ショートカットの途中で次のクリックが前面を変えられたため、[仲介側](../src/display.h) で最後のキー解放後に受信側が次のメッセージを要求するまで、次の入力の読み取りを保留する。待ち時間の上限は既存のボタンと同じ 100 ms。相手の描画やクリップボード通知は処理する。[最小試験](../tests/mailbox.c) で 4 遷移の順序、別プロセスによる解除の拒否、期限を検査する。期待画像は変更していない。

### 2 プロセスで同じ名前の DLL を使用

2026-12-27、手元の Linux x86-64 で `tests/process-libs` を実施。x64 同士、ARM64 同士、x64 → ARM64、ARM64 → x64 の全 4 組に同じ [各 ISA の EXE と DLL](../tests/stock/SHA256SUMS) を使用した。

- [親子](../tests/stock/client.c) で同じ名前の EXE と DLL のパス、Machine、起動時の初期化回数を検査。[静的インポートと追加参照](../tests/stock/stock.c) が同一プロセス内で同じ在庫数を更新し、子の初期値は 100。子は名前付きイベントを通知して 255 で終了し、親がこの値と自分の在庫数 130 を確認して 0 で終了。動的ロード許可の有無の両方で成功した。
- [同時実行](../tests/process-libs) では起動時の TLS、スレッド通知、依存 DLL、転送エクスポート、動的ロードと初期化失敗時の巻き戻しの出力を確認。各プロセス内の観測順を保って 2 列を併合できるかを別の検査処理で判定。異なる ISA の DLL、片側での許可漏れ、5 本目の指定、SYS への指定は拒否された。
- 片方で DLL が欠けているのに先のアプリの終了値 98 が優先される問題を再現し修正した。プロセスの分離試験は同一セッション内の動作であり、顧客間の隔離を保証するものではない。

[修正後の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52029646385) と [DLL 追加後の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52030010126) で、両方の Linux VM が注文票の 2 通りの起動順を完走した。後者の Linux VM では在庫の 4 組も成功。補助 Windows x64 と ARM64 では該当する ISA の EXE をそれぞれ親子で実行し、DLL と EXE のハッシュが一致、標準出力は空、親の終了値は 0。日本語版の対象ビルドと物理機では未検証。

### 注文票を別セッションで同時使用

2026-12-27 に手元の Linux x86-64 で `tests/form-tenants` を実施。[同じ PE 2 本](../tests/form/SHA256SUMS) を 2 組起動した。同じウィンドウクラス、ファイル名、表示用 Origin を使い、仲介、制御用ソケット、認証用の乱数と保存領域を分離した。

| 評価 | 実測した内容 |
|---|---|
| 起動 | 2 セッションの x64 版と ARM64 版をそれぞれ起動し、両方の表示を確認 |
| 操作・同時利用 | 両方のコピー完了を待ってから、片方で「煎茶」、もう片方で「抹茶」を別 ISA の窓に貼り付けた。双方の WM_COPYDATA による送信も確認 |
| 保存・再読込 | 4 ファイルの BOM、文字列、長さを別の検査器で照合。保存先を取り違えた負試験は両方で不一致 |
| 再起動 | 使う PE を変えずに起動順を逆転し、2 組とも復元と逆向き送信に成功。[合計 22 枚の画面](../tests/form/tenants.sha256) を照合 |
| 認証と顧客間の隔離 | 表示中に他方のソケットへ自分の有効な資格情報を送った。全画面、差分、入力、切断の 4 操作を両方向、再起動前後に行い、16 件すべて HTTP 403 を確認 |

[検査器](../tests/web.c) は両方のソケットに接続できる同一ホスト利用者で実行した。認証後のセッション同士を取り違えないかを検査している。管理権限の分離、実際の顧客認証、Pod 間の到達制限とノード障害時のデータ保護は未検証。

### 整数のビット数と順序

2026-12-27、手元の Linux x86-64 で `tools/host && tools/unit && tests/counting`。両 [試験 PE](../tests/countbits/SHA256SUMS) が 128 バイトを読み、16 個の整数についてビット数、先頭と末尾のゼロの個数、逆順にしたビット列とバイト列を 512 バイトで返した。固定 16 件と生成後の未知入力 128 件、ISA あたり 144 件・4,608 バイトが [独立検査](../tests/countbits/expected.awk) と一致した。検査側では 1 バイトを 1 ビットずつ展開し、64 ビット値を浮動小数点で丸めない。Windows 参照用には固定 16 件の入力と期待値を [16 進で保存](../tests/countbits/vectors.txt) し、Linux で毎回再計算する。

[ビット数と順序の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52032437738) で両 Linux VM が各 ISA の 144 件を通過。補助 Windows 2 環境でも同一ハッシュの PE が固定 16 件に対し 512 バイトすべて一致し、終了値 0。対象ビルドの代用にはしていない。

### 桁上がり、借り、スレッド切り替え

2026-12-27、手元の Linux x86-64 で `tools/host && tools/unit && tests/condition-flags`。最初に x64 の POPFQ と ARM64 の MSR NZCV,X0 で失敗し、[最小試験](../tests/flagstate/unit.h) へ追加。修正後の結果は次のとおり。

| 検査 | x64 | ARM64 |
|---|---|---|
| [一括版](../tests/flagstate/SHA256SUMS) | 100 万命令で制限停止 | 100 万命令で制限停止 |
| [分割版](../tests/flagparts/SHA256SUMS) | 2,048 件成功、範囲外の番号は終了 5 | 2,048 件成功、範囲外の番号は終了 5 |
| 単体試験 | ADC と SBB の 8 ビット入力・桁の全 262,144 通り、フラグの退避・復元、アクセス違反 | NZCV 全 16 状態、条件付き選択、境界値、符号の変化 |
| [例外 CONTEXT](../tests/vectored.c) | AF、DF を含めた往復 | NZCV 全 16 状態の往復 |

一括版は検査用の 1 ビットずつの加減算が実行枠を超えた。制限を据え置き、別のビルド設定 `GROUPED` で行を 8 分割。各 ISA の分割版 1 本に `--args 0` から `--args 7` を順に渡し、左右 16 値ずつ × 入力の桁 2 値 × 加減算 × 32・64 ビットの全件を同じ方法で検査する。この一括版の制限停止は通常終了に含めない。

[両 CPU の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52034540349) で両 Linux VM が分割版を完走し、一括版は予定の命令枠で停止した。補助 Windows x64 と ARM64 では同じ各 PE で一括版、分割版とも 2,048 件が成功した。

### 反復とベクトル転送

2026-12-27、手元の Linux x86-64。`tools/host && tools/unit && tests/negative` を実行し、次のコマンドでも [同じ PE](../tests/transfer/SHA256SUMS) を試す。PE をソースから再現する場合は空のビルド先で `tools/transfer-probe` を 1 回実行する。

```bash
(cd tests/transfer && sha256sum -c SHA256SUMS)
for isa in x86_64 aarch64; do
    timeout 8 build/inchiki "tests/transfer/$isa.exe" || exit "$?"
done
```

| ゲスト | 実装前の停止位置 | 修正後 |
|---|---|---|
| x64 | REP MOVSB `f3 a4` | 終了 0。逆方向の重なるコピー、全 64 位置の照合と検索、共有ビュー間の転送、途中のアクセス違反と再開 |
| ARM64 | LD1 `4cdf203f` | 終了 0。64 バイト一括転送、2・3・4 列の分離、3・4 列の再結合、共有ビューとアクセス違反からの再開 |

[自作 PE](../tests/transfer/client.c) は 2 ページ目を PAGE_NOACCESS にして境界の手前 32 バイトから 64 バイトを転送する。ゲスト自身が例外コード、読み取り種別、PC、ポインターと残りの個数を確認し、保護を復帰して同じ命令を再実行する。[単体試験](../tests/transfer/unit.h) は x64 の比較途中のフラグと無効アドレス、ARM64 の 53 通りの配置、[共有ビューの試験](../tests/mapping.c) は終端超過時の不変性と 32 バイトの仲介上限を確認。別の x64 PE で 60,000 バイトの REP STOSB を 17 回要求すると 100 万命令の上限で診断停止する。

[`f70cf05` の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52035994257) では 2 台の Linux VM で両方の転送 PE が終了 0。Windows の補助環境 2 台でも各 ISA の同じ PE が終了 0。物理ホスト、日本語版 26H2 の欄は引き続き未検証。

### 仕分け箱とリストの比較

2026-12-27、手元の Linux x86-64。`tools/host && tools/unit && tests/native-entrypoints && tests/tray-files && tests/folio-ui tray`。画面は HTTP の更新ストリームから再構成し、[画面ごとの SHA-256](../tests/tray/frames.sha256) を照合する。ファイルは [別の検査器](../tests/dirunit.c) でディレクトリ、文書名、BOM・改行を含む全バイトを照合する。

| 試験 | 確認した範囲 |
|---|---|
| 起動 | [4 本の PE](../tests/tray/SHA256SUMS) を固定。x64 と ARM64 が同名で異なる DLL をそれぞれ使い、どちらを先に指定しても同時に窓が開く |
| 操作 | End と Shift+↑ で 07・08、ドラッグで 01〜03 を保管。右で 02 を戻し左で更新。各順 20 種類の画面が一致 |
| 保存・再読込 | 個別起動の 4 順で 03・07 の移動と復元。画面操作では 01・03・07・08 を保管した。別プロセスがディスク上の内容を読み直した |
| 切断と再接続 | 07 を選択中に切断し再接続。前後の画像が一致 |
| 再起動 | 同じ状態ファイルで両プロセスを作り直し、02・03 の内容を再表示。OS 再起動は未検証 |
| 同時利用と隔離 | 同一セッションで 2 プロセスの通知と移動を検査。このアプリの異なる顧客間、実機、Windows 上での可視 UI 比較は未検証 |

Windows 補助比較は [初回の 28 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52037178435)、[追加 20 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52038809606)、[記憶領域などの 8 組と仕分け箱](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52039536622)。`tests/record-reference.ps1` では先頭 95 語に値と末尾の空きを記録し、96 語目の使用数も比較する。

- `lbcharcmd` は文字列リストに WM_CHARTOITEM が届くという前提が誤っていた。[再試験](../tests/lbcharplain/client.c) を追加し、元の終了 4、出力なしの例を別に検査する。
- `lbitemcmd` は不適切な応答を複数含み、[両補助環境で異常終了](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52038289206) した。原因を特定したとは扱わず、取り下げた。[有効な応答](../tests/lbroute/client.c) で親が既定処理、処理済み、行番号を返す場合を測った。
- [空白部のクリック](../tests/lbspace) は先頭 54 個が一致した。親を閉じた際に Server 2025 では LBN_KILLFOCUS と選択番号が 2 個増えた。Windows 11 25H2 ARM64 と本実装は 54 個で終了する。OS と CPU が異なるため原因は未特定。Server の値を別に保存し、通常の比較から分けた。

残る 55 組の使用値 4,014 個は両補助 Windows と手元の両ゲストで一致した。明示的なフォーカス解除はこの組に含む。`f86159d` で両補助 Windows の仕分け箱は各 3 回の起動で終了 0、各 8 ファイルの照合に成功した。Windows の比較は非表示モードのみ。

### 仕分け箱の導入と再開

[リストと専用 DLL](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52040453092) は `d58ba7a` で Linux x86-64 と AArch64 の両 VM で合格。`tests/tray-files` と `tests/folio-ui tray` はインストール前のアプリを対象にした。

保存先から実行する追加試験は手元の Linux x86-64 で次を確認した。

- [導入試験](../tests/install-tray) は親と子それぞれ 2 ISA で全 4 通り。4 本の全バイトを検査し、別のセットアップで照合、削除しても文書が残った。子に逆の DLL を承認した場合は子作成失敗で終了 12、今回の作成物は 0 件になった。
- 4 本を各 1 バイトずつ個別に変更し、ボリュームの検査値を更新して再試験した。両起動順ともエラー 193、終了 255。保存先の内容は試験前と同一で、削除も終了 5 で拒否した。ディレクトリ名不正、DLL 重複、承認漏れも検査した。
- [保存した画面を開く試験](../tests/folio-ui) の `tray-installed` は両起動順で導入、複数選択、移動、切断、再接続と終了後の再開に成功。終了ごとに保存先の複製からアプリを削除し、残る文書と配置を検査した。
- [Pod 設定の試験](../tests/pod-tray) はセットアップ 2 ISA、CPU 指定 3 種、保存指定 3 種の組み合わせで生成を検査。CPU を固定しない初回と再開のコマンドで 07 と 08 を移動し、削除後の 8 件を照合した。実機とクラスタは未検証。

[Windows での導入試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52041024108) は `c3d9469` の x64 と ARM64 の両補助環境で合格した。ファイアウォールで遮断した状態で各ホストと同じ ISA の親と子を使用し、失敗時の取り消し、起動、4 本のファイル、DLL 変更時の削除拒否、削除後の文書 8 件を確認した。日本語版 26H2 での実行は未検証。

追加の連続操作では、受信の先頭文書を 1 件ずつ往復させると 8 回目の移動で受信側が終了 38 になった。`ListFiles` が失敗しており、短い手順に合格しただけでは長時間の使用を保証できない。

[両 Linux CI での再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52041968326) では `c05e760` の導入 4 組、インストール済み画面の両順と Pod 定義の試験が各 VM で合格した。連続移動の上限は次の変更で扱った。

### ハンドルの繰り返しと文書移動

[実装範囲](design.md#閉じたハンドルと開いたままのオブジェクト)。手元で `tools/host && tools/unit && tests/native-entrypoints && tests/driver-service && tools/profile --tray` を使用する。`tools/unit` の確認には以下の直接試験も含む。

| 項目 | 修正前 | 修正後の手元 x86-64 Linux |
|---|---|---|
| [ファイル、複製、イベントとパイプ](../tests/handlelife/client.c) | 取得 65 個目の複製で両 PE が終了 3 | 各 PE 192 周、1,344 個の取得。出力 96 個を比較、終了 0 |
| [Win32 と NT の HKCU](../tests/keylife/client.c) | 両 PE で開き直しに失敗、終了 5 | 既存のキーを保持して各 PE 120 周。書込後に両 API で読んだ値が一致、終了 0 |
| [仮想装置とサービス](../tests/driverlife/controller.c) | 4 組とも `NextIrp` 待ちで終了 255 | 制御 PE と [SYS](../tests/driversvc) の 4 組で各 80 回の開閉を再起動の前後に実行。使用中の停止拒否、複製、位置、CLEANUP と CLOSE の回数も確認。出力 `RSRS`、終了 0 |
| [仕分け箱](../tests/profile.c) | 8 回目で終了 38 | 各セッション 32 回を完走。1 セッションと 2 セッションを 3 回ずつ、計 288 回移動。再接続後に終了し、アプリ削除後の文書の内容と保存先を検査 |

[Windows のハンドル試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52042365277) は `51b1225`、[HKCU の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52042836714) は `730589d`。x64 と ARM64 の両補助環境で同じ PE の出力を各 96 語比較し、手元と一致した。HKCU 比較は使い捨て環境を明示した場合のみで、専用のキーが存在したら開始しない。仮想ドライバーの Windows 参照実行は行わない。

[仲介側の表](../tests/handletable.c) は同時 64 個、離れた空き 2 枠、重複、4,096 回の再割り当て、枠の世代上限、親終了後の子の列挙位置を検査する。[キー](../tests/keys.c)、[サービス](../tests/scm.c)、[装置](../tests/irp.c) は各 512 回の再取得と無効な番号を検査した。装置の要求は入力長 0～256 を 4 刻みで試し、未送出や送出済みの再確認では消費が増えず、残量不足と上限超過を拒否した。

### 部分更新と全画面合成

`tools/host && tools/unit && tools/composition-usage` で、重なった 2 窓の選択行を交互に移す。全画面合成と部分更新を 3 回ずつ、順番を入れ替えて比較する。1 回 512 フレームの差分列は 20,571,620 バイトすべてが一致した。SHA-256 は `56c539d6807043f4ab3f42c6c8b0b1cd40a4219da963b92c809008a73722f76c`。[手元](composition-local.tsv) と [CI](composition-ci.tsv) で合成・書き出しだけを測り、全画面合成 / 部分更新の順に中央値を示す。操作遅延とセッション全体のメモリは上の個別測定を参照。`tools/composition-summary` で再集計できる。

| Linux | 合成 CPU ms | 経過 ms | ピーク RSS KiB |
|---|---:|---:|---:|
| 手元 x86_64 | 460.00 / 110.00 | 515.19 / 200.50 | 14248 / 14320 |
| CI aarch64 | 122.43 / 29.91 | 122.51 / 29.97 | 4608 / 4480 |
| CI x86_64 | 119.70 / 35.22 | 119.76 / 35.30 | 4608 / 4608 |

### 配送手配と選択式コンボボックス

[選択・削除・検索・通知等の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52066336932) では [30 組の PE](../tests/cbmeta) を Windows Server 2025 x64 と Windows 11 25H2 ARM64 の英語補助環境で、それぞれ同じ ISA のまま実行した。両者の有効な 1,929 語が一致した。手元の x86-64 Linux で `tools/host && tests/native-entrypoints` を実行し、両 PE の値を末尾の件数、未使用部分も含む各 96 語の記録と照合した。

[配送手配の両 PE](../tests/dispatch/SHA256SUMS) は変更せず使用。`tools/host && tools/unit && tests/dispatch-files && tests/folio-ui dispatch` で手元の x86-64 Linux で次を確認した。

| 観点 | 確認した範囲 |
|---|---|
| 起動と操作 | x64 と ARM64 を 2 通りの順に起動。マウス、キーボード、上開き・下開き、表示中の切断と再接続を含む [29 枚](../tests/dispatch/frames.sha256) が配置ごとに一致 |
| 保存・再読込 | `--check` で「名古屋・速達便・中箱・午前中」を保存。`--reopen` で 980 円を再計算。書込と読込の ISA の全 4 組で終了 0、BOM 付き UTF-16LE 30 バイトを外側から照合 |
| 再起動 | 2 ファイルを別に保存し、プロセスと仲介側を終了。再起動後に両店舗の選択を復元し再送できた |
| 同時利用 | 同一セッションの別プロセス間で `WM_COPYDATA` を双方向に使用。受信しても保存元の選択が変化しない |
| 顧客間の隔離 | この試験では同一セッション。下記で別セッションの相互拒否を確認。実環境の顧客間隔離は未検証 |

[初回の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52068214955) では Windows ARM64 ジョブが中断された。[4d211d3 の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52069078437) で 4 ジョブが成功。Ubuntu 24.04 x86-64 と ARM64 の VM でもそれぞれ上表の試験に成功した。Windows Server 2025 26100.34034 x64 と Windows 11 25H2 26200.10251 ARM64 では同じ PE を対応する ISA で使用し、画面外で保存と再読込に成功した。4 回の実行はいずれも終了 0、980 円、30 バイト。Windows のピクセル、ネットワーク越しの実操作、対象の日本語版 26H2 との一致は未検証。

### 画素行と飽和演算

手元の x86-64 Linux で `tools/host && tools/unit && tests/pixels` の対象を個別に実行。[固定 PE](../tests/pixelmix/SHA256SUMS) の実行は両 ISA ともインタープリター、固定 1 組とビルド後に生成した 8 組で終了 0。出力は各回 2,313 バイト、各 PE 合計 20,817 バイトがスカラー計算と一致。単体試験は 8 ビットの全 65,536 組について両 ISA の符号付き・なし飽和加減算、平均、最小、最大、符号付き比較、および ARM64 の符号付き・なしの絶対差を照合した。予約形式等 6 件では対応する診断値を確認した。

[242dcac の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52070076485) で 4 ジョブが成功した。整数 SIMD と画素演算では Ubuntu 24.04 x86-64/ARM64 の両 VM が各 ISA の PE を 9 回ずつ実行した。Windows Server 2025 26100.34034 x64 と Windows 11 25H2 26200.10251 ARM64 で固定入力に対応する同じ PE を実行し、各 2,313 バイトが一致、終了 0。いずれも英語の補助環境。

### 配送先を別セッションで同時に選択

手元の x86-64 Linux で `tools/host && tools/unit && tests/dispatch-tenants` を実行。現行の [HTTP 検査](../tests/web.c) と [2 セッションの待ち合わせ](../tests/two-seats.sh) を注文票と共有する。再実行した注文票も合格。`tests/pod-desktop` で ConfigMap から復元した同じ 2 本を使っても以下の結果を得た。

- 同時に 4 プロセスを実行。片方に横浜・大阪、もう片方に京都・神戸を設定した。一覧を開いたまま別の行を指し、切断・再接続を挟んでそれぞれの画像が一致した。
- 一覧の表示中と再起動後の各 1 回ずつ、双方の資格情報を相手のソケットへ提示。表示・更新・キー入力・切断の計 16 要求が HTTP 403 になった。正規の接続は継続できた。
- 保存した 4 ファイルのパスと UTF-16LE の内容を照合し、入れ替えた照合では不一致を検出した。各セッションの起動順を入れ替えて再起動し、両方向へ再送した。[画面 28 件](../tests/dispatch/tenants.sha256) はすべて一致した。
- 2 セッションは同じ OS ユーザーの管理下。ビューアーが別の資格情報や保存先を取得できる場合、Pod の外からの認可、ネットワークポリシーの実効性や物理ホストの隔離はこの試験では判定できない。

### 比較環境のクリップボード競合

2026-12-27 の [Server 2025 x64 の補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52072311404/job/161009710584) は、`editclock` の [クリップボードを空にする前の OpenClipboard](../tests/editclip/api.h) が失敗し、終了値 20 で止まった。競合相手は未特定。以後、専用の使い捨てデスクトップでこの関数を使う 9 件に限り、終了値 20、標準出力 0 バイト、残存ファイルなしが揃えば警告を記録し同じ SHA-256 の PE を初期状態から最大 2 回再実行する。毎回ファイアウォールの両方向を再検査する。操作中の失敗、観測値の差、タイムアウト、3 回目の失敗はそのまま不合格とする。

## 絵工房

2026-12-27。手元の Linux x86-64 で `tools/host && tools/unit && tests/stamp-files && tests/folio-ui stamp && tests/stamp-tenants`。同じ [x64・ARM64 の PE](../tests/stamp/SHA256SUMS) を使用。

| 項目 | 検査した結果 |
| --- | --- |
| 起動 | 同じ画面で東京店と大阪店を同時に開いた。起動順を逆にしても両店の配置が同じ。 |
| 操作 | [17 場面の照合](../tests/stamp/frames.sha256) を両順序で実施。色選択、押したままの移動、取り消し、保存、送信、切断後の再接続、取り込み、返信を確認。移動の合流に備え、ドラッグ中の各描画を確認してから次の入力を送る。 |
| 保存と再読込 | [4 通りの書き手と読み手](../tests/stamp-files) で 630 バイトの BMP を検査。[独立した検査器](../tests/stamp/verify.h) が 24 bpp の色、行の向き、ヘッダーを検査した。 |
| 再起動 | 受信後に片方だけが追加した点を含め、各店の絵が個別に戻ること、再送・返信ができることを確認。 |
| 同時利用 | [2 セッション](../tests/stamp-tenants) に異なる色を入力。[28 場面](../tests/stamp/tenants.sha256) と計 4 ファイルを照合し、逆の起動順で再開した。 |
| 隔離 | 相手の認証情報を用いた接続を初回と再起動後に双方で拒否。手元の専用保存先での確認に限る。実クラスタ、他の顧客の通信・全資源の分離は未検証。 |

[009bf70 の比較試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52074578094) では、外部通信を遮断した Windows Server 2025 x64 と Windows 11 25H2 ARM64 のそれぞれで、自分の CPU 用の `--check` と `--reopen` が終了コード 0。[Windows 側の検査器](../tests/stamp/reference.ps1) でも保存内容を確認した。いずれも en-US。Windows のウィンドウ操作、日本語版 26H2、物理 2 機での比較は未検証。

## 画像の転送と補間

2026-12-27。Windows Server 2025 x64 26100.34034 と Windows 11 25H2 ARM64 26200.10251 で、使い捨ての非表示メモリ DC に対する自作 PE の出力を採取。両方とも en-US。両 OS 間では 120 組すべての 96 個の 32 ビット値が一致した。未使用部分と末尾に格納した記録長も照合に含めた。日本語版 26H2 の実測はない。

| 最初の Windows 記録 | 対象 | Linux x86-64 で両 PE が同じ記録を返した組数 |
| --- | --- | ---: |
| [38f823c](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52071463897) | 転送、反転、重なり、透明色、アルファ、グラデーション、エラー | 24 / 24 |
| [aa4e35c](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52072311404) | HALFTONE、横縦の倍率、24 bpp | 20 / 20 |
| [44620d9](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52073893201) | 色、位置、元画像の保持 | 20 / 20 |
| [c55823e](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52075293811) | 拡大と縮小の組み合わせ、切り取り | 19 / 20 |
| [aa8c2bf](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52076852439) | 倍率、端、斜線、市松模様 | 18 / 20 |
| [4b87dcc](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52077641792) | 隣接する色、端の位置、高倍率 | 14 / 16 |

`tools/host && tools/unit && tests/native-entrypoints` で再現する。手元の Linux は仮想環境。x64 と ARM64 のインタープリターは全組で相互に一致。Windows とは 115 組が全項目一致し、5 組で 1 画素ずつずれた。以下は記録の先頭を 0 とする位置と RGB の 16 進値。

| 試験 | 位置 | Windows | Linux |
| --- | ---: | --- | --- |
| [横 4 → 9](../tests/gha49) | 22 | b0ad94 | b0ac94 |
| [横 4 → 11](../tests/ghb411) | 31 | 757e7f | 757d7f |
| [市松模様](../tests/ghbboard) | 53 | 979797 | 969696 |
| [横 3 → 13](../tests/ghc313) | 32 | 747a7d | 747a7e |
| [横 5 → 17](../tests/ghc517) | 17 | 636f78 | 636f79 |

[Windows 側](../tests/record-reference.ps1) は `observed.txt` を照合する。[Linux 側](../tests/native-entrypoints) は上記 5 組で差を表示して `expected.txt` も完全一致で照合する。それ以外は同じ `observed.txt` を使う。差のある組は互換性の合格数に含めない。被覆率を最も近い値にすると他の図柄にも差が出る。次に分けて確かめる点は、縦方向の平均値の精度と、拡大方向の重みを丸める位置。

## スレッドごとの通知

2026-12-27。手元の Linux x86-64 で両 ISA の [自作 PE](../tests/apcqueue) を各 1 本ずつ、全 12 組で試験。変更前は QueueUserAPC の名前 RVA 0x2122 で両方が停止した。[1548069 の Windows 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52079233783) の x64 と ARM64 の 96 ワードの記録が全組で一致し、手元でも両 PE が同じ値を返した。Windows は Server 2025 x64 と 11 25H2 ARM64 の en-US。日本語版 26H2 の比較は残る。

- [現在のスレッド](../tests/apcqueue) は 64 ビット引数、最終エラー、非通知の待機中に保留する動作を照合。[再入](../tests/apcnested)、[256 回の連続処理](../tests/apcrepeat) は別途確認した。
- [単一](../tests/apcwait)、[複数](../tests/apcmany)、[通知と待機](../tests/apcsignal) は戻り値 192 と、待機先をその後に取得できるかまで比較した。[NT 側](../tests/apcnt) ではゼロ遅延の最初の戻り値が 0 と 0x40000024 で相違。実際に実行を譲れたかを記録して解消した。ホストのスケジューラーが別のスレッドを選べる条件での再現性は未確定。
- [起動前](../tests/apcthread)、[待機中に届く 7 経路](../tests/apcwake)、[処理中に別スレッドを待つ場合](../tests/apclive)、[終了時の破棄](../tests/apcdrop)、[通知からの終了](../tests/apcexit) を検査。相手が動けないときに処理を進めるため、通知は通常のゲスト命令ループで実行する。
- `tools/host && tools/unit && build/objects && build/localwait && tests/native-entrypoints` で再現。[仲介側](../tests/objects.c) は別プロセスからの待機解除、範囲外の番号、不正なデータ長を拒否。[ワーカー側](../tests/localwait.c) はキュー上限、引数、スタック、SIMD、フラグ、浮動小数点状態と、他スレッドの有無による実行権の移動を確認する。

## 通常ファイルの完了通知

2026-12-27、[Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52080426617/job/161035604586) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52080426617/job/161035604280) の補助比較。自作の 12 組各 96 語を記録。手元の Linux x86-64 では、実装前に [結果取得のインポート](../tests/exwrite) と [既存の I/O に構造体を渡す経路](../tests/exsync) が両 ISA で終了 255。実装後は両 ISA の各語が両 Windows の記録と一致した。日本語版 26H2 での確認は残る。

- [書いた後に部分読み取り](../tests/exwrite)、[イベントを自由に使う場合](../tests/exevent)、[4 か所の完了](../tests/expair)、[完了関数から次の要求](../tests/exchain)、[発行元のスレッドだけが受け取る](../tests/exthreads) を比較した。4 か所の試験では完了を位置ごとに集める。到着順は不問。
- [イベントと結果取得](../tests/exresult)、[同期ハンドルの明示位置](../tests/exsync)、[追記と上書き](../tests/excursor)、[複製を使って元のハンドルを閉じる](../tests/exdup)、[ファイル自体の連続待機](../tests/exnotify) を確認。複製で位置を 12 に設定し、5 から 3 バイト書いても非同期では位置 12、長さ 8 だった。
- [読み取り専用と末尾](../tests/exerrors) では書き込み拒否で完了関数を呼ばず、読み取り時の EOF は発行元にエラー 38 と実長 0 を通知した。初版は両方を発行失敗にしており、記録の差から修正。[大きな転送](../tests/exlarge) は 16,513 バイトを全数検査し、読み戻した合計は 2,105,284。
- `tools/host && tools/unit && build/objects && build/localwait && tests/native-entrypoints` で再現。[仲介の単体試験](../tests/objects.c) は許可のないイベント、別のプロセスだけにある通知先、容量超過によってデータや通知状態が変わらないことを確認する。実装範囲は [設計](design.md#通常ファイルの完了通知) を参照。

## NT のファイル通知

[af63480 の Windows x64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52081746468/job/161039933445) で `ioapc` が 0xc0000005 で停止。手元の Linux では実装前にイベントと完了関数、非同期モードを使う 6 組が PE の検査で停止し、試作実装では同じ異常終了を再現しなかった。元の [x64 PE とハッシュ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/tree/af63480/tests/ioapc) は履歴に残した。

- 旧 x64 PE の関数開始位置は RVA 0x12e1。[試験の引数](../tests/ioevent/api.h) は所有しているオブジェクトと照合し、受け取ったアドレスは逆参照しない。[単一書き込み](../tests/ioalign) に縮小した比較を加え、関数を 16 バイト境界に配置した構成を両 ISA で各 1 回生成。Windows がこの整列を必須とするか、停止原因が整列に限られるかは未確定。
- [イベントを指定](../tests/ioevent) したときのファイル待機は 258、[省略](../tests/iohandle) したときは 0。最初の実装では両方 0 だったため、ファイルの状態を分離し [仲介の回帰試験](../tests/objects.c) を追加。

[9e6fee3 の再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52082397488/job/161042003908) では、x64 でも単一書き込みと完了関数の引数が確認でき、NT 関連 18 組が完走。手元の Linux では同期ファイルで EOF に届いた際の位置と、拡張結果取得の最終エラーを修正し、両 ISA で各 96 語が合った。[同じコミットの Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52082397488/job/161042003996) は 17 組一致。[iostate](../tests/iostate) の初回転送前だけ 0 を観測し、x64 の 258 と異なった。最初の待機以外の 95 語は共通で、Windows 側は観測した 2 種の完全な記録だけを受け付ける。手元は 258 に固定して試験。CPU 固有の差とは断定できない。

## I/O 完了ポート

2026-12-27、手元の Linux x86-64 で両 ISA の [最小試験](../tests/qcpost) が `CreateIoCompletionPort` の未対応で終了 255 になることを確認してから実装した。[Windows x64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52082397488/job/161042003908) の 20 組各 96 語に対し、初版で 4 組の差を検出。無効なハンドルでの一括取得件数、コールバックの併用拒否、EOF とゼロバイトの保留を修正し両 ISA で全 20 組一致。

- [手動送信](../tests/qcpost)、[一括取得](../tests/qcbatch)、[作成と閉鎖の繰り返し](../tests/qccycle)、[APC](../tests/qcalert)、[異なるスレッド](../tests/qcthread) を分離。識別子の上位 32 ビット、通知が届く順序、待機が時間切れになった場合を含めた。
- [ハンドル複製](../tests/qccopy)、[下位ビット](../tests/qcevent)、[関連付けの拒否](../tests/qcrebind)、[通知の抑制](../tests/qcnosig)、[12,521 バイトの照合](../tests/qclarge)、[二つのオープン](../tests/qcpair) は通常の仮想ファイルを使用。[仲介の単体試験](../tests/completion.h) で待機順、同時実行数、権限、キュー容量、古いファイルへの完了を個別に検査する。
- [Windows 11 ARM64 の初回](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52082397488/job/161042003996) では最初の 13 組が一致し、次の [qczero](../tests/qczero) が 5 秒で時間切れ。この PE は先に結果を無期限待機し、後から同じスレッドでキューを取り出すため、初期返却が保留なら進まない可能性がある。実際に停止した命令は未確定。この記録は Linux の回帰試験に残し、両 Windows の通常試験には [先に取り出す](../tests/qdzero) と [別のスレッドが取り出す](../tests/qdrelay) を追加した。初回の未実行分を成功数に加えていない。
- `tools/host && tools/unit && tests/native-entrypoints` で Linux の回帰試験を実施。Windows は一時ディレクトリと送受信遮断規則を使用する `tests/reference.ps1` から実行する。

[94dfdd9 の x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52083806853/job/161046492498) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52083806853/job/161046492428) で追加 6 組が完走。[別スレッドでの受け取り](../tests/qdrelay) と [APC による割り込み](../tests/qdwake) を含め各 96 語が一致した。

## 非同期の名前付きパイプ

2026-12-27。手元の Linux x86-64 で実装前に [読み取り](../tests/aqread) と [完了ポート](../tests/aqport) は作成時に終了 22、[取り消し](../tests/aqcancel) はインポート `CancelIoEx` で終了 255。実装後は両 ISA の 22 組が上記 Windows 補助環境 2 台の記録と各 96 語一致した。参照機の OS は英語版 Windows Server 2025 26100.34034 と Windows 11 25H2 ARM64 26200.10251。日本語版 26H2 は未検証。

- [早期接続](../tests/aqearly)、[分割](../tests/aqsplit)、[部分受信](../tests/aqmsg)、[別スレッドからの取り消し](../tests/aqthread)、[切断](../tests/aqeof)、[再接続](../tests/aqreconnect)、[完了関数](../tests/aqex)、[ポートに届く取消通知](../tests/aqportcancel) を含む。`tools/host && tools/unit && tests/native-entrypoints` で照合する。
- [仲介の単体試験](../tests/pendingpipe.h) で、同じ要求番号を使う二者の分離、転送量の上限、重複回収の拒否、イベントの権限と寿命、複製後の参照、完了順、最後のポート枠を照合した。
- `tests/named` は [発行側](../tests/asrequest) と [応答側](../tests/asreply) の x64 同士、ARM64 同士、相互 2 方向を 4 セッションで同時に起動。異なる 4 バイトと UTF-16 の文を各 32 往復し、各自の入力を正しく取り出せた。実行場所は同じ Linux x86-64 上。ペア試験は Windows 参照値の件数に含めず、顧客隔離の保証にも用いない。
- 残り 1 バイトのときに、先に保留した 2 バイトの書き込みを後の 1 バイトが追い越す事象を [単体試験](../tests/pendingpipe.h) で再現した。同一端点での先行書き込みを確認するよう修正し、領域の解放後に `ab`、`c` の順になることと先頭キャンセル後に後続だけが届くことを確かめた。これは仲介側の容量制限についての検査。Windows のバッファー確保量との一致は未検証。

### NT からのパイプ転送と通知順

2026-12-27、[3666a3b の x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52085787269/job/161052799067) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52085787269/job/161052799076) で観測した 31 組について、手元の両 ISA で次を比較した。`tools/host && tools/unit && tests/native-entrypoints` で回帰試験を実行できる。

- [イベント](../tests/anwait)、[NT の完了関数とイベント](../tests/anapcevent)、[コンテキストと出力先の分離](../tests/anport) は、転送の実装前に `STATUS_INVALID_HANDLE` を返した。ローカルパイプを転送先として判定した後は、14 組すべてで各 96 語が一致。
- Win32 追加 17 組は初回 14 組一致。[警告を返す完了関数](../tests/armsg) はエラー 234 を 0 に変更。[即時部分読み取り](../tests/arpartial) は受信バイトを保持し、呼び出し時の出力引数を 0 のままにした。[二件の取り消し](../tests/arportall) は後から出した要求の通知が先に届いた。修正後は 17 組すべて一致。
- 英語版の補助環境での観測で、発行した全要求に一般化できる順序保証は未確認。[仲介試験](../tests/pendingpipe.h) は 16 番目の枠でも、結果の取り出し待ち、別プロセスからの参照拒否、予約後に待機者が終了、最後のポートを閉じる場合を検査する。

### メッセージと非同期 I/O の待機

[e4dbc05 の x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52086988349/job/161056617410) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52086988349/job/161056617715) で採取した 41 組の各 96 語を、手元の Linux x86-64 上の同じ PE と比較した。対象日本語版の確認は残る。

- キューと待機は初回 25/29。[イベントとの同着](../tests/mwevents) と [APC との同着](../tests/mwapc) では未読の投稿を先に返し、後の待機でもイベントや APC を受け取れるようにした。[終了](../tests/mwquit) では取り出し直後にも上位語に 0x108 が残る。[引数不正](../tests/mwbad) では GetQueueStatus のエラーが 1004、Ex のフラグ 8 だけの場合に時間切れ。修正後 29/29。
- 非同期パイプの追加 12 組は初回 11/12。[完了ポートを持つメッセージパイプの部分読み取り](../tests/axportwarn) で、呼び出しは 997、パケットは 234、既に書き込まれた OVERLAPPED は 0x80000005 と 2 バイト。受付結果と完了を分離して 12/12。
- `tools/host && tools/unit && tests/native-entrypoints` で再現。仲介単体では [同時に届いた入力とイベント、別プロセスの入力](../tests/mailbox.c)、[入力待ちで未消費のイベントと不正なハンドル](../tests/objects.c) を検査する。

### 回覧板

手元の Linux x86-64 上で `tests/folio-ui courier` を実行。東京店 x64 と大阪店 ARM64 の起動順を入れ替え、[各 15 画面](../tests/courier/frames.sha256) と [両店の保存内容](../tests/courier/verify.h) を検査した。入力中の別店舗からの着信、確認待ちでの切断と再接続、逆方向の送信、終了と再起動、Ctrl+Enter での再送信が通った。

`tests/courier-tenants` は、同じ実行ファイル、イベント名、パイプ名、ファイル名を使った 2 セッションで「明日の打ち合わせ」「本日の棚卸し予定」を並行して交換した。各 11 画面、4 ファイルと再起動後の内容が一致。別のセッションの接続情報による要求を 4 回拒否し、取り違えた保存内容の検査も失敗した。ここで確認したのはテスト用中継と自作 PE の組み合わせ。実機上の顧客隔離、障害復旧、正規 Windows での同時操作は未検証。

4eedb7e の手元の全体試験では、Pod 定義から取り出した PE を使った再接続後の sakura-confirmed が一度 5 秒以内に届かなかった。同じコミットの同時利用試験を 6 回、続いて `tests/pod-desktop` と `tests/pod-tray` を再実行して成功。原因は未確定。待ち時間や画面照合条件を維持し、後続の試験では読み出しの終了値、取得したバイト数と回数を記録し、片側の失敗後ももう一方の終了を待つ。

### メッセージの既読状態と変更通知

2026-12-27。参照先は Windows Server 2025 x64 26100.34034 と Windows 11 ARM64 25H2 26200.10251（ともに en-US）。[最初の 15 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52089233251)、[変更通知 29 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52089495084)、[待機 22 組と通知 21 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52090350195) は各 PE の出力を取得した実行。修正後の手元の Linux x86-64 で同じ両 PE の各 96 語を照合した。

| 項目 | x64 PE 一致 | ARM64 PE 一致 | 確認した内容 |
|---|---:|---:|---|
| メッセージの履歴 | 15/15 | 15/15 | 既読、マスク、イベントと APC の優先順 |
| 終了要求と全対象待機 | 22/22 | 22/22 | 退出要求と通常投稿の区別、待機時間切れ後に残る通知 |
| ReadDirectoryChangesW | 28/29 | 28/29 | 名前、属性、終了、複製、IOCP、APC |
| 追加と同期発行 | 20/21 | 20/21 | 同期、置換、監視の継続条件、再列挙 |

[1 バイトずれ](../tests/fdalign) と [2 バイトずれ](../tests/feunaligned) の受信先では、両 Windows は呼び出し成功の後にイベント待機が時間切れとなり、取り消しも 1168 で失敗した。ここでは [公開仕様](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw) に従い 998 で拒否する。比較値 observed.txt と実装の期待値 expected.txt を別々に検査する。

`tools/host && tools/unit && tests/native-entrypoints && tests/watch-pairs` で再現する。[書き手](../tests/fwput) と [読み手](../tests/fwlisten) は各 CPU 版の組み合わせ 4 通りを同時に実行。両方向の起動順で 12 回ずつ、合計 96 回作成、改名、再読込、削除した。8 セッション分の未知入力 768 バイトと受信内容が一致した。別名の一時ファイルからの移動を使う。通知の分離は [専用試験](../tests/watch.c) で同じハンドル番号とバッファー番号を持つ発行元間でも検査する。物理 ARM64、最新版日本語 Windows、実クラスターは未検証。

### 共有書庫

手元の Linux x86-64 で `tools/host && tools/unit && tests/shelf-files && tests/folio-ui shelf && tests/shelf-tenants` を実行。同じ [自作 PE 2 本](../tests/shelf/SHA256SUMS) を使用した。

| 観点 | 試験で確認した結果 |
|---|---|
| 起動と操作 | 両起動順で [各 20 画面](../tests/shelf/frames.sha256) が一致。東京店の保存後、大阪店の一覧が自動更新された |
| 保存と再読込 | 4 通りの書き手と読み手で、同名の作成拒否、同一内容の置換検知、別ディレクトリへの移動、元の名前での再読込に成功 |
| 同時編集 | 競合した本文 2 件を保持。一方は上書きを拒否してから別名で保存し、改名して保管した |
| 再接続と再起動 | 競合中の切断と再接続後も下書きを維持。再起動後に他方の保管済み文書を戻し、反対の PE から開いた。保存された [パスと全バイト](../tests/shelf/verify.h) を別の読み手で検査 |
| セッション間 | 2 セッション同時、同一のミューテックス名、イベント名、文書名で各 [15 画面](../tests/shelf/tenants.sha256) を照合。接続情報の取り違えを 4 回拒否し、異なる本文 4 件を検査。両者のボリュームを交換した検査は失敗 |

[操作手順](remote.md#共有書庫で同じ文書を開く)。元の同一バイナリでの商用アプリ実行、実機と対象 Windows 上の一致、複数顧客の完全な隔離は未検証。

### 仮想 HKCU とディレクトリの変更通知

2026-12-27、`tools/host && tools/unit && tests/native-entrypoints && tests/watch-pairs && tests/watch-pairs registry`。照合対象は同じ PE の SHA-256 と 96 語の記録全体。手元は Linux x86-64、補助環境は en-US の Windows Server 2025 x64 26100.34034 と Windows 11 ARM64 26200.10251。日本語版 26H2 の実機での一致は未検証。

- [監視ハンドル 17 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52092405291)、[詳細通知 29 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52093643172)、[レジストリ 29 組](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52094356904) は手元の両 PE と両補助環境で一致した。Windows の [試験スクリプト](../tests/record-reference.ps1) は使い捨てプロファイルで `-DisposableRegistry` の指定を必要とし、試験専用のキーが既存なら開始しない。
- [値の書き手](../tests/kwput) と [通知後の読み手](../tests/kwread) は x64、ARM64 の全 4 組で起動順を反転した。各 12 回、合計 96 回の設定、照会、削除で実行時の 768 バイトが一致。ファイルの 96 回も通過。共有 HKCU は同じセッション内に限定した。[ハンドル番号の衝突、通知先を閉じた後の参照、登録枠の上限](../tests/keywatch.c) は仲介側を直接検査した。
- [複製時に元を閉じる試験](../tests/hdtransfer) では Windows x64 が同じ番号を直ちに再利用し、試作側は古い番号を無効にした。番号の再利用に依存するプログラムに差が残る。公開仕様にないオプション 8 も未対応。

### 4 プロセスの作業一覧と追加の比較

2026-12-27。手元の Linux x86-64（gVisor 上）で同じ [x64・ARM64 PE](../tests/kanban/SHA256SUMS) を各 2 本ずつ解釈した。`tools/host && tools/unit` の後に以下を実行する。物理ノード、日本語版 Windows 11、実クラスタは未検証。

| 項目 | 手元で確認した範囲 | 再現 |
|---|---|---|
| 起動 | 2～4 本、別々の引数、逆順起動、4 窓の全 24 通りの重なり順 | `tests/group`、`build/groupdesk >/dev/null` |
| 操作 | 日本語の追加、選択、優先度、移動、削除確認、入力中に切断して復帰 | `tests/kanban-ui` |
| 保存と再読込 | 仮想 HKCU の 472 バイトを ID、優先度、文字列、未使用域まで独立に照合 | `tests/kanban-ui` |
| 再起動 | 別の起動順で読み直し、削除・再編集後にもう一度復元 | `tests/kanban-ui` |
| 同時利用 | 同名の共有メモリと待機イベント、別々の日本語タグ、8 本の PE | `tests/group` |
| セッション間の拒否 | 2 画面で相手への画面取得、差分取得、入力、切断を拒否。入れ替えた保存先も不一致 | `tests/kanban-tenants` |
| Pod 定義 | 同一 ConfigMap、3 CPU 指定と 3 保存方法、取り出した argv でローカル実行 | `tools/oci && tests/pod-kanban` |

[最初の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52096632899) と [追加の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52097738354) は Windows Server 2025 x64 26100.34034 と Windows 11 ARM64 26200.10251 の en-US。型付きレジストリ読み取り 37＋29 組とファイル割り当て・通知 41＋40 組は両参照記録と手元の両 PE の 96 ワードを比較した。収集時点のコミットと互換処理の追加時点は異なる。新しい検査は `tests/native-entrypoints` と `tests/record-reference.ps1` に含めた。版固有の差、顧客間の隔離全体、商用提供可否は判定していない。

[Win32 と NT の書き込み・割り当ての追加比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52099429798) でも同じ 2 環境を使った。レジストリ 16 組、ファイル 48 組では各 96 ワードが両 Windows と実装更新後の手元 Linux の両 PE で一致した。文字列の終端、指定したバイト数、同じファイルを短くした後と再度開いた後の違いを含む。さらに境界付近の再設定を比較する 28 組は観測値の収集中。

### インストール済みファイルの共有と重なった窓

2026-12-27、手元の x86-64 Linux 上。`tools/host && tools/unit && tests/group && tests/process-libs && tests/install-folio && tests/installed-group` で確認する。

- [a453a0f の両 Linux ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52102033824) は固定 2 画面の重複ファイル拒否で停止。共有する範囲を修正し、手元で同じ試験に合格した。両 CI の合格記録には含めない。
- 3・4 番目のプロセスで別々の DLL をロードし、コールバック列を比較した。別プロセスにある同名 DLL、Machine の相違、4 番目だけのファイル不一致は拒否した。
- 左に受信 1 窓、右に重なった保管 3 窓を表示し、選択、最初の 2 窓の終了、残った保管窓での再読込と独立した表示を両起動順で照合した。画像は [5 枚の SHA-256](../tests/tray/overlap.sha256) を使用。受信 2 窓の前面競合は終了コード 13 まで確認した。
- [4 窓の検索](../tests/zgroup) は各位置に同一 ISA または交互の ISA を割り当て、42 件ずつ記録した。起動順で検索し続けていた問題を修正。参照 Windows での照合は別途行う。
- [長さの境界](../tests/rsend) 28 組のうち、長さ 0 にしてから書く 3 組でファイルを閉じる前の割り当てに x64 参照環境との差があった。追加試験の初版は 96 語目の件数欄またはプロセスの IPC 上限に達したため集計から除外。新しい試験は 1 ファイルごとに 2 ハンドルで比較し、上限を変えずに 1 プロセスの記録を 60 または 84 語に抑えた。

[94c47b9 の参照ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52103374101) は 4 窓の結果を検査する PowerShell の追記時に一部を二重に挿入したため構文解析で停止した。Windows での実行記録には含めない。直前の正常版から差分を適用し直した。

### 10 ファイルの配置とファイル割り当ての指定

2026-12-27。`tools/host && tools/unit && tests/dirwalk && tests/install-deskpack && tests/kanban-ui installed`。手元の x86-64 Linux 上で同じ x64、ARM64 の PE を使った。各試験は自作コード限定。

| 項目 | 手元での観測 |
| --- | --- |
| 起動 | 双方向で 5 ディレクトリ、10 ファイルを原本と照合。配置した EXE と DLL のみで 4 プロセスの検索 42 件、共有メモリ、DLL コールバック順を確認 |
| 操作 | 両方の起動順でカードの入力・受け渡し・切断と再接続を画像と照合 |
| 保存と再読込 | その都度アプリを削除した後に HKCU の 472 バイトを確認。4 種のファイルを個別に変更すると検査・削除が 5 で失敗し、比較したボリュームは不変 |
| 再起動 | 再インストールを挟んだ 2 回の再開でカードを再表示。初回の配置時に 1 バイト不足すると最後の DLL の書き込みで失敗し、既存の 14,849 バイトの資料だけを保持。空きがちょうどの場合も検査と削除が完了 |
| 同時利用 | `tests/pod-kanban` の 2 セッション・8 プロセスを手元で再試験。`tests/pod-kanban x86_64` と `tests/pod-kanban aarch64` は配置手順も含めてそれぞれ 1 セッションで確認 |
| 隔離 | 2 セッションで別の HKCU と 4 回の接続拒否を確認。これだけでは顧客間隔離の合格にならない。実クラスター、ベアメタルと対象日本語版は未検証 |

`dirunit` のファイル抽出用のモードが旧試験用の `p`、`x` と衝突した。後続の番号がある場合だけ選ぶよう修正し、破損状態の拒否と配置の両試験を再実行した。

[94c47b9 の再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52103374101) は Linux 両ジョブに合格。[ddc76b6](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52103723936) の Windows x64 参照ジョブでも 4 窓の結果が一致した。ファイル割り当ては手元の両 PE で境界 28 組、再書き込み 28 組、Win32 と NT の指定 22 組が x64 参照環境と一致。境界 28 組は先の ARM64 参照結果とも一致し、固定比較に加えた。追加 24 組の追記は手元の両 PE で記録を照合した段階。

### 連続書き込みと窓の検索

[1326d5d の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52105443776) で Linux 2 環境と英語版 Windows 2 環境のジョブが完了。ファイル情報 78 組と 4 窓の検索 42 件が一致した。新たに採取した連続書き込み 24 組は Windows Server 2025 x64 と Windows 11 ARM64 の記録が一致した。手元 x86-64 Linux の両 PE では 64 KiB だと 23 組が一致し、実装変更後に 128 KiB を指定して 24 組すべてが一致した。容量別試験は Windows との比較から外している。日本語版 Windows 11、物理ホスト、実クラスタでの結果は未検証。

### 付箋と画面の検査

[471513d の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52107920420) で Windows 11 ARM64（25H2、26200.10251、en-US）と Windows Server 2025 x64（26100.34034、en-US）から配置 24 組と表示遷移 28 組を採取した。48 組は相互に一致。3 組で最小化成功時の最終エラー値、1 組で復元通知のフラグが異なった。変更後、手元の x86-64 Linux で両 ISA の PE が Windows 11 側の 52 組と一致した。最大化の比較では `--monitor 1024x768` を指定した。日本語版 Windows 11 での照合は未検証。

- `tools/host && tools/unit && tests/sticky-ui` で開始順を反転し、4 窓を完全に重ねてから切り替え、入力中の切断、再接続、再配置、保存、再起動後の再読込、未保存変更の破棄を検査した。表示は 13 枚の PPM の SHA-256、4 ファイルはホスト側で各 104 バイトを照合した。
- `tests/monitor` は両起動順で 6 通りの単独描画、3 通りの 2 プロセス、2 通りの 4 プロセスを検査した。全画面の四隅、範囲外、最小化から最大化、通常位置への復元が対象。1,920×1,080 は単独で許可し、2 プロセスでは起動前に拒否する。この境界で初期化前の行幅を使っていた不具合を直した。
- `1326d5d` の手元の検査では OCI 作成中にプロセスが終了したため、同じ作業用コピーで `tools/oci` から後の工程を再実行した。Pod 手順はローカル試験で、物理クラスタでの検証には含めない。

### 窓の操作と表示条件

[38b0377 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52111161112) で Windows 11 25H2 ARM64（26200.10251、en-US）と Windows Server 2025 x64（26100.34034、en-US）から 61 組を取得した。この CI は追加分の観測を実施し、照合は後続の実装で行った。モニター照会 26 組は相互に一致。窓の状態 35 組のうち 27 組に差があり、主に最前面になったか、非表示後もアクティブなままか、最小化成功時に最終エラーが残るかが異なる。双方の記録を `observed.txt` と `server.txt` に分けた。画面 1,024×768、作業領域 1,024×720 に合わせ、後者の 35 組に `--no-foreground` を付けて Windows 11 と比較した。日本語版 26H2 は未検証。

- 手元の x86-64 Linux で配置 24 組、表示遷移 28 組、モニター 26 組、窓の状態 35 組を照合。自作インタープリターで 113 組 × 2 ISA、各 96 ワードが Windows 11 の記録と一致した。`tools/host && tests/native-entrypoints` に含む。
- `tests/monitor` で 320×192 と 1,024×768、各 2 起動順 × 2 役割。`viewpeer` は自作の 2 PE がイベントで同期し、窓の作成、表示、画面外への移動、最小化、最大化、復元、非表示、破棄を 10 段階で検査する。別所有者による書き換えの拒否は本実装の制限。詳細照会の返信上限が 0 だった問題を直し、同一の PE で 8 通りに合格した。
- `tests/sticky-ui` は拡大画面での入力と切断、4 件の最小化をひとまとめに送る操作、全最小化状態からの復元、最大化の記憶、再配置を追加した。両起動順で計 19 種の PPM のハッシュと保存内容を検査した。操作は HTTP の自作試験クライアント、ブラウザー上の手動確認は未実施。

### システムコマンド、DPI と窓枠

[ae9b299 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52114249537) は Linux の両ホストと英語版 Windows 2 環境で合格。DPI 39 組、システムコマンド 14 組は参照値を採取した。各試験の Windows 側は CPU の一致する PE だけを実行した。

| 比較対象 | 観測 | ローカル Linux x86-64 での確認 |
|---|---|---|
| Windows 11 25H2 ARM64 26200.10251 en-US | 1024×768、作業領域 1024×720、前面化なし | 補正後に両 ISA の 53 組 × 96 ワードが全て一致 |
| Windows Server 2025 x64 26100.34034 en-US | 同じ画面サイズ、前面化あり | Windows 11 と共通の 39 組。別値になった 14 組は `server.txt` に保存 |
| 日本語版 Windows 11 26H2 26300.10253 | 未検証 | 未検証 |

- `dzmetric48`、`dzmetric72`、`dzmetric110` の差は最小幅、文字とメニュー記号の寸法など。Server 側の低 DPI で見えた下限を Windows 11 側で除いた。単一の DPI 倍率でカーソルと文字を変換できない。`wy` の差は 11 組。前面の所有とアクティブ状態を分け、前面化を許されない窓が最小化されても自スレッドのアクティブ状態を保持できるようにした。Windows 11 の値は `observed.txt`。`tests/native-entrypoints` は両 ISA で完全一致を要求する。
- `tests/packed.c` で ARM64 BSL の最小再現を追加。`nchitmain` を含む 6 組で停止した命令を修正した。`ncbase` 以下 52 組は Linux で各 PE の出力を比較し、全件 384 バイトで一致。自作の [予定表](../tests/almanac) は担当月と起動順の 4 通りで 18 種類の画面が一致した。操作、別プロセスとの件数共有、移動、8 方向のサイズ変更、再接続を確認した。予定表の保存と再起動復元は対象外。
- 4 窓を連続で最小化した際に 1 窓が残る現象を確認。前面化を 170 ms 遅らせると同じ宛先へ後続の最小化が繰り返し届いた。`tests/groupdesk.c` は入力を受け取る前後の時刻を進め、170 ms 後も順序が守られ、完了時と期限経過時に解除されることを検査する。修正後は遅延時にも宛先が 3、2、1、0 と推移し、切断後の復帰まで完了した。

### システムメニューと非クライアント領域の比較

[参照記録の取得](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52119409404) は `c7485c3`。以下はその値を使った後続の実装修正と再試験。1 組は 96 個の 32 ビット値。Linux では `--monitor 1024x768 --work-area 1024x720` を指定した。`tools/host && tests/native-entrypoints` で両 PE と `observed.txt` を照合できる。

| 試験 | Windows 11 25H2 ARM64 26200.10251 en-US と修正後の手元 Linux x86-64 | Windows Server 2025 x64 26100.34034 en-US と Windows 11 で異なる組 |
|---|---|---|
| [窓の作成・サイズ変更・ヒット判定](../tests/ncbase/api.h) | x64、ARM64 とも 52/52 | 復元時のフラグ 5 組 |
| [DPI ごとの寸法と最終エラー](../tests/dmbase/api.h) | 両方 43/43 | 文字寸法等の連続測定 34 組 |
| [システムメニューの照会・変更](../tests/sybase/api.h) | 両方 48/48 | 0 組 |
| 日本語版 Windows 11 26H2 26300.10253 | 未検証 | 対象外 |

`tests/record-reference.ps1` は Server の 39 組に限り `server.txt` を使う。Windows のメニュー初期値には既定の項目がなく、組み込みの記号を持つ項目では GetMenuState に上位フラグが現れた。削除後の項目番号、無効な HMENU、無効な位置で返る値と最終エラーを区別した。表示前後や復元後の状態遷移も記録に含む。

[予定表のメニュー操作](remote.md#タイトルから窓を操作する) ではタイトルを右クリックした後に切断すると、マウスボタンは既に上がっているためメニューだけが残った。切断時に追跡を取り消すよう修正し、再接続後の画面と操作前の画面の一致を試験した。`tests/groupdesk.c` では同一デスクトップ内の別プロセスによる表示、入力所有権のない表示、予約ビットと区切り線の選択を拒否し、表示位置を画面内に制限することを検査する。顧客間隔離の判定は別に行う。

### アプリメニューと寸法の追跡

[参照記録を取った実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52124441614) は `f80dace`。英語版 Windows 11 25H2 ARM64 26200.10251 と Server 2025 x64 26100.34034 で両 CPU の自作 PE をそれぞれ実行した。111 組すべてで 96 語の記録が両 Windows 間で一致。以下はこの値と後続変更を手元の x86-64 Linux で比較した結果。`tools/host && tests/native-entrypoints` を使い、同一 PE を 1024×768、作業領域 1024×720 で実行する。

| 対象 | x64 PE | ARM64 PE | 残る差 |
|---|---:|---:|---|
| [アプリのメニュー](../tests/msbase/api.h) | 58/58 | 58/58 | 上記の観測範囲で一致 |
| [窓枠と寸法制約](../tests/nxbase/api.h) | 49/53 | 49/53 | 固定枠の左右の一部分 |
| 日本語版 Windows 11 26H2 26300.10253 | 未検証 | 未検証 | 比較環境が必要 |

子の HMENU を先に破棄した場合、IsMenu は失敗するが親は子への参照を保持し、孫のハンドルは親を破棄するまで有効だった。項目の変更時の既定状態、寸法コールバックから戻った後の最大化、クライアント縁が入らない小さな窓の寸法も修正した。上記の比較で残った `nxfixed2`、`nxfixed3`、`nxfixed4`、`nxpanel2` は、下記の位置と寸法を変えた追加試験で再検査した。

### 交換カードと埋め込みメニューの試験

2026-12-27。手元の Linux x86-64 で `tools/host && tools/unit && tests/indexcards-ui`。2 つのアプリが同じデスクトップを使う。起動順、担当の組み合わせは 4 通り。[操作手順](remote.md#交換カード) と [比較に使う画像の SHA-256](../tests/indexcards/frames.sha256) を収録した。

| 項目 | 観測 |
|---|---|
| 起動 | 2 本の PE から別々のタイトル、メニュー、入力欄が表示された |
| 操作 | マウス、F10、アクセラレーター文字、選択とコピー、貼り付け、ラジオボタン、重要印を照合。メニュー中の切断と再接続を含む |
| 保存と再読込 | 送った「海辺の朝」と返信「山の夕方」を別プロセスから開いた。編集中の変更を破棄して保存時の内容に戻せた |
| 再起動 | 2 通の保存先を引き継ぎ、保存時と逆の ISA が両方の文書を復元。4 通りとも 24 場面を照合 |
| 同時利用 | 1 セッションで x64 と ARM64 の 2 プロセスが窓メッセージ、ファイル、クリップボードで連携 |
| 顧客間の隔離 | この操作では未検証。独立した [隔離試験](../tests/tenants) と区別する |

[リソースとショートカット 64 組](../tests/mrbase/api.h)、[座標と窓移動 22 組](../tests/mbbase/api.h)、固定枠 14 組は、両ゲスト ISA の記録をバイト単位で照合する。座標試験のうち 6 組で ARM64 ST1 の未実装を再現した。[単体試験](../tests/packed.c) を先に失敗させ、実装後に全 22 組の一致を確認した。Windows での照合結果は次節に記載した。[境界試験](../tests/menuunit.c) では、短い標準・拡張テンプレート、読み取り領域の末尾、再帰と文字数の上限、不正なフラグ、キーの文字コード変換を検査する。

[Pod 定義からのローカル試験](../tests/pod-apps) は予定表、交換カード、付箋で新規起動と保存先の再利用に合格。`any`、`x86_64`、`aarch64` それぞれで `ephemeral`、`new`、`resume` のコマンドとセキュリティ設定を照合した。既存の `tests/pod-kanban` も 4 プロセスで 2 回の再起動、別々の 2 セッションで合計 8 プロセスの動作に合格。Kubernetes ベアメタル上の動作と別顧客間の強制隔離は未検証。

### 座標とメニュー資源の再比較

[7457c2c の Windows 参照記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52128517157) を 2026-12-27 に取得した。参照先は Windows 11 25H2 ARM64 26200.10251 en-US と Windows Server 2025 x64 26100.34034 en-US。以下は修正後の手元の Linux x86-64 で `tools/host` と [該当する比較試験](../tests/native-entrypoints) を実行した結果。各 PE を 96 個の 32 ビット値で比較する。

| 試験 | x64 PE | ARM64 PE | 確認した点 |
|---|---:|---:|---|
| [固定枠の移動と寸法変更](../tests/nybase/api.h) | 14/14 | 14/14 | キャプション下の境界が画面位置に依存しないこと |
| [テンプレート、クラスとキー](../tests/mrbase/api.h) | 64/64 | 64/64 | 資源の再利用、無効時の通知、終了順 |
| [メニューと窓の座標](../tests/mbbase/api.h) | 21/22 | 21/22 | 項目の高さ、区切り線、移動、外したメニュー |
| [従来の窓枠・寸法制約の再試験](../tests/nxbase/api.h) | 53/53 | 53/53 | 以前の左右の 4 件も一致 |
| 物理 Linux 2 種と日本語版 Windows 11 26H2 | 未検証 | 未検証 | 実行先が必要 |

クラス ATOM の 4 組と標準テンプレートの子 HMENU の 6 組は、実行ごとに値が変わるため、生の値をログに残し、該当する 1 欄の範囲を検査して正規化した。別の試験 `mgpopup0` と `mgpopup1` では同じプロセス内で子の実ハンドルと項目 ID の等価性を直接調べる。

`mbsub` の未表示の子メニューで初回は MenuItemFromPoint が −1 を返し、Windows の −3、−4 と食い違った。[追加の試験](../tests/mgbase/api.h) で所有窓の座標とクライアント領域の原点を切り分けた。修正後は両 PE が [Windows の記録](../tests/mbsub/observed.txt) に一致し、差を許容する分岐を削除した。

### ショートカットとポップアップを使う手紙

手元の Linux x86-64 で `tools/host` の最適化ビルドを使った。`tests/indexcards-ui resources` は 22 場面、`tests/indexcards-ui popup` は 19 場面を各 4 通りで照合する。開発途中に編集の要求と受信通知の番号が重なり、相手が手紙を受け取れないことを検出した。受信通知の次から新しい番号を割り当て、修正したソースから各 PE を一度生成した。

| 項目 | 結果 |
|---|---|
| 起動 | 自作の日本語メニューとキー表を PE から読み、両プロセスの窓を表示 |
| 操作 | 3 階層の移動、左開き、無効なショートカット、Ctrl+S、Ctrl+R、右クリック、F2、F3、選択、切断時の取り消しを照合 |
| 保存と再読込 | 「海辺の朝」を相手が取り込み、色と重要印を付けた文面を送受信 |
| 再起動 | 両役の ISA を入れ替えて保存した手紙と返信「山の夕方」を再表示 |
| 同時利用 | x64 と ARM64 の 2 プロセスを 1 セッションに置き、F5 と F6 で連携 |
| 顧客間の隔離 | この画面試験では未検証。窓の所有権、捕捉、破損したデータ、8 段の上限は [仲介側の単体試験](../tests/groupdesk.c) で別に検査 |

`tests/pod-apps` は予定表、交換カード 3 版、付箋の 5 種で ConfigMap のハッシュ、新規起動と保存後の再開を手元で確認した。[ポップアップの自作 PE 16 組](../tests/tkbase/api.h) と [座標の 18 組](../tests/mgbase/api.h) は [f904961 の実行ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52140207152) から 96 語の記録を取り出した。Windows 11 ARM64 25H2 26200.10251 と Windows Server 2025 x64 26100.34034（ともに en-US）で 34 組すべてが同じだった。修正後の手元の実行でも双方の PE がこの記録に一致した。次回から Windows 側と Linux 側で同じ値を検査する。

### 同じ注文票で窓とメッセージ処理を比較

2026-12-27、手元の Linux x86-64 で最適化した自作インタープリターを使用。`tools/host && tools/unit` の後、次の 4 つを同じシェルから個別に実行できる。各試験で x64 先行、ARM64 先行の両方を実行し、[共通の 37 枚の SHA-256](../tests/form/frames.sha256) と再起動前後の保存内容を検査した。

| コマンド | 窓と入力を処理する経路 | x64 先行 | ARM64 先行 |
|---|---|---|---|
| `tests/folio-ui form` | アプリが窓を作り、キーを判定 | 37/37 | 37/37 |
| `tests/folio-ui formnav` | アプリが窓を作り、IsDialogMessageW がキーを判定 | 37/37 | 37/37 |
| `tests/folio-ui formdlg` | PE 内の DIALOGEX から生成し、アプリがメッセージを取得 | 37/37 | 37/37 |
| `tests/folio-ui formmodal` | PE 内の同じ定義から生成し、DialogBoxParamW がメッセージを取得 | 37/37 | 37/37 |

- 起動時は両方の窓と編集欄を確認。モーダル版には GetMessageW、DispatchMessageW、IsDialogMessageW のインポートがない。入力待ちと二つの窓の連携はランタイムが実行する。
- 操作は「日本」の変換、数量の変更、Tab と矢印による選択、Ctrl+S、クリップボード、取り消しを含む。選択中に接続を切り、再接続後も同じ選択が残ることを確認した。
- 保存と再読込はボリュームの内容を窓とは別に検査。再起動後は東京店と大阪店の下書きをそれぞれ復元し、両店舗から再送した。WM_COPYDATA の処理結果はダイアログの結果欄を通じて送信元へ戻る。
- 同時利用は同じセッションの 2 プロセス。物理 ARM64 ノード、対象の日本語版 Windows 11 での操作は未検証。画面の比較対象は従来の自作アプリの描画記録。
- セッション間の分離は [専用試験](../tests/two-seats.sh) で別に検査した。4 版とも 2 セッションに各 2 プロセスを置き、異なる品名のコピーと貼り付け、注文の送受信、4 ファイルの内容、起動順を入れ替えた再開、相手の接続情報に対する拒否を確認した。顧客が任意のバイナリを投入できる条件での隔離と物理クラスタでの検証は残る。
- [キー処理の 77 組](../tests/dgbase/api.h)、[ダイアログの 36 組](../tests/dibase/api.h)、[メニュー端の 8 組](../tests/gebase/api.h) は手元で 96 語の記録を両 PE 間で照合した。WM_GETDLGCODE を受け取った一般の窓で止まっていたため、通常の窓の既定処理とコントロール固有の処理を分けた。

### 共有マウントでの起動とタイマー待ち

2026-12-27 UTC、手元の Linux x86-64 で自作 AMD64、ARM64 PE をインタープリターで確認した。物理 ARM64 と対象の日本語版 Windows 11 は未検証。

- `timeout 35 tests/isolation` で、起動側が既に 2 バイト読んだ PE を削除して 1 回、同じパスに異なる内容を置いてもう 1 回実行した。元の読み取り位置と両回の出力、終了コードを確認した。書き込み可能な記述子、標準ストリーム、桁あふれ、先頭のゼロ、末尾の文字は拒否した。共有マウントでのパスの再解決に伴う誤読を再現した後の修正。
- [モーダルループの 17 組](../tests/dtbase/api.h) は 96 語の記録を両 PE 間で照合。`tools/modal-usage` はダイアログとポップアップで 250 ms のタイマーを使い、呼出回数と結果を検査してから実時間、ピーク RSS、CPU 時間を TSV で出力する。起動と終了を含む。デスクトップのアイドル時や切断時の数値とは分ける。

### 最終エラーと通知順の再比較

- [89d9990 の Windows x64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52145237398/job/161243229423) と [8debbc7 のタイマー比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52146425214/job/161247026258) は Windows Server 2025、26100.34034、en-US。自作 PE の記録を手元の Linux x86-64 で修正後に照合。キー操作 77、ダイアログ 36、メニュー 8、タイマー 17 組の値が両 PE で一致した。ボタンと編集欄など既存の 71 組も両 PE で再確認した。対象の日本語版 Windows 11 は未検証。
- [250 ms 待ちの計測行](modal-usage.tsv) は 8debbc7 での 1 回ずつの測定。待機の前後にプロセスの準備と終了が含まれる。時間の保証や顧客数の見積もりには使えない。
- [確認画面 28 組](../tests/bxbase/api.h) は手元で両 PE の 96 語を照合した。自分の UI スレッドのタイマーから PID、クラス、表題を検査し、その窓の操作だけを行う。ボタンの有無、可視性、ラベルの有無、フォーカス、既定 ID、戻り値、終了後の HWND を記録する。補助 Windows との比較は別に行う。

### 保存確認を含む注文票

2026-12-27、手元の Linux x86-64、同一セッション内で AMD64 と ARM64 の PE をそれぞれ解釈実行。再現は `source tools/workspace-env` の後に `tools/host && tools/unit && tests/folio-ui formreview && tests/review-tenants`。注文票から確認画面に遷移する 2 段階の操作で、親子の最上位窓を同時表示する試験は残る。

| 項目 | 観測 |
|---|---|
| 起動 | 起動順を入れ替えても東京店と大阪店の窓を同じ位置に表示 |
| 操作 | Ctrl+S、Tab、Enter、Esc、マウス、確認中の切断と再接続。15 種の画像を照合 |
| 保存と再読込 | キャンセルなら入力を維持し、終了後のファイルは 0 件。「はい」なら 2 件を独立した検査器で照合。「いいえ」なら「玄米茶」への変更を破棄 |
| 再起動 | 両方の注文を読み戻し、WM_COPYDATA で往復。再度の起動でも同じデータ |
| 同時利用 | セッション 2、各 2 PE。片方が「はい」に移動したまま他方はキャンセルと再確認 |
| セッションの境界 | 別セッションの操作と閲覧が拒否され、接続し直しても両者の選択が独立。「煎茶」「抹茶」を同名の 4 ファイルに保存し、相手側の検査条件では失敗した |

[初回の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52148255298) では Linux の両ジョブが完走。両 Windows は `bxbase` が step 50 で停止した。ボタンの検索を前提にせず、フォーカス、子、ID と通知を列挙して Enter で閉じる [独立した最小試験](../tests/bxinspect/client.c) を追加。両 PE 間で一致していても Windows と一致したとは扱わない。

### ダイアログの照合と日本語の短いバッファ

- [89d9990 の補助 Windows](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52145237398) でキーボードによる移動等 77 組、未表示メニューの境界 8 組、ダイアログ初期化等 36 組の両版、計 242 件の SHA-256 と観測記録を確認。両 OS の記録と修正後の手元の両インタープリターが各 96 語で一致した。`tests/native-entrypoints` と `tests/record-reference.ps1` に固定した。
- [2760673 の再現](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52149409843) では両 Windows とも単独の OK ボタンの子 ID が 2、既定 ID が 1。ボタンを本文より先に生成し、子 ID と終了結果を区別した。`bxbase` は ID 1 の子を要求して自ら終了する元の PE を保存。出力 0 バイト、終了 50 を検査する。このため当時の CI は失敗。子を列挙する試験と他の 27 組は計 56 件のハッシュを確認し、実測値を固定。ID 2 の子を押す試験も追加した。
- [awjp](../tests/awjp/client.c) は「日本A」を EDIT に設定する。UTF-16 の長さ 3 をそのまま返す初版では領域が足りなかった。x86-64 Linux で初回の修正後は長さの見積もり 6、実際の文字列 5 バイト。さらに通知を補正し、両 PE とも実際の長さ 5 を返した。容量 1〜8 を順に試し、[独立した検査器](../tests/check-ansi) が各バイト、NUL と番兵を照合した。日本語 Windows の実測値は未取得。

### 属性エラー、文字の計測と行差分

- [8debbc7](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52146425214) の GitHub 4 ジョブは成功。タイマー 17 組の両版について SHA-256 と各 96 語を確認し、Linux の両インタープリターと一致した値を回帰試験に追加。手元ではインストール済み作業一覧の逆順起動でメモリ確保に失敗したため、このコミットの一括成功には数えない。
- [4a7af23](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52151071026) の Linux 2 ジョブは成功。補助 Windows 両方で OK ボタン操作と ANSI 53 組、計 108 件のハッシュと記録を確認した。長さを調べる通知順、短いクラス名のエラー、空の EDIT の最終エラーを修正後、両 PE と一致した。
- 同じ Windows ジョブで `ntpath` の 9 語に差。作業ディレクトリ移動後、存在しない対象等 3 件で [NtQueryAttributesFile](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntqueryattributesfile) が失敗すると、対象領域がゼロになった。[従来の記録](../tests/ntpath/observed.txt) と [今回の記録](../tests/ntpath/cleared.txt) の全 96 語を分けて保持する。原因は未確定。ランタイムは元の番兵を保つ。両 API の全出力バイトと直後 4 バイトを測る [最小試験](../tests/ntattr/client.c) を追加した。
- 文字配置 40 組のうち画素比較の 8 組が試作時に 100 万命令を超えた。非圧縮 32 ビット DIB を DWORD 単位で直接比較する試験に更新し、上限は変更せず両 ISA とも完走。`tests/check-draw` で文字矩形外の全画素を含む結果を検査。日本語の `txjp` は「日本A」の幅 40、高さ 16、処理量 5 バイトと 3 UTF-16 単位。両 PE で A/W の画素が一致。日本語 Windows は未検証。
- `tests/kanban-ui installed` の逆順は単独でも再現した。差分送信を変更後、手元で順方向と逆方向の 4 プロセス、編集、切断・復帰、保存と 2 回の再起動が成功。`tests/compose.c` は送信中の失敗、空フレーム、全 384 行の各バイト、再構成を照合する。

### 空文字、矩形の下端、ファイル失敗時の出力

- [dfe202bc の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52153922807) は 4 ジョブとも失敗。Linux の両 VM でフォント未指定時の診断が消えた。手元で再現し、診断を戻して [描画の正負両試験](../tests/render) に合格した。
- 同じジョブの補助 Windows 2 台から、[配置 40 組](../tests/txbase/api.h) と [属性失敗](../tests/ntattr) の両 ISA の SHA-256 と各 96 語を確認。明示長 0 と空の終端文字列の違い、末尾の改行、下端と一致する行、最終エラーを修正。手元の両命令解釈で配置 38 組が一致した。`txwrap` と `txwords` は単語境界の右端の比較が異なるので、両方の完全な記録を残した。[同じ字形を繰り返す試験](../tests/txedges) で字幅の影響を分ける。
- 属性取得の失敗 3 件では、両 Windows とも BASIC の先頭 36 バイトだけが 0 になり、後続 8 バイトと FULL の全域は番兵値のままだった。手元では BASIC も変化しない。[名前変更](../tests/ntrename) の同名衝突では返却値は共通だが、Server x64 だけが IO_STATUS_BLOCK の 2 欄を保存した。[ディレクトリ通知](../tests/fxfull) の FileNameFlags は ARM64 の作業領域で 0 を観測。従来の記録も残し、レコード単位で比較する。OS、ファイルシステム、ドライブ間の差は切り分け中で、CPU 差とは断定しない。
- [ANSI クラス](../tests/cabase/api.h) は作成通知、クラス・タイトルの検索、文字数、短いバッファ、API の混在を自作の非表示窓で検査する。日本語の [クラスとタイトル](../tests/cajp) は CP932 の実バイト、UTF-16、WM_CHAR の順序を [独立に確認](../tests/check-ansi-class) した。日本語 Windows 11 での一致は未検証。

### 作業ディレクトリのボリュームと ANSI の再比較

- [b2e7c27f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52155310124) で Linux の x86-64 と ARM64 の両 VM が全試験に合格した。補助 Windows Server 2025 x64 の比較は NTFS の作業先で 134 件に差があり失敗。関連する 138 件は別々にハッシュと 96 語を確認した。
- [試験用の短い別名のない設定](../tests/long-names) では、名前と割り当てに関係する [134 件の観測](../tests/long-names.tsv) のうち 129 件を手元の x86-64 で両 ISA とも再現した。`rwbase`、`rwsteps`、`rwrandom`、`rwpeer`、`rwsecond` は全ハンドルを閉じる前の割り当て量に差が残る。[Linux の全欄](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/c0536efd/tests/long-names-linux.tsv) も別に固定した。ファイル長や書き込み位置、開き直した後のサイズには差がない。再現は `tools/host && tests/long-names`。
- 残りの 4 件のうち `ntattr` と `ntpath` は不足パスで BASIC の先頭 36 バイトをクリアして両 ISA で一致。`ntrename` と `renameroot` は Server で IO_STATUS_BLOCK が維持された。過去の Windows 11 の値は別に残した。

[Windows 11 25H2 26200.10251 en-US ARM64 の初回比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52222967834/job/161492963340) で、同じ NTFS と同じ PE に対し [別の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161483640540) と異なる 2 項目を検出した。[ntrename](../tests/ntrename/preserved.txt) のオフセット 116 と 120、[renameroot](../tests/renameroot/preserved.txt) の 108 と 112 の各 4 バイトだけが 0x12345678 のままだった。返った NTSTATUS は順に 0xC0000035 と 0xC000000D で、残り各 94 ワードに差はない。Server 2025 でも [書き込みあり](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52222967834/job/161492963609) と [保持](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52225510293/job/161501080933) を観測した。[同一コミットの ARM64 再実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52222967834/job/161508120692) は同じ OS ビルドで両方とも観測済みの書き込みありの 96 ワードに一致した。差が出る条件は未解明。

Microsoft の [IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block) と [NtSetInformationFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntsetinformationfile) の公開資料を 2026-12-28 に確認した。STATUS_PENDING 以外では呼び出しの戻り値を判断に使う。出力の保持条件は特定できていない。上記の補助環境だけで、既存の 96 ワードの記録のどちらかと完全一致するか比較し、保持した場合は明記する。日本語 26H2 と Linux での期待値は変更していない。
- 同じ補助 x64 で ANSI クラス 36 組と `txedges` の SHA-256 と記録を確認。修正後の手元の 2 ISA が各 37 組で一致。折り返し位置の空白が収まる場合は幅に加え、収まらない場合は除く。`txwrap`、`txwords` は異なる字形を含む長さの比較が引き続き異なる。

### キューの変換と割り当ての再測定

- [前回の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52155310124/job/161275505876) の Windows 11 ARM64 英語環境を基準に、元の 134 件に `rwswap` を追加した。各 PE の SHA-256 と [135 件の全記録](../tests/long-names.tsv) を照合済み。手元の x86-64 では修正後、両 ISA の全件で 96 語が一致した。6 行で通信回数の上限に達する試験は両 ISA で診断と終了 255 を確認。通常の測定は 3 行ずつに分けた。
- [Server の 1 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52155310124/job/161275506139) では 4 件、[2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52157475496/job/161282392126) では別の 1 件が上の 135 件と異なった。いずれも閉じる前の余分な確保量だけで、長さと位置、開き直した後の確保量は一致した。
- [ことづて](remote.md#片方のことづてで-cp932-を使う) は同一セッション内の自作アプリ 2 本で実測した。手元の x86-64 で CP932 と Unicode の組み合わせを左右入れ替え、両方 CP932 の場合を含め、各々を PE の順序を変えて計 6 通り実行した。送受信、履歴、操作の取り消しなど各 19 画面のハッシュが一致。実ブラウザー、物理ホスト、日本語版 Windows 11、顧客間の隔離はこの合格に含めていない。

### 25a54fdb と切断時の回帰試験

- [実行 52159976618](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52159976618) の Linux ARM64 VM は全試験に合格した。x64 VM も最初の 2 セルは各 88 件が一致したが、Pod 定義を手元で再現する試験の中で注文票の片方が再起動時の同期点 R に着かず失敗。これは Kubernetes クラスター上の成績に含めない。
- [最小試験](../tests/seatinput.c) は修正前に終了 32、修正後に終了 0。手元の x86-64 で `tests/form-tenants` を 3 回実行し、二つのセッションが 4 ファイルを保存して逆順に起動し、相互の資格情報を拒否した。`tests/reconnect`、`tests/tunnel` も通過した。元の停止と同じ切断順だったかは CI ログからは特定できない。
- [補助 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52159976618/job/161290411637) と [補助 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52159976618/job/161290412046) は開いている間の割り当て量が異なり失敗。別々に SHA-256 と 96 語を検証した 100 組はクラス更新 28、メッセージキュー 24、ファイルの拡張 48。修正後のクラス更新 28 組は手元の両 ISA と両 Windows で一致。キューは 20 組で一致し、4 組は終了通知の時刻の一致判定だけが異なった。
- `tools/host && tests/long-names` は 135 件と 48 件 × 2 設定の 231 件を各 ISA で照合し、通信量上限の対照試験も合格。実ブラウザーの前段の `tools/unit && tests/browser-bridge` は 12 応答と Host の拒否、19 画面を再接続を含めて検査した。

### 2026-12-27 の追加確認

各試験の実行コミットは項目ごとに示した。異なる実行を合算していない。

- [99731918](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52167990994) では Linux の両 VM で Firefox の実画面 7 枚、接続し直した後の別 ISA の窓選択、文書と UTF-16LE の保存を検査した。先の [5197908a](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52166537719) で終了処理が未設定変数を参照していた不具合も修正。SIMD は各 Linux VM で 1 PE につき 17 入力 × 2,944 バイトを独立計算と照合。両 Windows 補助機でそれぞれ対応する PE の 2,944 バイトを照合した。
- [eecd70f7](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52169290422) は 4 ジョブに合格した。Linux の両 VM で 8 セッション、ISA を替えた再訪、32 件の誤割り当て拒否と無変更を検査した。Pod の設定から取り出した実行コマンドで日本語文書を保存し、顧客名または机名を替えた再開は拒否、正しい割り当てでの再起動とアンインストール後にも本文を保持。実クラスタの判定は変えていない。
- [077553cb の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52172515505/job/161330724971) の 10 観測を保存した。`tools/host && tests/native-entrypoints --contracts` で、後続の実装が手元の Linux x86-64 で 10 種 × 両 ISA の全レコードに一致した。ヘッダーだけでなくモジュール参照、CP932 の往復、ファイル読み書き、名前に基づく時差の選択、欠落・重複時間帯、エラー値と出力先の無変更を含む。Windows 11 日本語版での照合は未実施。

### 遅延読み込みの初回試験

手元の Linux x86-64（gVisor）で `tools/host && tests/delay-imports` を実行した。両 ISA とも [replay.exe](../tests/delay/replay.c) は `shAnrconnnhnD-hAnrconnnhnDe` を出力して 0、DLL を渡さないと `sh` を出力して 53。初期の [client.exe](../tests/delay/client.c) は x64 で `shAnronnnhnD-hAnronnnhnDe` と 0、ARM64 で `shAn` と 41。後者は試験ヘルパー自身の前提が崩れる例として記録した。両 ISA の不正な表、異種 DLL、未実装の関数への転送を起動前に拒否した。`tests/runtime-libs`、`tests/chains` と内部モジュールの単体試験も合格。`tools/host aarch64` と ELF の監査はビルドのみ。基準表のコンソール試験とは別に集計する。

### 時刻命令と API の照合

[70d6892d の Linux 2 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52175971898) と同コミットの手元の x86-64 のコンソール記録を再計算した。各環境で AMD64・ARM64 が各 88 件、合計 528 件の SHA-256、標準出力、終了値が一致した。ベアメタルは未検証。

時刻命令を追加した作業ツリーでは、手元の Linux x86-64 で `tools/host && tests/cpu-features` を確認した。両 PE は追加前に IsProcessorFeaturePresent の解決で 255。追加後は 2 回とも終了値 0 で [SHA-256](../tests/cpucaps/SHA256SUMS) は不変。以下は仮想 CPU の値である。

| PE | 調べた 64 機能のビット列（16 進） | QPC の周波数 | ARM 汎用タイマーの周波数 |
|---|---|---:|---:|
| AMD64 | `0000000100005744` | 10 MHz | 対象外 |
| ARM64 | `000000042b0c1000` | 10 MHz | 10 MHz |

`bits`、`systems`、`dates`、`atomic` の単体試験と `tests/negative` が通った。ARM64 の物理ホスト試験と日本語版 Windows 11 の比較は未検証。

### 補助参照機の制限時間と DLL の確認

[077553cb の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52172515505/job/161330724649) は 55 分で打ち切られた。セッション 1 組の終了値 0,0 までを記録し、後続のパイプ、双方向通信、クリップボード、インストール、レジストリ比較は未完了とした。完了済みの時差 6 種と API セット 4 種は、両 ISA で該当する各 PE の SHA-256 を確認し、各 96 語が [同じ実行の x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52172515505/job/161330724971) と一致した。

[1f2afdc0](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52177433859) の両 Linux VM は 2 形式の遅延読み込み試験に合格した。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52177433859/job/161346706330) の 2 EXE と DLL の SHA-256 を照合し、呼び出し順と終了値が手元の x64 と一致した。

### 仮想ボリュームの一時ファイル

手元の Linux x86-64 で `tools/host && tests/native-entrypoints --temporary`。3 種 × 両 ISA は追加前の未解決インポートで 255、追加後は同じ PE が終了 0。各 384 バイトを独立に予測した値と照合した。`tests/varmatrix`、`tests/workdirs`、`tests/native-entrypoints --contracts`、`build/envunit` も成功。Windows 側は空の専用ディレクトリで初回の観測を行い、件数、ゲスト内の検査と作業ファイルが残らないことを確認する。Linux の予測値を Windows の実測値に数えない。

### 保存ファイルの別名と通信方向

手元の Linux x86-64 で [権限検査](design.md#ファイルと通信路の権限検査) を実行。保存先と 3 標準ストリームの兼用を両 PE・両保存形式の計 12 件で拒否し、試験前後の SHA-256 が一致した。ラベル付き保存先で途中のリンクを介した作成と再開を拒否し、正しい相対・絶対パスを受理した。試験用ファイルとパイプを開いたまま実行する 18 通りの Linux フィルター試験にも合格した。

8 セッションの 2 回の起動と 32 件の誤割り当て拒否、生成した Pod コマンドによるインストール、日本語文書の保存、2 件の取り違え拒否と再開も手元で確認。実クラスターの隔離試験は未実施。ARM64 Linux 向けの試験 ELF とランタイムはクロスビルドと監査のみ。

### CPU プロファイルの補助比較

[a10d59e8](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52178441384) の両 Linux VM は上記 2 組の CPU 機能とクロック値をそれぞれ 2 回検査して合格。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52178441384/job/161349924859) で同じ x64 PE を実行した結果は、機能ビット `100005f310e2774c`、QPC は 10 MHz、終了値 0。照会したビット列には実装範囲による相違がある。比較機の全機能を実装済みとは扱わない。

### 遅延呼出しとプロセス終了値の再検証

[1f2afdc0 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52177433859) で、Windows 11 ARM64 25H2 26200.10251 の client.exe は `shAn`、終了 54 だった。修正前の 41 を要求した CI は失敗として残す。Windows Server 2025 x64 26100.34034 の client.exe は終了 0。両参照機の replay.exe は `shAnrconnnhnD-hAnrconnnhnDe`、終了 0。ログの EXE と DLL の SHA-256 を [保存値](../tests/delay/SHA256SUMS) と照合した。

手元の Linux x86-64 で `tools/host && tests/delay-imports && tests/chains` を実行。終了中に値を上書きしない変更後は、元の 2 種類の PE が両 ISA で上記と一致した。別の [最小試験](../tests/endnotify) は両 ISA で通知 `amd`、修正前 83、修正後 71。実機の Linux ARM64、日本語版 26H2 の結果は未検証。

### 名前、CPU 構成と一時ファイルの追加試験

2026-12-27、手元は Linux x86-64 上の gVisor。追加の比較値は基準表の 88 入力と別に集計する。

- [54ab71b0 の参照ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52180496088) で tempdir、tempnames、tempcreate の各 PE の SHA-256 を照合した。Windows Server 2025 x64 26100.34034 と Windows 11 ARM64 25H2 26200.10251 の 3 組各 96 語は完全一致。この 3 組を比較用に保存し、修正後は手元の両 ISA が全語一致。Windows ARM64 ジョブはこの後の遅延呼び出しの旧終了値 41 を要求して失敗した。観測した 54 は上記の再入の修正で扱う。
- 同じ参照ログの CPU 機能のビット列は x64 が `100005f310e2774c`、ARM64 が `039af804eb8c1004`。QPC はどちらも 10 MHz、ARM64 の汎用タイマーは 1 GHz。実行器のプロファイルとの差を維持する。参照ハードウェアと同じ拡張をすべて実装したとは判断しない。
- 手元で `tests/native-entrypoints --profile` は 3 種、`--temporary` は 5 種、`--topology` は 4 種、`--contracts` は 10 種。両 ISA で計 44 回を検査した。うち追加の 2 種の一時名、名前の 3 種、CPU の 3 種は新規の期待値として扱い、topolocal は仮想構成だけで使う。`tests/guest-profile` では異なる保存先、再起動、偽の親環境、同じデスクトップでの 2 プロセスの順序交換を確認した。
- `tests/state-scope`、`tests/isolation`、`tests/delay-imports`、`tests/varmatrix`、`tests/cpu-features`、systems、envunit、bits も合格。ARM64 向け ELF は手元ではクロスビルドと監査のみ。対象の日本語版 26H2 と物理ノードは未検証。

### 70d6892d の手元での中断と再実行

冒頭の表で使った手元の `tools/check` は 2026-12-27 22:41 UTC に `timeout 140 tests/kanban-ui` で終了値 124。失敗ログを保存し、同じチェックアウト、同じ PE、同じ秒数で 22:42 UTC にこの試験から再開した。両順序の操作・保存・再起動が成功し、23:08 UTC に最後の `tests/pod-kanban aarch64` まで完了した。手元での一回の連続完走には数えない。両 Linux CI と両 Windows 参照ジョブは同一コミットで通っている。

### フォルダーと引数の追加実測

- [f04f24e5 の Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52184654609/job/161370013320) の 11 本の SHA-256 と 96 語ずつの記録を照合。上位 16 ビットだけを指定した一時名の自動作成、W 版の余白、無効な論理 CPU 関係のエラー 31 などを修正し、手元の両 ISA が 9 本で全語一致した。残りは [GetUserNameA の短いバッファー](../tests/winprofile/client.c) と [GetComputerNameExW の完全修飾名](../tests/winphysical/client.c) の必要長。観測値と手元の期待値を別に保存した。
- 手元の Linux x86-64（gVisor）で `tests/shell-state` は x64 → ARM64 と ARM64 → x64 の両方向で仮想 Documents に日本語ファイルを作り、再起動後の同時読出しまで通った。元と同じ ISA の読み手は書き手の違いを検出して 6。`tests/launch-arguments` は両順序で空文字列、サロゲートペア、引用符、556 回の解放、引数の不一致と別プロセスへの非継承を確認した。
- `build/envunit` は空のユーザー領域、越境、既知フォルダーの仮想ポインター、ゲストのヒープ上限、16,384 引数と終端なしの上限超過を検査した。新しい API の対象版・物理機での互換性は未検証。

### DLL 終了通知の両参照機での再実行

[02523150 の 4 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52182825113) はすべて成功。Windows Server 2025 x64 と Windows 11 ARM64 の 2 組で、[最小試験](../tests/endnotify/SHA256SUMS) の EXE・DLL の SHA-256、`amd` の順序、終了値 71 が一致。元の ARM64 遅延試験でも `shAn` と 54 を確認した。別の [両 ISA の再呼出し試験](../tests/delay/replay.c) はともに終了 0。これで上記の旧期待値を求めた CI とは区別できる。

### 既知フォルダーの識別子とファイルを開く試験

[フォルダー試験](../tests/shellset/client.c) でビデオの識別子の転記違いを再現した。修正前は両 ISA の 10 件目で `0x80070057`、修正後は 20 件の識別子と旧 API の関係を手元で検証した。公開表と 21 件（仮想のコンピューターを含む）を照合した。ほかに `tests/negative`、`tests/isolation`、`tests/varmatrix`、`tests/chains`、`tests/delay-imports`、`tests/runtime-libs`、`tests/process-libs`、両ホスト向けビルドと ELF 監査を実施。実行は手元の Linux x86-64 が対象。

### 起動情報と Windows x64 の境界値の再試験

- [f80aa60f の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52187128267/job/161378020277) は 26100.34034、en-US。フォルダー、起動引数、名前、一時ディレクトリ、論理 CPU を調べる 24 本の SHA-256 と各 96 語を照合した。引用符とバックスラッシュの解釈は 4 本とも一致。ANSI ログイン名の不足時の長さ、完全修飾名の区切り分、論理名と物理名で異なる最終エラー、無効な CPU 関係の出力長、シェルの失敗時のバッファーを修正した。
- 手元の x86-64 Linux（gVisor）で修正後に両形式を実行し、23 本は記録と一致。残る [temppad](../tests/temppad/client.c) は空の TMP と容量 1 の A 版の 2 語（先頭とその直後の番兵）だけが異なる。[Windows の記録](../tests/temppad/observed.txt) と [許容するゲスト側の出力](../tests/temppad/expected.txt) を別々に検査する。追加試験 [tempempty](../tests/tempempty/client.c) は余裕を持たせた配列を使い、未設定のバイト値を記録しない。
- [tests/startup-info](../tests/startup-info) は単体 2 件と 3 種類の親子を各 4 通り、計 14 件。すべて手元で成功。開始前に親が変更したタイトルと表示指定、起動時のハンドル、表示状態の順序を確認した。親子の異種 ISA 実行は Linux の試験。参照用の Windows は同じ形式の自身だけを起動し、Linux 専用の startdesk は使わない。起動情報の参照値との一致は別に判定する。
- [仲介の直接試験](../tests/child.c) では不正な長さ、終端、デスクトップ名、表示指定、ハンドル継承条件など 12 例で子の作成前に拒否した。正規のデータを受理した後も、応答が 1 バイト不足した要求は失敗した。これはプロセス生成経路の試験であり、顧客間の総合的な隔離試験は未完了。

### プロセス情報の試験

2026-12-27。手元の Linux x86-64（gVisor）で [自プロセスの 5 本](../tests/imgpath)、[仮想ボリュームの日本語名](../tests/imglocal)、[親子の照会](../tests/imgchild) の計 16 ケースを実行した。各形式で同じファイルを親と子の両方に使い、4 組を通した。子に対する検査は作成直後、終了後、ハンドルを閉じた後で分けた。スレッドは終了した時点ではハンドルが残り、CloseHandle した時点で 1 個減る。レジストリキー、ファイル、検索カーソルと合わせて初期値へ戻ることを確認した。

初稿は 95 語の出力枠に 100 語を記録しようとして両 ISA で試験器が終了 100。容量を検査する [80 語](../tests/imgsizes/client.c) と引数の不正を検査する [50 語](../tests/imgerrors/client.c) に分け、以後は各版の SHA-256 を固定した。Windows 初回観測は出力の長さと終了値を独立に確認する。Linux の値との一致は別に評価する。

### 起動情報の初回の Windows 参照

[4b4e888b の 26100.34034 x64 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52189360140/job/161385172124) で、[単体](../tests/startinfo/observed.txt)、[W の親子](../tests/startwide/observed.txt)、[A の親子](../tests/startansi/observed.txt)、[空の TMP](../tests/tempempty/observed.txt) のハッシュを照合した。予約領域の有無、標準入力を変更した後の A 版、ポップアップの初回表示、W から ANSI への日本語変換に差を検出した。空の TMP では容量 1 のときに直後の番兵が変わり、容量 2 と 8 でも先頭が区切り文字ではなかった。未確認のバイト値は出力しない。比較は各出力の長さの検査と分ける。[Linux の両ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52189360140) は各々起動情報 14 件とコンソール 176 件を通過した。

### ファイルの形式と起動時の表示を分けた試験

- 手元の Linux x86-64（gVisor）で [形式判定](../tests/binlocal/client.c) を両 ISA で試した。PE 署名が 4,096 バイト目から始まる ARM64 形式、1 バイト足りないセクション、桁あふれを起こす位置、DLL、共有違反、ARM64EC と ARM64X の Machine 値の拒否を含む。開けなかったファイルに対し無効なハンドルで読み直していたため、失敗時に 6 を返していた。修正後はファイル不在 2、共有違反 32、切り詰め 193。最後にハンドル数が元に戻った。
- [tests/startup-display](../tests/startup-display) の初回は既定の画面で 240×118 の窓の作成が失敗し試験内の終了 11。PE を変えずに仮想画面を 640×480 とし、各 8 入力、2 サブシステム、親子 4 組の計 64 ケースを通した。Windows では同一 ISA の組だけを比較する。4b4e888b のコンソール用ポップアップの差については、表示の順と A 版の標準入力の変更後の記録が一致した。予約領域の内訳と GUI 用 PE での差は追加観測で調べる。

### 起動方法と初回表示の比較

- [3857306b の補助 Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52190761372/job/161389673012) では、終了済みの子の DOS パスはエラー 31。仲介側で生存状態を区別し、手元の親子 4 組で [34 項目](../tests/imgchild/observed.txt) が一致した。匿名パイプを初めて作った後のハンドル個数の差は、開閉を繰り返す試験に分離した。
- [74a070dc の同じ参照機](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52191742841/job/161392842273) で GetStartupInfo の予約欄が毎回同じ非 NULL、バイナリ長が 0 だった。自作側は空文字列の領域を返す。内容の同一性は未確認。英語環境の A 版で日本語タイトルのバイト列が CP932 と異なる 1 項目は分けた。初回表示はサブシステムより窓の種類と命令に依存した。修正後は [コンソール](../tests/showcon/observed.txt) と [GUI](../tests/showgui/observed.txt) 各 8 件の記録に手元の全 64 件が一致。
- 手元の Linux x86-64（gVisor）で、ファイル名に空白を入れた同一 PE が引数の個数で終了 2 となった。起動側が先頭の名前を引用するよう変更し、[親子試験](../tests/startup-info) の `--execute` で 4 本 × 4 組が成功した。A/W のパラメーター、イベント、子の終了値 61 を検査した。権限昇格や未指定の実行先は拒否し、拒否後も一度だけ正規の子を起動できた。
- [f80aa60f の Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52187128267/job/161378019944) と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52187128267/job/161378020277) の追加 24 本中 23 本は記録が一致。TMP が空の GetTempPathA では [ARM64 の先頭が NUL](../tests/temppad/arm-empty.txt) になる例があった。両機の 1 バイト指定で観測した次のバイトへの書込みは実装しない。
- [74a070dc の Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52191742841/job/161392841939) では x64 の Oz の乱数 1 バイトが固定入力 00 と一致し、22 回中 21 種類だった。出力と終了値は正しい。以後は [単体](../tools/cell) と [Pod 用](../tests/pod.c) の両方で重複を再抽選する。手元で各方式とも 2 列 × 88 件を検証し、合計を保った重複レコードも拒否した。物理ノード上の Pod は未検証。

### 関連付けたアプリでの保存と再読込

- 手元の Linux x86-64（gVisor）で [tests/associations](../tests/associations) の 4 組 × 3 本に成功。新規セッションでは関連付けの照会に失敗し、[親](../tests/assocwide/parent.h) が登録した後は [別 PE](../tests/assocedit/client.c) の EDIT が `日 本 100%&.ibd` を開いて「明日の会議」に「・確認済」を追記した。終了後の再起動でも全 9 文字と実行先が一致した。同じバイト列の EXE を別名で指定した場合は拒否した。入力の自動送信による試験であり、対話操作の評価は別に行う。
- [拒否試験](../tests/assoccheck/client.c) は親ディレクトリがない場合のエラー 3 と、ファイルだけがない場合の 2 を区別した。初稿はこの違いで終了 1、RegSetValueExW が省略した終端を補うため終了 7。直後を非 NUL にした試験で終端欠落の拒否を確認した。登録先を修正した後の 32 回の検索と起動後のハンドル数も検査した。文書用の作業ディレクトリが相対 EXE 名にも適用される回帰は [既存の W 版](../tests/execlocal/run.h) で再現し、解決基準を分離して 16 件を再検査した。
- [4b4e888b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52189360140/job/161385172573) と [3857306b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52190761372/job/161389672999) の Windows ARM64 は temppad の x64 記録との不一致で失敗した。空の TMP に対する [追加の観測](../tests/tempempty/arm-empty.txt) も含め、2 回の ARM64 観測は同一。補助 ARM64 環境に限り別の完全な記録とも照合する。日本語版 Windows 11 での結果は未検証。

### 文書一覧と編集用 PE を同じ画面に起動

2026-12-28 UTC。手元の Linux x86-64、gVisor 内のインタープリターで `tests/inkpad-ui` を 2 回実施。単独の再現手順は `tools/host && tools/unit && tests/inkpad-ui`。[文書一覧](../tests/letterbox/SHA256SUMS) と [メモ帳](../tests/inkpad/SHA256SUMS) の名前だけを変えて配置し、毎回バイト列とハッシュを検査した。各回で [11 時点](../tests/inkpad/frames.sha256) のリモート画面全体を照合した。切断前後の画像は同じハッシュになる。

| 項目 | 手元の観測 |
|---|---|
| 起動 | x64 の一覧から ARM64 のメモ帳、逆向きは Ctrl+O。開始前の右側に編集窓なし |
| 操作 | 日本語の確定入力、Ctrl+A、Ctrl+S、マウスでの保存、前面への復帰 |
| 保存と再読込 | 別プロセスが通知を受信して本文を再読込。「駅前で十時に集合」から「会議は十時に変更」へ更新 |
| 再接続 | 編集中の切断から保存前の画面に復帰。旧接続の入力は拒否 |
| 再起動 | 各回に 4 回起動。親と子の ISA を入れ替え、同じ文書、関連付け、保存先を再利用 |
| 同時利用 | 1 セッションの 2 プロセス。複数顧客によるこの組の同時操作は未検証 |
| 顧客間の隔離 | この試験では判定しない。実機 Kubernetes と日本語版 Windows 11 26H2 も未検証 |

初回は子の `SetForegroundWindow` が拒否され、終了コード 26。前面の親からの起動許可を仲介し、[中断中の子](../tests/child.c) や [操作後の古い許可](../tests/mailbox.c) を拒否する検査を加えた。試験開始直後の画面は変更があったときだけ送信されるため、一定枚数の到着を前提にしない。

### 起動直後の最終エラー値とパイプのハンドル数

- [c911abf9 の Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52194002153/job/161400093592) と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52194002153/job/161400093848) で、ShellExecuteExW/A が成功し子が 61 を返したとき、呼出元の最終エラーは 0。[匿名パイプの試験](../tests/imgpipe/observed.txt) では 3 組の生成、端点ごとの解放、再生成、解放で増分は `3 5 7 6 5 4 3 2 1 3 1`。手元で修正後に両 PE の記録が一致した。新規の名前付きパイプとの生成順の比較は別に扱う。
- [1b32ce34 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52195692028/job/161405494772) は [自分の EXE を照会](../tests/assocfind/client.c) した後のパスと終端は一致。最終エラーは W 版で 0、続く A 版で 2。手元では両方とも入力値を保持した。文字コードと呼出順の影響を判別するため、[W 版から](../tests/assocwa) と [A 版から](../tests/assocaw) の 6 回ずつを追加した。成功時の値をすべての環境の保証とは扱わない。

### 文書編集の 2 セッション試験

2026-12-28 UTC。[27c82e6c の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52197881612/job/161412566871) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52197881612/job/161412566982) では `tests/inkpad-ui` の親子の両配置、再接続、保存、再起動に成功した。Linux の合計試験は各組 88 件、計 352 件のハッシュと入出力をログから再検査した。

- [同版の Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52197881612/job/161412566913) と [Windows ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52197881612/job/161412566529) は `assocwa` で終了 4。自作試験がファイル名の比較に 64 文字制限のウィンドウクラス用関数を使ったため。手元の旧 PE は長い名前で 2 種 × 2 CPU とも再現。比較を終端込みの実際の長さに直し、`tests/native-entrypoints --shell` で `assocfind` を含む 6 件の短い名前と長い名前の結果が一致した。旧版の Windows ジョブ全体は失敗のまま扱う。
- 手元の Linux x86-64（gVisor）で [tests/pod-inkpad](../tests/pod-inkpad) を実行。2 セッションで同じ名前の文書を同時に開き、異なる 8 文字をコピーして貼り付け、保存した。相手の接続情報で操作できず、切断と再接続の前後で本文は不変。再起動時に相手の保存領域を指定すると両方向とも起動に失敗し、保存領域の SHA-256 は変化しなかった。正しい保存領域に戻し、親子の CPU を交換して再開。終了後の本文と登録値は 2 回とも独立の検査処理で一致した。実クラスタや悪意あるプログラムを含む顧客間の隔離は未検証。
- 旧 `f80aa60f` の手元の一括試験では `folio-ui form` と `pod-desktop` の時間切れ、OCI 作成前後の中断が発生した。後者の画面試験は元と同じ検査を区間計時し、180 秒を超える 189 秒で完了。既存の検査を残し、`tools/check` では基本動作と 5 組の同時利用を個別に起動する。中断からの再開結果と一括完走は区別する。
- 手元で `tests/pod-desktop` を分けて 1 回ずつ実施した実時間は基本動作 75 秒、form 26 秒、dispatch 32 秒、stamp 26 秒、courier 30 秒、shelf 48 秒で全組通過。並行する他の試験とファイルの準備も含み、アプリの応答時間ではない。`f80aa60f` は中断後の再実行で最後の 4 プロセス用 Pod 計画まで成功した。

### 関連付けの文字列と容量

2026-12-28 UTC。手元の Linux x86-64（gVisor）で `tools/host && tests/associations` の 4 種 × 親 2 ISA × 子 2 ISA を実施。新しい [登録照会](../tests/assocquery/client.c) の 4 組を含めて成功した。登録前、登録後、表示名更新、未承認パス、余分な引数、起動と編集、別プロセスでの再読込を区別した。日本語 3 文字の表示名の必要容量は終端込みで W 版 4、A 版 7。短いバッファ、直後の保護用バイト、プロセスのハンドル数も検査した。Linux ARM64 用ランタイムのクロスビルドと依存監査が成功。これらは日本語版 Windows の照合結果には含めない。

### 自作インストーラー経由の文書編集

2026-12-28 UTC。手元の Linux x86-64（gVisor、両 ISA ともインタープリター）で以下を確認した。Linux ARM64 向けのクロスビルドと依存監査にも成功した。インストーラーはセッションを変更するため Windows 参照機では起動しない。

| 対象 | 実施した検査 | 手元の結果 |
|---|---|---|
| 導入・削除 | [インストーラー](../tests/inksetup/SHA256SUMS) 2 ISA × アプリ配置 2 通り。検査と削除はもう一方の ISA から行う | 4 組成功。再導入 80、他の関連付け 183。起動コマンドの変更、無関係の値の追加、ファイルの置き換えを検出し、削除せず 5 |
| 既存の内容 | [別プロセス](../tests/inkobstacle/client.c) で 2 本目のファイルまたは最後のキーを先に確保 | 既存の内容が残り、途中まで作ったアプリや専用キーは消えた |
| 起動 | [名前と内容の検査](../tests/inksetup-pins) で空白を含む名前、予約名、未導入、別 ISA の承認用 PE を確認 | 当初 `Note Pad.exe` を拒否。修正後、未承認の親は画面出力前に停止。名前とサイズの等しい別 ISA の子は文書を開く時点で起動を拒否 |
| 操作・保存 | [画面試験](../tests/inkpad-ui) を直接起動と `--installed` の両方で実行 | 各 4 起動、11 種の画面が [既存の SHA-256](../tests/inkpad/frames.sha256) と一致。切断・再接続の後で保存 |
| 再起動 | 全プロセスを閉じてアプリを削除し、親子を逆の ISA で再導入 | 文書とディレクトリだけがファイルとして残り、専用の関連付けが消えた。再導入後も異なる 2 種類の本文が想定どおり |
| 同時利用 | [2 セッション](../tests/pod-inkpad) の初回、再接続、全プロセス再起動 | 直接起動と導入済みの両方でクリップボード、保存した日本語、接続情報と保存先の取り違え拒否を確認 |
| 顧客間の隔離 | 実クラスタ、顧客アプリ、ホストに対する攻撃耐性 | 未検証 |

## RDP

2026-12-28、手元の x86-64 Linux コンテナで [試験](../tests/rdp-check) を実行。既存の 2 本の PE とインストーラーを使い、ゲストの参加前から再起動後までを照合した。物理ノードの証明、Windows での接続確認は別に扱う。

| 項目 | 自作の独立した RDP クライアント → Linux x86-64 | Windows 標準 mstsc |
|---|---|---|
| 起動と接続 | TLS 1.2 と 1.3、16 / 24 ビット、コード照合が通過 | 補助 Windows では直接起動時に TLS 後に切断。操作画面は未検証 |
| 操作 | 一覧のクリックと Ctrl+O、別 ISA のメモ帳を開き Ctrl+A と日本語入力 | 未検証 |
| 切断と再接続 | 再認証の後、下書きの全画素が一致 | 未検証 |
| 保存と再読込 | Ctrl+S、24 ビットの PPM は `8e3eb31ed7694e450c697f083bee5e9adcfa02014c4036fe9f5858440cae21e7`、16 ビットは RGB565 に変換した期待画面と一致 | 未検証 |
| プロセス再起動 | 新しい鍵・コード、旧コードの拒否、保存データの再読込、導入済み PE と関連付けを検査 | 未検証 |
| 同時利用 | 同一接続口の 2 人目は拒否。別の 2 セッションで同時に文書を編集・保存し、逆向きの PE 構成で再起動 | 未検証 |
| 顧客間の隔離 | 平文、自動ログオン、他方のコードを拒否。同名の文書とクリップボードは別内容を保持。顧客間の隔離全体は未検証 | 未検証 |

[接続と再現の手順](rdp.md)。公開ネットワークからの接続や未知のアプリの実行は対象外。[d6a764d9 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52206121896) では GitHub の [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52206121896/job/161438948981) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52206121896/job/161438949126) の両 Ubuntu ジョブで上記の自作 RDP 試験が通過した。両ホストで共通の x64 一覧と ARM64 メモ帳を使った。別に、コンソールの計 352 行でも PE の SHA、入力から計算した合計、251 で割った余りを照合した。Windows 11 26H2 日本語版でのクライアント表示と入力は未検証。

手元の x86-64 Linux から [独立した FreeRDP 3.33.1](rdp-comparison.md) でも d6a764d9 の接続口を試した。比較専用プロセスがローカルの一時ポートから Unix ソケットへ 1 接続だけを中継し、公開証明書全体の一致を確認。FreeRDP のソフトウェア描画から RGB を取り出し、起動・クリック・日本語編集・Ctrl+S の 4 枚を [期待する PPM](../tests/inkpad/frames.sha256) と全画素照合した。SSH の実通信、Windows 標準クライアントの表示はこの結果に含めていない。

[507eea5d、Windows Server 2025 x64 の接続ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52212893415/job/161460678271) では標準の mstsc.exe 10.0.26100.33158 が X.224 で TLS を選択し、TLS 1.3 を確立した。その後、GCC 設定を受ける前に TLS 通信エラーで終了した。[同じコミットの Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52212893415/job/161460678386) は英語版 25H2、26200.10251、mstsc.exe 10.0.26100.8875 で、同じく TLS 1.3 成立後の通信エラーで終わった。原因は未確定。比較先は同じ使い捨て Windows ホストのループバックで、アプリへの接続、証明書警告の操作、日本語版での動作はこの試験の対象外。

[5edd47d8 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52215565949/job/161469251138) でも同じ版の mstsc を使用した。直接指定の 2 回とも TLS 1.3、1.2 は成立し、GCC 設定前に ECONNRESET になった。配布用ファイルの接続ポートだけを置き換えた試験では 15 秒間 TCP 接続がなかった。[同じ版の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52215565949/job/161469251193) でも mstsc.exe 10.0.26100.8875 でこの 3 通りの結果が一致した。対話での確認や設定の変更をせず終了し、いずれも画面表示は未検証。

[b2c104d3 の 2 接続試験](../tests/rdp/pair.cjs) は生成した 2 つの Pod 定義の引数を使い、手元の Linux x86-64 コンテナで実施した。両方の接続コードの分離、切断と再認証、2 種類の日本語の保存・再起動、両転送路の削除を確認。Kubernetes の実 Pod、外部 SSH、別 UID の顧客での隔離は未検証。

### 接続経路と入力

[3930ecd9 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161483640493) では Windows OpenSSH 9.5.6.5 が `-G` でローカルのポートからリモートの Unix ソケットへの指定を受理した。設定ファイルと起動スクリプトの引数検査も通った。SSH 認証と実転送は未検証。mstsc.exe 10.0.26100.33158 は直接指定で TLS 1.3、1.2 とも成立後に ECONNRESET、イベント 226 を確認した。配布ファイルのポートを差し替えた場合は 15 秒以内に TCP 接続がなかった。イベント番号だけでは原因を特定できない。

同じコミットの手元 x86-64 と [Linux ARM64 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161483640226) で 3 アーカイブの SHA-256 が一致。Linux 両環境でホスト用の配布物を開き、JIS キー列で「にほんご」から「日本語」への変換と確定、保存、再起動、旧コードの拒否を自作 RDP クライアントで検査した。手元の [FreeRDP 3.33.1](rdp-comparison.md) でも文書一覧、開く、下書き、保存の 4 画面が照合用の PPM と全画素一致した。

[Linux x86-64 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161483640351) の初回は `tests/state-scope` の途中で `state length` により停止し、RDP の工程に到達しなかった。コンソールの 4 セルは各 88 件を別に照合した。手元で同じ版の `tests/state-scope` を 6 回繰り返しても再現しなかった。後続版は検査の失敗と長さの不一致を区別し、ファイルが空のときと 5 バイトのときの拒否を検査する。初回の原因は未特定。

[e97372b2 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52222967834/job/161492963609) では、直接接続の TLS 1.3 と 1.2 の両方でイベント 226 が状態 3 から 10、事象 10、エラー 2147500037 を報告した。これは [E_FAIL (0x80004005)](https://learn.microsoft.com/en-us/windows/win32/seccrypto/common-hresult-values) で、証明書、アクセス制御、接続方式などのどれが原因かを特定できない。ファイルによる起動は 15 秒で接続なし。警告を閉じる操作や証明書の登録は行っていない。

[3930ecd9 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161483640540) は 25H2 26200.10251 en-US、mstsc 10.0.26100.8875、OpenSSH 9.5.6.5。SSH の設定解析を通過。TLS 1.3 と 1.2 の直接接続でともに初期設定の前に ECONNRESET、ファイル起動は TCP 接続前に観測期限に達した。

[4a965f4e の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52225510293/job/161501080933) では PowerShell 7.6.11 と .NET 10.0.16 を使い、指定した使い捨て証明書と SAN の検査、Schannel の TLS 1.3 と 1.2、合成した初期設定の送信とサーバー側の解析が両方とも成功。同じジョブの標準 mstsc 10.0.26100.33158 は 2 種の TLS で初期設定の前に切断し、ファイル起動では TCP 接続を観測できなかった。Schannel の比較だけが接続専用の証明書を明示している。証明書を含むクライアント側の判断や切断原因は未確定。転送先確認用の模擬応答試験も通った。

3930ecd9 の [Linux x64 再試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161503338747) はテスト内容に変更を加えず通過。RDP の再接続、別セッションのコードの拒否、配布物の再展開を確認し、手元と両 CI の 3 種の配布物の SHA-256 を照合した。初回だけ状態ファイルの長さが 0 だった原因は未確定。

### メモ帳の RDP 実測

2026-12-28、3930ecd9。`tools/rdp-profile` と `tests/rdp-records`。Linux の専用試験クライアントからローカルの Unix ソケットを使用。SSH、実ネットワーク、Windows の描画時間は含まない。手元は gVisor 上で他の検証と同時実行した。ホスト環境、実行時の負荷と計測回数が異なるため CPU 間の性能比較には使えない。

| Linux | 同時数 | 新規起動 ms | 保存 p50 / p95 ms | 再接続 ms | 操作末の RSS 合計 MiB | 500 ms 前後の接続待機 / 切断待機 CPU tick |
|---|---:|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 4511 | 113.5 / 202.9 | 614 | 204.5 | 0 / 0 |
| 手元 x86-64 | 2 | 6071 | 171.1 / 216.3 | 1254 | 409.5 | 0 / 0 |
| CI ARM64 | 1 | 519 | 11.6 / 13.8 | 91 | 94.6 | 0 / 0 |
| CI ARM64 | 2 | 637 | 17.0 / 20.8 | 148 | 189.6 | 0 / 0 |

起動からメモ帳の表示まで、再接続は再認証を含む。各セッションで 32 回、日本語の選択置換と保存を送り、期待する表示の全画素を受け取るまでの時間を測定。RSS はセッションごとに 7 プロセスを集計し、共有分を重複して含む。切断中は 6 プロセス。CPU は 100 tick/秒での差分。0 は観測期間中の増分がないことを示す。[手元の生データ](rdp-3930ecd9-local.tsv) と [ARM64 の計測ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52220061025/job/161483640226) を参照。

[e97372b2 の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52222967834/job/161492963586) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52222967834/job/161492963497) も 4 種のアプリの RDP 試験に通った。両 CPU と手元で Linux x86-64、Linux ARM64、Windows 用の各配布ファイルの SHA-256 はそれぞれ一致した。再現は `tools/rdp-package` と `tests/rdp-package`。[手元](rdp-e97372b2-local.tsv) と [両 CI](rdp-e97372b2-ci.tsv) を `tools/verify-records` で照合できる。前の版と同じく、Server 2025 と日本語版 Windows 11、ホスト型 CI とベアメタルは別に扱う。

### 複数のアプリの操作

手元の Linux x86-64 で `tests/rdp-check` の [追加試験](../tests/rdp/workspaces.cjs) が通過。予定表はメニュー、最大化、重なり、移動中に切断して再接続したときの位置復帰、サイズ変更、最小化と窓の切り替え。付箋は 4 プロセスの同時利用、重ねた状態での入力先、未保存時の再接続、保存した 4 ファイルと再起動後の表示。仕分け箱は別 ISA の 2 本の PE それぞれと同じ ISA の自作 DLL、複数選択、仕分け、再接続、移動、再起動を確認。いずれも専用 RDP クライアントから入力し、従来の合成画面の SHA-256 と照合した。別のアプリの保存領域を指定する負の試験では接続コード発行前に拒否した。顧客間の隔離と標準クライアントでの操作は未検証。

絵工房は x64 のマウス入力、ドラッグ、取り消し、BMP 保存、ARM64 側への送信と取り込み、追記と返信、再起動後の再送を確認。回覧板では日本語の下書き、名前付きパイプでの送受信、受領確認、返信、再起動後の Ctrl+Enter を確認。両方とも再接続と終了時の保存内容を照合した。回覧板の最初の試験ではフォーカスの変更と画像更新を一対一に対応させていたため、差分のない画面で待ち続けた。直接の表示記録で [cleared と editing](../tests/courier/frames.sha256) の同一性を確認し、続けて文字を入力して反映先を検査するようにした。

[1f51cb7a の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52226943686/job/161505653049) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52226943686/job/161505652767) で、絵工房と回覧板を加えた 6 種の接続試験、両 CPU の ELF 検査と配布物の起動、各 PE のコンソール試験 88 件が通過。3 アーカイブの SHA-256 は手元と両 CI でファイルごとに一致した。[Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52226943686/job/161505653079) でイベントの数値抽出と独立した Schannel 接続の試験が通過。UserInteractive=True、SessionId は 0 以外。標準クライアントの直接接続は TLS 1.2 と TLS 1.3 で切断。設定ファイルからの起動は TCP 接続前にタイムアウトした。ウィンドウの内容は取得していない。

### 予定表と 2 冊の日別メモ

2026-12-28、手元の Linux x86-64 で [直接の操作試験](../tests/daybook-ui) と [RDP 操作](../tests/rdp/workspaces.cjs) を実行した。[予定表](../tests/almanac/SHA256SUMS) と [日別メモ](../tests/daybook/SHA256SUMS) は各 ISA 1 本ずつで同時に 4 プロセス。12 月の 2 行目を ARM64 から x64 の 1 月へ転記し、日付変更、別日の追記、保存、一覧表示、未保存での RDP 再接続、終了と再起動に成功した。直接試験ではさらに月の担当 ISA を入れ替えて再起動し、[26 枚の基準画像のハッシュ](../tests/daybook/frames.sha256) と [月ごとの 3,984 バイト](../tests/daybook/verify.h) を照合した。RDP は再起動時に接続コードと証明書を更新し、前回のコードを拒否した。

[独立したクライアント](rdp-comparison.md) でも、起動から保存まで 18 画面の RGB と各画面の操作欄が一致した。Windows 標準クライアントと日本語版 Windows 11 での操作は未検証。

[c29e14a8 の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52234225235/job/161528733625) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52234225235/job/161528733139) で、ソース、配布物の両方から日別メモの RDP 試験が通過した。操作欄を含む 7 種の配布試験と両 CPU の同一 PE 各 88 件を確認し、3 種類のアーカイブは手元と両 CI でそれぞれ同じハッシュになった。

| c29e14a8 の配布物 | SHA-256 |
|---|---|
| InchikiBox-Linux-aarch64.tar.gz | b1f00aa54009ca96852e4b1cf24d82d0f0502f70d4294e160103dd916f285112 |
| InchikiBox-Linux-x86_64.tar.gz | ed25e7851f7dc3f33104fa96c593cebc92f98fc4945bf848b6ea3bdf4e8810b9 |
| InchikiBox-Windows.tar.gz | 55f67e6480ac49f239018d6a0913f29679f5089501c463f7176fc7088652f3d9 |

[Pod 定義の実行試験](../tests/pod-daybook) は手元の Linux x86-64 で確認した。CPU 指定 3 通り、保存指定 3 通り、起動順 2 通りで、既存の 4 窓構成と権限、マウント、上限、起動プローブが一致した。東と西の 2 組で、同じ 4 PE をそれぞれ起動した。両方のクリップボードに別の日本語をコピーしてから各組で別の月に貼り付け、計 4 ファイルを保存した。再起動時に保存領域を取り違えると、ファイルを変更する前に両方とも拒否した。正しい領域に戻し、全窓で担当 ISA を入れ替えて再開し、[追加の 8 画面](../tests/daybook/frames.sha256) と全ファイルの内容を確認した。[RDP の同時操作](../tests/rdp/pair.cjs) では互いの接続コードを拒否し、再認証と再読込が通った。実機の Kubernetes、CNI、PVC と他顧客からの隔離は未検証。

両方の予定表を最小化してから管理端末で終了を指示すると、入力先がなくなり 40 秒以内に終了しなかった。終了時だけ復元と Esc を順に送り、プロセスの終了を別に確認するようにした。全窓を最小化した場合を [RDP 操作試験](../tests/rdp/workspaces.cjs) に追加した。修正後は全 7 種の終了を確認した。

### ビットマップ圧縮

2026-12-28、手元 Linux x86-64 で `tests/rdp-check` を実行。24 ビットのコード入力画面 1 枚のビットマップ更新データは 1,181,760 バイトから 39,317 バイトに減少した。各矩形の更新種別・個数とビットマップ用のヘッダーを含め、外側の Share Data、MCS、X.224、TPKT、TLS、SSH は除いた。圧縮を受け入れないクライアントにも未圧縮で送り、画素を照合した。[比較用 FreeRDP](rdp-comparison.md) でも文書一覧、文書を開いた画面、編集、保存の 4 枚が一致した。標準 mstsc の描画は未確認。

[4a965f4e の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52225510293/job/161501080782) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52225510293/job/161501081021) で 4 種の画面と配布物の試験が通過し、両 CPU と手元で 3 アーカイブのハッシュが一致した。[当時の手元の全行](rdp-4a965f4e-local.tsv) と [当時の両 CI の全行](rdp-4a965f4e-ci.tsv) を保存した。メモ帳で 1 セッション 32 操作をしたときの累計。表示に変化があった中間画面数は実行により変わり得る。

| 環境 | 更新バイト数 e97372b2 → 4a965f4e | CPU tick | 保存表示の中央値 ms |
|---|---:|---:|---:|
| 手元 x86-64 | 2,072,330 → 435,772 | 439 → 458 | 109.7 → 120.9 |
| Linux x86-64 CI | 2,119,020 → 437,423 | 67 → 85 | 10.7 → 12.4 |
| Linux ARM64 CI | 2,066,240 → 437,003 | 42 → 66 | 7.1 → 11.7 |

圧縮時の更新データは約 79% 減った一方、同時に CPU tick とローカルの待ち時間が増えた。試験用クライアントの復号も待ち時間に含む。別ジョブで 1 回ずつの比較のため因果を特定できない。SSH 経由の実測はまだない。

接続画面の更新では 32 桁の各印だけを変更し、送信が遅い間も比較中の 2 枚を変更しない。通常表示とエラー表示で 0〜32 桁、計 66 枚の RGB を 4a965f4e の全描画と照合した。通常の連続更新で画面バッファーは 2 枚、異なる 2 枚を送信中に入力を続けても最大 3 枚。確認は `tests/rdp-check` 内の [描画試験](../tests/rdp/frames.cjs)。

### 矩形をまとめて送る試験と画面下部の操作

手元の x86-64 Linux 上で、従来の 1024 × 384 のコード入力画面は 96 個の矩形を 3 回のビットマップ更新にまとめ、更新データは 38,945 バイトになった。非圧縮の場合は従来どおり 96 回。試作時に同じ PE、Node、ローカルソケットと 32 操作を用いた比較では、1 セッション再接続の 3 回の中央値が 518.5 ms から 185.8 ms、2 セッションでは 962.1 ms から 253.4 ms になった。各セッションでの保存表示は試行ごとのばらつきが大きく、CPU の改善は未確定。ほかの試験と同時に実行したため、専用機での再測定が必要。

各 3 回は同じ作業領域の試作版で測定した。手元は gVisor、Linux x86-64。バイト数は RDP 画像更新データ、以下は TLS 再接続からコード入力後のメモ帳表示までの実時間。再現時は 1f51cb7a と操作欄導入版を別のディレクトリに展開し、それぞれ `tools/host && tools/unit && tools/rdp-node fetch` の後、`tools/rdp-profile` の `rdp-reconnect` を照合する。計測クライアントは常に 1024 × 384 を使う。

| 送信方法 | セッション数 | 1 回目 ns | 2 回目 ns | 3 回目 ns |
|---|---:|---:|---:|---:|
| 1 矩形ごと | 1 | 538451254 | 518505090 | 501312915 |
| まとめ送り | 1 | 185779513 | 181919017 | 185856561 |
| 1 矩形ごと | 2 | 976595034 | 962071011 | 948921662 |
| まとめ送り | 2 | 253394020 | 244343772 | 283045857 |

[操作試験](../tests/rdp/launch.cjs) は 1024 × 432 で認証前のボタン無効化、出力停止と再表示、最小化、最大化、復元、システムメニュー、窓の切替と日本語の変換に通過。認証後の下 48 行と従来のアプリ部分の画素を分けて検査した。[FreeRDP でも 7 画面を照合](rdp-comparison.md#操作欄と日本語の確認)。手元の検証は Linux コンテナ。物理ホストと標準 mstsc の対話操作は未検証。

### 操作欄を同梱した配布物

[846d9808 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52228538227/job/161510740484) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52228538227/job/161510740217) で同じ 8 本の PE を 1 本 22 入力ずつ照合し、計 352 件の出力と終了値を確認した。6 種類の起動、2 セッションでの別々の文書保存と再読込、異なるコードの拒否も通った。手元と両 CI の配布物は 3 本とも SHA-256 が一致。ベアメタル、Windows 標準クライアントの操作、顧客間隔離の判定は保留する。

| 配布物 | SHA-256 |
|---|---|
| InchikiBox-Windows.tar.gz | 3bfa84426800068df0a7dd503efed55d1c4578a65db1e9807d3c35e0f09bcdf7 |
| InchikiBox-Linux-x86_64.tar.gz | a238c23e6c1f3eef2031b160035fcc5bd82d99020f0df3c5da48654bca06f91b |
| InchikiBox-Linux-aarch64.tar.gz | 4dea1978bb7843784380f232f71a108b063176c0b5e2d1d7b228271e33770116 |

[手元](rdp-local.tsv) と [両 CI](rdp-ci.tsv) のメモ帳の測定から抜粋。846d9808 までの測定には 1024 × 384 の従来の画面を使用した。操作は各セッション 32 回、操作時 RSS は対象プロセスの合計で共有分の重複を含む。起動と再接続は全セッションが表示されるまで。SSH、標準 mstsc、物理ネットワークの遅延は含まない。自作クライアントでの測定条件は [手順](rdp.md#実装と試験) に記載した。

| Linux | セッション | 起動 ms | 再接続 ms | 操作時 RSS KiB | 操作 p50 / p95 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 3851.3 | 177.7 | 195048 | 111.3 / 158.1 |
| 手元 x86-64 | 2 | 4485.1 | 203.6 | 388312 | 159.2 / 197.7 |
| CI x86-64 | 1 | 389.1 | 47.1 | 95380 | 11.7 / 14.4 |
| CI x86-64 | 2 | 463.0 | 59.4 | 187516 | 15.3 / 20.0 |
| CI ARM64 | 1 | 387.2 | 44.4 | 91256 | 12.1 / 13.4 |
| CI ARM64 | 2 | 411.8 | 51.2 | 180256 | 12.6 / 19.9 |

[同じ版での Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52228538227/job/161510740533) の標準 mstsc では、直接指定は TLS 1.3 と 1.2 でそれぞれ ECONNRESET とイベント 226（2147500037）、ファイル指定は 15 秒以内の接続なし。別試験の Schannel では両方とも証明書を照合し、1024 × 432 の初期設定を受信した。原因は未特定。

### Windows 標準クライアントの接続段階

[f0064bbc](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52231865733/job/161521322025) の計測側に PowerShell の構文エラーがあり、標準クライアントの結果を得られなかった。[92327062 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52233721081/job/161527148691) で修正後を確認した。標準の OpenSSH 9.5.6.5 で既定と別ポートの双方の転送構文を確認した。直接接続は `/public` で 127.0.0.1 の一時ポートを指定した。ファイルの場合は同梱設定のポートだけを変更した。

| クライアント | TLS 上限 | TCP 接続 ms | TLS 確立 ms | 初期設定受信 ms | 接続終了 ms |
|---|---|---:|---:|---:|---:|
| mstsc 直接指定 | 1.3 | 1245 | 1261 | | 1303 |
| mstsc 直接指定 | 1.2 | 431 | 445 | | 482 |
| mstsc 設定ファイル | 1.3 | | | | |
| Schannel と合成データ | 1.3 | 471 | 499 | 521 | 521 |
| Schannel と合成データ | 1.2 | 425 | 441 | 460 | 460 |

時刻は待ち受け開始からの経過で、クライアントの起動を含む。直接指定はどちらも ECONNRESET で、設定ファイルは試験が 15 秒後に打ち切った。[c29e14a8](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52234225235/job/161528733522) でも直接指定は確立から 38 ms、28 ms 後に切断された。400 ms 間隔の標本では直接指定の主ウィンドウだけが観測された。確認ダイアログの内容や原因は不明で、設定の信頼や証明書の承認を自動化していない。Schannel の受信結果は合成データによる比較である。

[28d752ca の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52235293459/job/161532111280) で、起動と再開のコマンド作成、起動情報の読取り、不正入力の拒否を Windows PowerShell 5.1.26100.34029 と PowerShell 7.6.11 で確認。模擬の標準入出力を使った試験で、SSH による Linux への接続と標準クライアントの手動操作は未検証。

[8ede5edf の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52237830534/job/161540171890) で UI Automation を使用できた。ファイル起動から 411 ms 時点で対象プロセスの直下の窓が 1 個、画面外でない窓とモーダルの検出は 0 個、主ウィンドウは未検出。15 秒以内の TCP 接続なし。直接指定で TLS 1.3 と 1.2 が成立してから切断までそれぞれ 34 ms、23 ms。切断後はどちらも主ウィンドウあり、画面外でない窓とモーダルの検出は 0 個。3 回とも試験側が待機を打ち切った。この観測だけでは、別プロセスの確認画面や未対応の状態取得を除外できない。

## 関連付けの再照会

[Windows の 2 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52201207603) と [次の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52202604887) で、`assocfind`、`assocwa`、`assocaw`、`imgorder`、`execwide`、`execansi`、`imgcounts`、`imgpipe`、`assocprobe` の各 PE の SHA-256 と 96 ワードを照合し、Windows の x64 と ARM64 で同じ観測値を得た。対象は英語環境の 26100.34034 と 26200.10251。後の比較の初回 x64 ジョブでは別の `editpaste` が失敗した。既存の期待値と PE を保ち、[再試行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52202604887/job/161452076847) で通った。クリップボードの変動原因は未特定。

手元の両 PE で最初の 4 試験は各 96 ワードが一致。最初の assocprobe は短いバッファー、ANSI の長さ問い合わせ、未登録の拡張子で 19 ワードの違いがあった。専用 PE を追加し、[容量](../tests/assocsmall/observed.txt)、[切り詰め](../tests/assocclip/observed.txt)、[未登録](../tests/assocnone/observed.txt)、[元の照会](../tests/assocprobe/observed.txt) を [比較用 x64 Windows](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52212893415/job/161460678271) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52212893415/job/161460678386) で観測した。両参照機の `findfirst` と `findcross` も同一の結果で、以後は上記 4 組を含めた 6 組で Windows の全記録と照合する。修正後の手元 x86-64 では、親子 2 ISA ずつの 4 通りで 4 組の全 96 ワードが一致した。CP932 の途中での打切りと、ProgID 以外の短い出力はローカルの適合試験であり、日本語版 Windows で未検証。

## 3 本の子の選択起動

2026-12-28、手元の Linux x86-64 コンテナ。`tools/host && tests/launch-set` で [同一の PE](../tests/triolaunch/SHA256SUMS) を複製し、親 1 本と子 3 本それぞれに x64 または ARM64 を指定した 16 通りを実行した。各組で指定順を変えて 2 回ずつ、引数、環境の複製、プロセスとスレッドの識別、停止状態、最後に作った子の先行再開、32 ビットの終了コードを確認した。子の終了値 0x12340042、0x43210042、0x00010042 はすべて下位 8 ビットが等しい。3 本未満の起動、保留中の親の終了、同名と未承認ファイルの拒否も確認した。

文書の関連付けでは最初、拒否を期待する Other.exe を許可したため assocquery が検査 22 で終了した。これを別ケースとして残した。別名 Alias.exe と同じバイト列の Note Pad.exe を最後の候補として許可すると、x64 → ARM64 と ARM64 → x64 の双方で対象を選択し、編集、再起動後の照会と 96 ワードの照合に成功した。従来の `tests/associations`、`tests/processes`、`tests/launch-arguments` と単体試験 child、handletable、mailbox、systems も通過。AArch64 向け Linux ELF はクロスビルド済み。日本語版 Windows 実機は未検証。Windows 参照用の [試験](../tests/triolaunch/reference.ps1) は 4 本とも同じネイティブ PE を用いる。

[8d2c8fe5 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52240658308/job/161549122372) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52240658308/job/161549122220) で各 16 通り、関連付けの両方向とも合格。同じ [補助の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52240658308/job/161549122158) では x64 版から 3 本を作成して個別再開し、親が 0 を返した。

## アプリ一覧からの RDP 操作

2026-12-28、手元の Linux x86-64 コンテナで確認した。手順と操作キーは [アプリ一覧](remote.md#アプリ一覧から起動する) に記載した。

| 評価項目 | 確認した範囲 |
|---|---|
| 起動 | 一覧から 3 種の PE を選択。x64 の電卓、ARM64 のメモ帳とカレンダーを同じ机で起動 |
| 操作 | 123 + 45 の結果 168 と、整数計算の結果 −64 をメモへ転記。自作 RDP でカレンダーの当日の日付を確認し、メモに転記。日本時間の独立計算と受信画素を照合 |
| 保存と再読込 | 未保存状態の再読込を拒否。Ctrl+S で保存。全プロセス終了後に別の検査処理で BOM、改行、本文、日付を照合 |
| 再起動 | 直接試験では 4 本の ISA を全て反転し、保存内容と再表示を検査。自作 RDP では同じ構成を再開して先頭行を更新し、残りの行も照合 |
| 接続と再接続 | 自作 RDP で切断前と同じ画面を受信。再起動後は証明書とコードが更新され、古いコードは拒否された。[独立した FreeRDP の 27 画面](rdp-comparison.md#アプリ選択後の画素照合) も一致 |
| 同時利用 | 2 セッションの一覧から 3 種を開き、合計 8 プロセスを実行。両方で別の計算結果を複写した後、それぞれのメモに貼り付けて保存 |
| 顧客間の隔離 | 相手の接続コードと保存領域を拒否。拒否時のデータ不変を確認。実クラスタでの分離、顧客アプリの安全性は未検証 |

[操作試験](../tests/appdesk-ui) の初回は右側の電卓を左側の領域番号で指定し、入力を拒否された。試験側が 512 ピクセル単位の領域と中の座標を指定するように直した。入力検査は変更していない。直接試験は 35 画面、[計算と暦の単体試験](../tests/deskmath.c) は全 73,049 日と整数演算の境界を確認した。標準 mstsc による操作確認は残っている。

[05a121d6 の試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52242836826) では Linux x86-64 と AArch64 の各実行環境でコンソールの両列を各 88 件、RDP のアプリ一覧を操作と再開の両方で確認。物理ノードの所有者、仮想化方式、日本語版 Windows 11 の挙動は推定しない。手元の Linux x86-64 で作った配布物と両ジョブの SHA-256 を照合した。

| 05a121d6 の配布物 | SHA-256 |
|---|---|
| InchikiBox-Windows.tar.gz | `629a9b9011f7832cebbed5ff9e3a46a2ce162e8d0098bab1ed172758e8688ad9` |
| InchikiBox-Linux-x86_64.tar.gz | `0ae6ac1c13a3ee81ae004b9e6d253442a0ed09ba81f043f17cfb709cba574747` |
| InchikiBox-Linux-aarch64.tar.gz | `a6db11177bec00b87135b802bffcdfcea959c9574929b1cf52d2ba3911ffa274` |

手元の配布試験では更新前の `build/dirunit` が新しい日付入りメモを認識できず 165 で終了した。検査プログラムを現行ソースから再生成し、同一ハッシュのアーカイブで再開後の内容まで照合した。以後 `tests/rdp-package` は検査前に `tools/unit --dirunit` を実行する。

[2 組のアプリ一覧](../tests/pod-appdesk) の試験では手元で Pod 定義のコマンドを実行した。両方で同じイベント名とファイル名を使い、東の計算は 123 + 45 = 168、西の計算は 777 − 10 = 767。直接接続と [自作 RDP](../tests/rdp/pair.cjs) で、2 つの保存領域から 4 本の担当 ISA を入れ替えて再開した。再表示した画素と終了後の UTF-16LE ファイルを別々に照合した。既存の日別メモでも直接接続と RDP の両方で同時実行を再確認した。

[a8ef45db の Linux 試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52244692410) は x86-64 と AArch64 の両ジョブで、2 組のアプリ一覧の起動と保存、再認証、相手のコードと保存領域の拒否、4 本の ISA 反転後の再読込が通った。Pod 定義のコマンドを抽出した実行で、クラスタへの投入と実機上のネットワーク分離は未検証。

## Windows 11 ARM64 補助比較の再現性

2026-12-28、25H2 26200.10251 en-US。[8d2c8fe5 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52240658308/job/161549121820) で [apcnt](../tests/apcnt) の最初の非通知 NtDelayExecution(0) は 0、既存の記録は 0x40000024 だった。残り 95 語は一致した。同じ補助環境での比較では 2 通りの記録を区別して警告し、日本語版と他の機種では既存の照合を保つ。Linux は [実行権を譲れたか](../src/scheduler.h) で分岐し、[単体試験](../tests/localwait.c) は両方を検査する。参考にした [SwitchToThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-switchtothread) は Win32 の関数であり、NT で返る値の根拠はこの実測に限る。

[ae88497e の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52246561622/job/161567861577) で [親と子 3 本](../tests/triolaunch) の終了値 27 を観測した。最初の子プロセスの終了値は一致し、その主スレッドを確認する箇所が不一致だった。旧版では API の失敗と終了値の差を区別できなかった。[ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess) の順序と [GetExitCodeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodethread) を参照し、子ごとに [待ち時間 0](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject) で未通知なら 40～42、取得失敗なら 43～45、259 なら 46～48、その他の不一致なら 27～29 を返す。失敗時に値を取り直さない。手元の Linux x86-64 は `tools/host && tests/launch-set` で親と子の ISA 全 16 通りに合格した。元の終了値 27 の原因は未確定。

## 1024 × 768 のアプリ一覧（2026-12-28）

[4d441dfc の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52251277219/job/161582884824) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52251277219/job/161582885595) で、それぞれ両 ISA の合計計算 PE を各 88 回実行した。4 組 352 件の PE ハッシュ、標準出力、終了値を検査した。両ホストで `tests/appdesk-ui --tall`、`tests/rdp-check` と配布物の再起動試験が通過した。GitHub 提供環境であり、物理ノードは未証明。手元の Linux x86-64 では検査ツールが更新前のままで `DeskTallDate` を認識せず 86 で終了した。検査ツールを再ビルドして 9 画面すべてを再試験した。配布試験で `tools/unit --dirunit` を毎回実行するよう変更した。3 つのアーカイブは Linux 2 ジョブと手元で一致した。

| 4d441dfc の配布物 | SHA-256 |
|---|---|
| InchikiBox-Windows.tar.gz | `4938233035f3df5a1384f73d3d68e971967ca4d199bd3d733787e6ff46e6371f` |
| InchikiBox-Linux-x86_64.tar.gz | `d92dd35e84ff8726e0d483a42f1c5504171946ad64a5de0aeb8e152671b70743` |
| InchikiBox-Linux-aarch64.tar.gz | `37514ff27f6b35aa55bf54ccd1c77af3e4e3b461a91dcd3743ce660c31816539` |

[Windows Server 2025 x64 の補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52251277219/job/161582884520) は 26100.34034 en-US、mstsc 10.0.26100.33158。直接指定は 432 行で TLS 1.3 と 1.2 の確立後それぞれ 40 ms と 30 ms、768 行で TLS 1.3 の確立後 51 ms で切断。いずれも GCC の初期設定は未受信。イベント 226 のエラー値は 2147500037。ファイル起動は両サイズで 15 秒以内に TCP 接続を観測できなかった。独立の Schannel 比較では両 TLS 版で証明書の照合と初期設定の受信ができた。標準クライアントでの表示は未検証。証明書警告や接続ファイルの確認を自動承諾していない。

[2 セッションの追加試験](../tests/pod-appdesk) は手元の Linux x86-64 で Pod 定義からコマンドを取り出して実行した。最初は試験クライアントがアプリの高さを 384 と仮定して 768 の応答を不一致として検出した。720 と 384 を起動設定で区別し、画面の形式が交差する場合は TLS 開始前に拒否する試験を加えた。次の判定は Kubernetes 実機や Windows 標準クライアントの結果を含まない。

| 項目 | 確認した範囲 |
|---|---|
| 起動 | 同じ 8 本の PE から名前ごとに 4 本を配置。アプリ一覧から別プロセスを起動 |
| 操作 | 日本語の見出しを入力し、電卓の 168 と 767 を別々のクリップボードで転記。RDP ではカレンダーの日付も確認 |
| 保存と再読込 | 同名のファイルに異なる 13 行目を保存。終了後の UTF-16 の全内容を別の検査ツールで照合 |
| 再接続、再起動 | 切断後にコードを再照合。続いて全アプリの ISA を反転して同じ保存先を開き、画面とファイルを再照合 |
| 同時利用 | 2 画面で同時に編集し、両方でコピーを済ませてから貼り付け |
| 顧客間の隔離 | 相手のコードと異なる所有範囲の保存先を拒否。ファイルは不変。ノード、CNI、CSI、顧客用アクセス制御の総合試験は未実施 |

[58ab9fb8 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52254800076/job/161594269314) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52254800076/job/161594268723) でも、上の 2 セッション試験を直接経路と RDP 経路で確認した。高さ 384 と 720 を取り違えたヘッダーは双方とも TLS の開始前に拒否した。

[2b0df228 の Windows 11 ARM64 補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52247897736/job/161572121327) では `triolaunch` が子 3 本、終了値 0、`apcnt` の第 1 値は 1073741860。先の 2 回の異常はこの実行では再現しなかった。25H2 26200.10251 en-US での観測であり、対象の日本語版で再現しないとは判定できない。

## 転送先の照合と 4 窓の測定方法

[4e2d4caf の Windows Server 2025 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52256964471/job/161601324457) では PowerShell 7.6.11 が SSH 経由で渡す形式の証明書指紋の一致と別証明書の拒否を確認した。Node.js から起動した Windows PowerShell 5.1 は設定の検証時に `Get-FileHash` を解決できず、照合前に試験が失敗した。両起動スクリプトは TLS と同じ .NET の SHA256 で読み取ったバイト列を検証し、起動ファイルの改変を拒否する試験を加えた。mstsc での画面到達とは別に判定する。

`tools/rdp-profile >build/rdp-profile.tsv` と `tests/rdp-records` の後、`tools/rdp-profile --desk720 >build/desk720-profile.tsv` と `tests/rdp-records --desk720` で測定する。前者のメモ帳 2 本と後者の 4 窓は別々に集計する。後者は 1 組と 2 組で日本語の 13 行目を選択し、置換・保存の入力から画像の照合までを各 32 回測る。接続時 9、切断中 8 プロセスを 1 組とし、最終の保存内容も照合する。いずれも同一ホスト上の自作 RDP クライアントで、SSH や外部回線の遅延は含まない。

### 4 窓の計測と転送先の検証

[d51a5d24 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52259528292) と [手元](desk720-local.tsv) で起動、接続中の待機、操作、切断中、再接続を計測した。[Linux 両 CPU](desk720-ci.tsv) と手元で 3 種の配布物の SHA-256 が一致した。下表の値はゲスト OS の専有量ではなく、同時実行した全セッションの RSS の合計と、入力から画像照合までの実測。各試行 1 回で、外部回線を介する利用者の応答時間は未測定。

| Linux 実行先 | 画面数 | 操作中 RSS 合計 KiB | 中央値 ms | p95 ms |
|---|---:|---:|---:|---:|
| 手元 x86_64 | 1 | 221244 | 351.81 | 583.68 |
| 手元 x86_64 | 2 | 459040 | 322.32 | 416.65 |
| CI x86_64 | 1 | 114116 | 13.17 | 218.80 |
| CI x86_64 | 2 | 230068 | 19.84 | 33.52 |
| CI aarch64 | 1 | 109284 | 15.14 | 16.36 |
| CI aarch64 | 2 | 221716 | 17.24 | 24.99 |

[Windows Server 2025 補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52259528292/job/161609688618) で PowerShell 5.1.26100.34029 と 7.6.11 の両方が正しい指紋で TLS 1.3 を確立し、別の証明書を拒否した。標準 mstsc は直接起動で TLS 後に接続が切れ、設定ファイル起動では待機中の接続を観測できなかった。

### Windows サービスの照会

[導入前の照会結果](tailscale.md) では 2 本の Windows PE が手元で同じ 6 件の未登録を検出した。通常セッションのハンドルを他プロセスで閉じる要求、制御権を伴うマネージャーの取得、専用ワーカーのない状態での登録を拒否した。既存のサービスと仮想ドライバーについては、制御側と実行側の ISA を入れ替えた 4 通りが手元で通った。

## Winsock の UDP 試験

手元の Linux x86-64 では [同一の試験 PE](../tests/wsa/SHA256SUMS) を各 ISA で単独実行し、初期化、エラー、バイト順、ポート割当、送信元、空データ、切り詰め、終了を照合した。送受信役の ISA の全 4 通りで同じポートとイベント名を使い、4 セッションに異なる内容を送った。起動順を逆にした場合を含めて計 8 回が終了値 0。[仲介側の試験](../tests/netloop.c) では同じ番号とポートを持つ別セッションのキューが空であること、破損要求と外部アドレスの拒否、終了後の再割り当てを確認した。物理ネットワークやネットワークアダプターを使用する試験は未実施。

[469651d5 の Linux 両 CPU](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52263283170) でも、自作サービス照会 PE が同じ 6 件の 1060 を返した。[Windows Server 2025 補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52263283170/job/161622147671) では前提 4 サービスが状態 4、msiserver が状態 1、自作の未登録名は 1060。参照環境に対するサービスの登録、起動や停止は行っていない。

### Winsock ストリームの照合

手元 Linux x86-64 で [自作 TCP 試験](../tests/tcp/client.c) を単体および 2 プロセスで実施した。同一セッションの 2 本が 9,311 バイトを分割転送し、送信を終えた後も相手からの応答 1 バイトを受信した。両役の ISA の 4 通りで両起動順が通った。仲介側で満杯時の書き込み待ち、1 バイト読み出し後の部分書き込み、別プロセスからの利用拒否、待受解除時の接続キューの解放も確認した。

[36105ac0 の Linux x86-64 と AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52265902515) でそれぞれ 2 種類の PE の UDP 単独試験と、送受信側の全 4 通りで同時利用と起動順の試験を確認した。

### 内部名

手元 Linux x86-64 の 2 種の Windows PE で、数値アドレスの変換、内部名の正引き、数値指定の逆引き、550 回の解放と再割り当て、外部の名前を渡したときのエラーを照合した。RDP の再起動時は保存ファイルの照会前後の SHA-256 と名前を照合した。最初の試験では Node が診断用に渡すソケットを拒否したため、CLI が子の診断を非公開の作業ファイルで受け取るようにした。起動時の検査と syscall の制限は変更していない。

[b7e3bf1c の 2 ホスト](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52268165365) で Linux x86-64 と AArch64 の各行が共通 PE の 88 件ずつを両列で通過。各ホストの UDP、TCP、名前変換と RDP 再開も通過した。[Windows Server 2025 の x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52268165365/job/161638211238) では UDP、TCP、名前変換が終了値 0。標準 mstsc の TLS 接続は画面に到達しなかった。

### IP Helper

手元の Linux x86-64 で [両 PE](../tests/iphelper/SHA256SUMS) を各 2 回、`tests/winsock` で実行した。基本のアダプター列挙、IPv4 テーブル、経路、識別子の相互変換と、互換環境専用の短いバッファー、終端直後の番兵、別の GUID、外部経路がない場合の動作に成功した。Windows 側ではホスト名や構成を記録しない。ゲスト側のアドレスを用いて確認する。

### DNS

手元 Linux x86-64 で `tests/winsock` を実行。[両 PE](../tests/dns/SHA256SUMS) で A、PTR、ホスト名、無効な名前、キャッシュだけの検索、ネットワークを必要とする経路のエラー、書き換えられた次レコード、560 回の取得と解放を確認した。[仲介単体](../tests/netloop.c) で別セッションへの漏れ、終端と長さ、有効期限内と期限切れを検査する。外部サーバーとの通信は試験に含めない。

### 共有サービスプロセス

手元 Linux x86-64 で [4 本の PE](../tests/scgroup/SHA256SUMS) を用い `tests/service-group` を 4 回実行した。制御側とホスト側の ISA の 4 組とサービス名の登録順 2 通り、合計 32 回で出力 `dacbABCD2013X`、終了値 0。各回で動作中の 4 件を確認してから順に停止し、残る項目の PID と実行状態が変わらないことを確認した。重複名、上限超過、権限不足、未登録名、誤ったサービス種別を拒否した。`tests/control`、`tests/driver-service`、`tests/service-query` も通過。Linux AArch64 用は手元でクロスビルドと静的 ELF 検査まで実施した。実 Windows の SCM には登録しない。

[ccb0b2f0](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52270680857) では IP Helper の同一 2 本の PE を x86-64 と ARM64 の Linux ホストで確認。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52270680857/job/161646631052) の共通照会も終了値 0。

### WinHTTP

手元の Linux x86-64 で [両 PE](../tests/http/SHA256SUMS) が URL の日本語パス、ポート、短い出力バッファー、タイムアウト値を検査。互換環境では追加で古いハンドルと異常引数の拒否、自動検出失敗、プロキシ情報の解放も確認した。`build/httpopts` はメモリー上の仮想設定を 200 回照会、解放し、不正な型と別レジストリへの切り替えを検査した。Windows 側の参考試験には設定の書き込みも自動検出も含めない。

### RDP 接続拒否後の再接続

2026-12-28、Linux x86-64 で [最小の再現試験](../tests/rdp/refusal.cjs) が修正前の 1 本目で接続枠の解放数 0、期待値 1 で失敗。修正後は 12 本を 5 回反復して通過した。`tests/rdp-check` でも操作中の別クライアント、以前の認証コード、暗号化なしの接続が拒否された。これは Windows 標準クライアントとの接続成功を示す試験ではない。

### ネットワークサービス用 Windows PE

Linux x86-64 の手元環境で [自作のサービスホスト](../guest/network/SHA256SUMS) とクライアントの x64 と ARM64 の全 4 組を同時に実行した。`tests/network-services` を 4 回反復。毎回、4 サービスは実行中、追加の 2 件は未登録。起動後に [DNS](../tests/dns)、[IP Helper](../tests/iphelper)、[名前解決](../tests/wsname)、[WinHTTP](../tests/http) を実行し、利用終了後は全サービスの停止を確認。無関係なホストと通常起動のサービス用 PE を拒否した。初回の 560 回の反復照会が IPC 上限に達したため、上限を保って期限内の正の応答を再利用した。AArch64 版ランタイムは手元でクロスビルドと静的検査まで。

[共有サービス](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52272392276) と [DNSAPI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52271553284) は両 Linux ホストで成功。Windows Server 2025 の x64 では [DNS](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52271553284/job/161649549397) と [WinHTTP](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52273624071/job/161656412646) の共通部分が終了値 0。専用のサービス PE を実 Windows に登録していない。

### MSI レコード

手元 Linux x86-64 の `tests/installer-records` では [x64 と ARM64 の各 PE](../tests/msirec/SHA256SUMS) で UTF-16、日本語の A 系変換、整数、NULL、番号置換、解放後のハンドル、65535 番目のフィールド、300 回の文字列再割り当てを確認した。AArch64 ホスト向け ELF はクロスビルドと静的検査まで。参照側ではロケールに依存しない部分だけを比較する。

### ネットワークサービスと Windows Installer のデータ照会

[サービスホストの CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52276210809) と [ff0dbc3b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52277778477) の両 Linux ランナーで、サービスホストとクライアントの ISA の全 4 組を確認した。後者は MSI レコード試験、標準入力の 4 セル合計 352 件、RDP キットの再生成も通過した。最初の MSI レコード試験は既存の `tests/installer` ディレクトリと同名になり、CI が終了値 126 で停止した。呼び出しを `tests/installer-records` に分けて修正した。Windows Server 2025 x64（26100.34034、en-US）の [参照ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52276990070/job/161667575044) で x64 版のレコード試験は終了値 0。目標版との一致は未検証。

手元の Linux x86-64 で `tools/unit` の `compound` と `tests/installer-database` を個別に実行した。自作の [同一試験ソース](../tests/msidb/client.c) から作った [両 PE](../tests/msidb/SHA256SUMS) とも、3072 バイトのファイルを新規作成し、読み取り専用で開いて製品名、日本語、負数、NULL、列の型、主キーを照合して削除できた。両方とも通常用と `--args private` 用の終了値は 0。後者で破損、未対応構文、引数の寿命、ハンドル解放を追加検査した。Linux ARM64 用 ELF はクロスビルドと監査を通過。MSI 表の参照試験結果は別途記録する。製品のインストール、Tailscale、mstsc の接続は未達。

```sh
source tools/workspace-env
tools/host
tools/unit
tests/installer-records
tests/installer-database
```

`tests/com-apartments` を手元の Linux x86-64 で実施し、[同じソースからビルドした x64 と ARM64 の PE](../tests/aptcom/SHA256SUMS) が各 3 スレッドで終了値 0。初期化前、同じ方式の再初期化、モード不一致、参照回数の解放、暗黙の MTA を調べた。COM 初期化を追加した状態で `tests/network-services` と `tests/installer-database` も再実行して成功。

### MSI パッケージの参照試験

[041c1f02](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52280682506) の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52280682506/job/161679972003) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52280682506/job/161679971537) で `tests/installer-database` の両 PE が通過。Windows Server 2025 x64 26100.34034 en-US でも [同じ x64 版の照会](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52280682506/job/161679971798) が終了値 0。[Windows 11 ARM64 26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52276990070/job/161667575186) で MSI レコードの試験は終了値 0。いずれも目標ビルドとは別の環境。

手元の Linux x86-64 で `tests/installer-package` を実行し、各 6144 バイトの自作パッケージについて [両 PE](../tests/msipkg/SHA256SUMS) の通常と追加試験を確認。`[Mode] [1]` の展開で末尾の `]` が残り、両 ISA とも終了値 43 となる不具合を再現した。読み取り位置を修正後、同じ PE で全 4 回が 0。日本語、条件式、概要情報 9 件、セッションごとの値、削除と再設定 192 周を確認した。旧レコード、COM、表照会試験、概要領域の破損試験も通過。ARM64 ホスト用 ELF はビルドと監査まで。

```sh
source tools/workspace-env
tools/host
tests/com-apartments
tests/installer-package
```

新しい作業ツリーでの再生成には `tools/msipkg-probe` を 1 回実行する。コミット済みの PE と MSI のダイジェストに合わなければ失敗する。

[0d4066c2 での Windows Server 2025 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52283600795/job/161689546787) ではデータベースを開いて概要情報を読めた後に、相対パスを使った `MsiOpenPackageExW` が 1619 で失敗した。サービスとの作業ディレクトリの違いを切り分けるため、[GetFullPathNameW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfullpathnamew) で同じファイルを絶対パスにしてから渡す試験に変更。埋め込む MSI の 2 個のハッシュ、読み取り専用フラグ、比較内容はそのまま。変更後の PE は手元の Linux x86-64 で両方とも通過した。相対パスの環境差は未解決。

### 5 サービス同時稼働とファイルの再読込

2026-12-28、手元の Linux x86-64。`tools/unit` の `deploy`、`scm`、`netloop`、`systems`、`tests/service-group`、`tests/network-services`、`tests/system-services` を個別に実行した。ARM64 用 ELF はクロスビルドと監査まで。試験に使った [クライアント](../tests/msiinstall/SHA256SUMS)、[サービスホスト](../guest/system/SHA256SUMS)、[MSI](../tests/msipkg/PACKAGES.sha256) はすべて自作である。

| クライアント | サービスの PE | 再起動後の検査 PE | ファイル 2 件の配置と内容照合 |
|---|---|---|---|
| x64 | x64 | ARM64 | 成功 |
| x64 | ARM64 | ARM64 | 成功 |
| ARM64 | x64 | x64 | 成功 |
| ARM64 | ARM64 | x64 | 成功 |

`tests/system-services` は起動ごとに 19 バイトを生成し、2 番目の媒体ファイルを省略、短縮して失敗させ、ディレクトリが残らないことを確認する。正しいデータで再試行し、再設置による上書きを拒否。媒体を削除してから両ファイルを照合し、プロセス終了後に別の ISA の PE が同じ状態を開いて読み返した。別のスコープで同じ状態を開く試みは拒否され、別の新規状態に配置先は見えなかった。初期の試験名に含まれた下線がスコープ制約で拒否されたため、試験名を修正し制約を維持した。通信の隔離や製品の登録、GUI の確認は含まない。

比較記録として [0d4066c2 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52283600795/job/161689547369) は表照会と COM 初期化が 0、相対パスでの制限付きパッケージオープンは 1619。導入要求を発行する試験は Windows 参照環境では実行しない。

### 読み取り専用 MSI とプロセス終了の再検査

2026-12-28、Linux x86-64 コンテナ。`tests/installer-media` で自作 MSI 2 件と PE 2 件の全 4 通りを A/W のそれぞれで確認した。権限、リンク、パス遡行、FIFO、切り詰め、FAT 循環は拒否した。[公式 MSI の概要読み取り](tailscale.md#公式-msi-の概要を互換環境内で照会) は別の手動試験で、第三者コードは未実行。[cace3552 の Windows x64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52284536527/job/161692656033) は `MsiOpenPackageExW` に絶対パスを渡すと制限付きセッションも終了値 0。

[6dc208f3 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52285506455/job/161695901132) は先行する `triolaunch` で終了値 40。[ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess) の記載順と異なり、子プロセスの通知直後に第 1 主スレッドの待機が 0 以外を返した。以前の記録では WAIT_TIMEOUT と API 失敗を区別できなかった。新しい [試験](../tests/triolaunch/client.c) は初回の 0 ミリ秒待機を維持し、258 のときだけ上限 2 秒の追加待機時間をマイクロ秒単位で標準出力に記録する。通知後の終了値を一度だけ取得し、未通知・取得失敗・終了値不一致を区別する。手元の `tests/launch-set` は追加待機の出力も失敗扱いにし、全 16 通りで出力なし、終了値 0。

### DLL 4 本とメモリ制限

2026-12-28。手元の Linux x86-64 で `041c1f02` のクリーン検証が `tests/runtime-libs` で停止。`ea405571` 相当でも `ulimit -v 28672` でワーカーが ENOMEM を返した。`tests/runtime-libs` は上限を変えず、自作 EXE と DLL 4 本で修正を確認した。x64・ARM64 の双方が 28 MiB で正常終了し、16 MiB では引き続きマッピングに失敗した。通常上限 32 MiB と seccomp 適用の順序は変更していない。

[自作 MSI の配置と再読込](../tests/system-services) は [6dc208f3 x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52285506455/job/161695900693) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52285506455/job/161695901138) の Linux CI でも、それぞれ 4 通りのクライアントとサービスの組み合わせで成功した。Linux 用 RDP キット 2 種と Windows 用 1 種は両ジョブと手元で SHA-256 が一致した。同じ実行の Windows 11 ARM64 比較は前述の主スレッドの検査で停止した。

### 媒体のデータベース照会

2026-12-28。`ea405571` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52287475443/job/161702472377) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52287475443/job/161702472544) で媒体の概要照会 4 組と拒否試験を確認した。追加したカタログ試験は手元で `tests/installer-media` を実行。自作 MSI の 2 ファイル計 30 バイトとサービス表なしを両 PE、両媒体の全 4 組で確認した。`tests/compound.c` に 4 KiB 境界の文字列、未参照の長文、循環、列の不正な参照、NULL を含む複合キー、未対応のオブジェクト列の試験を追加した。[私有媒体の結果](tailscale.md#公式-msi-の製品情報と容量) は自動試験と区別する。

### MSI ストリームの先頭と EOF

2026-12-28、手元の Linux x86-64 で `tests/installer-cabinet` を実行。自作 PE 2 本でレコード生成、仮想ファイルの取り込み、サイズ、分割読み取り、巻き戻し、読み取り終了、フィールド上書きを検査した。さらに 2 種の自作 MSI を各 PE で読んで、131 バイト、1 フォルダー、2 ファイル、MSZIP 1 ブロックを確認した。実 Windows での比較は作業場所に書いた自作 MSI だけを対象とし、製品のインストールは行わない。[公式 MSI での読み取り](tailscale.md#圧縮方式) は別の手動試験。

### 圧縮 MSI からの作成と再起動

2026-12-28、手元の Linux x86-64。`tests/install-cabinet` は `tools/msideflate-probe` で作成した PE 2 本に同じ版の `tests/msicab` 用 MSI が埋め込まれていることを確認する。利用側とサービス側それぞれ x64、ARM64 の全 4 組で、圧縮ヘッダー破損と File 識別子不一致を個別に 1603 で拒否し、配置先が残らないことを確認した。正常な再試行で 2 ファイルを配置し、上書きを拒否。媒体を削除して終了し、サービスを起動せず反対 ISA の PE で再読込して計 30 バイトを照合した。`tests/mszip.c` で符号と辞書の境界、破損、切り詰め、チェックサム、`tests/deploy.c` で長さ偽装、衝突を検査する。製品用 MSI の導入と Windows での導入試験は未実施。

### 読み取り専用 MSI のインストール試験

2026-12-28、手元の Linux x86-64 で `tests/install-media` を実行。自作 `tests/msisetup` のクライアントとサービス各 2 ISA の全 4 組で、サービスなし 1601、媒体なし 1619、CPU 不一致 1633、外部ファイルが必要な MSI 50 を検査した。別 ISA から配置先がないことを確認後、正常な圧縮 MSI で 0、上書きで 1603 を確認。再起動後の 2 ファイルと導入前後の MSI の SHA-256 を照合した。ARM64 Linux 用ランタイムはクロスビルドと ELF 検査まで。

先行する `30998aa6` で [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52290222352/job/161711709777) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52290222352/job/161711709871) の両方で CAB のヘッダー検査 4 組が成功した。[Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52290222352/job/161711709363) でも `msicab` が 0 で終了した。`1654d897` の [Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52289212382/job/161708298214) は MSI 試験成功後に `editpastekey` の初回貼り付け結果が一致せず失敗した。後続の成功と区別して残す。

### 末尾までの媒体検査

2026-12-28、手元の Linux x86-64。`tools/author-msi --large` は自作の 125,829,152 バイトのデータを 3,841 ブロックに分ける。2 ファイルの境界はブロックの途中。`tests/check-media` は読取 PE と MSI の各 2 ISA の全 4 組で正常な検査、末尾 1 バイト破損の拒否（23）、同じ媒体のカタログのみの照会、別プロセスからの使用の拒否を確認した。通常、圧縮、大容量の全 6 MSI のハッシュ再現も照合。`tests/compound.c` で 512/4096 バイトの FAT、断片化、循環、異常終端、予約領域との重複、途中での媒体長変更を試した。`tests/mszip.c` は長さ 29 種 × 距離 30 種も確認。`tests/deploy.c` は検査権限とバイト数・回数の上限を試験する。

`999eaa15` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52291706996/job/161716599208) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52291706996/job/161716599165) で圧縮した自作 MSI の配置、壊れた 2 ケースの拒否、再起動の 4 組を確認した。

`a15f69cf` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52293055233/job/161721060417) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52293055233/job/161721060506) でも読み取り専用の自作 MSI から全 4 組のインストールと再読込が成功した。

### 120 MiB の展開、保存、読み取り

2026-12-28、Linux x86-64。`tests/install-large` を実行し、クライアントとサービスが各 2 ISA の全 4 組で自作 MSI の 125,829,152 バイトを配置した。再起動時に媒体を外し、合計 2 ファイルの属性、長さ、先頭、末尾、ページとファイルの境界、EOF を両方の PE から確認した。内容の照合は境界のサンプル。保存後に 1 ページを壊すとエラー 23。破損していないページは引き続き読めた。4 MiB での容量不足、スコープ違い、サイズ違い、上書き、変更、削除、名前変更、複写、マッピングの拒否も確認した。末尾ブロック破損で失敗したときは両メタデータスロットの SHA-256 が変化せず、再起動後に同じボリュームで正常な導入を再試行できた。

初回は 32 KiB 単位の転送で 2 回とも途中でタイムアウトした。64 KiB 転送、16 ページの一括書き込みにした後も 1 回は保存確定後にタイムアウトを報告した。進捗・確定・応答を分けた後の各 1 回の計測は、x64 クライアントと ARM64 サービスで 7.418 秒・11,572 KiB、逆で 5.560 秒・13,296 KiB。`tests/measure.c` による CLI の実時間と最大 RSS で、新規ボリュームの作成を含めない。

`642069d4` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52295090868/job/161727861407) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52295090868/job/161727860713) の双方で同一の自作大容量 MSI と読取 PE の全 4 組について、最後のブロックまでの検査と末尾破損の検出を確認。保存機能の試験とは分けて集計する。

### ファイル展開専用の相互運用

2026-12-28、Linux x86-64。`tests/installer-cabinet` で x64 と ARM64 の自作クライアント・サービス全 4 組の展開を実施。読み取り専用の 19 と 11 バイトを再起動後に読めた。従来サービス、保存領域なし、CPU 不一致、再配置は失敗した。自作 MSI の公開表を両 ISA から照会し、`tests/msiplan/expected.txt` と一致した。`tests/install-large` も 4 組成功。公式媒体で行った照会、配置、未登録の確認は [私有媒体の記録](tailscale.md#専用ボリュームへの展開と再読込) に分けた。

### サービスの設定保存と起動順序

2026-12-28、Linux x86-64。`tests/service-persistence` で自作の登録用 PE とサービス PE の全 4 組が成功した。登録後に別 ISA のプロセスから日本語表示名、実行ファイル名、起動区分、停止状態を読んだ。通常起動でディスパッチャーと制御を、自動開始でサービスからの状態 4 の報告後に利用側が動くことを確認した。終了後は停止状態で再度読めた。削除保留と、ハンドルの明示的なクローズまたはプロセス終了による削除も確認した。別スコープ用ボリュームの同名照会は 1060。指定を取り違えた場合は起動を拒否した。物理 ARM64、参照 Windows での同じ登録操作は未検証。Windows 上のシステム SCM にこの登録用 PE を向けない。

```sh
source tools/workspace-env
tools/host
tests/service-persistence
tests/control
tests/service-query
tests/service-group
tests/system-services
```

`tests/scm.c` には未完のレコード、スコープなし、無効な名前とパス、起動区分、長さ、予約フィールドの破損を検出する試験を追加した。

`2326ce56` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52300244220/job/161745062276) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52300244220/job/161745061671) では、各ホストで自作 MSI からの専用展開 4 組と、大容量の展開・再起動・CRC 検査 4 組が成功した。前のコミットで停止した `tests/dirwalk` の診断も復旧した。Tailscale の私有媒体は CI の対象外。

### 操作番号を変えない IPC の拡張

`65a85f5d` の両 Linux CI は起動表示試験の直後に停止した。手元で `tests/long-names` の末尾だけを再現すると、`rjjzero` の両 PE とも終了 255、出力 0 バイトで、予算超過時の操作番号が `0x35` から `0x36` へ変わっていた。原因は列挙の途中への ScConfig の追加。末尾に追加するよう直し、従来の診断と専用サービスの全 4 組を再確認した。予算と既存の期待値は維持した。

### 自作サービスの MSI 導入と保存された PE の実行

2026-12-28、Linux x86-64、外部ネットワーク遮断。`tests/install-service` による実行。要求元と同じ ISA の自作サービス PE を 1 回だけ MSI に収録し、両 ISA のインストーラーに同じ媒体を渡した。照会側はサービスと逆の ISA とした。

| 要求元と保存した PE | ファイル長 | x64 インストーラー | ARM64 インストーラー |
| --- | ---: | --- | --- |
| x64 | 4,096 | 成功 | 成功 |
| ARM64 | 4,608 | 成功 | 成功 |

`MsiInstallProduct=0`、終了値 0。媒体を外し、状態 1 を確認した後に、保存された PE が報告した状態 4、停止処理、終了を確認した。誤った ISA、異なる名前、同一長で変更した参照 PE、保存先の破損を拒否した。圧縮ストリームが壊れた場合はメタデータの SHA-256 が変わらず、サービスもファイルも見えない。処理途中で参照内容が変わる場合は `tests/volumeimage.c` でも検査。非圧縮、小型 CAB、大容量 CAB、サービス CAB の全 4 構成を既知のハッシュと照合した。

```sh
source tools/workspace-env
tools/host
tests/install-service
# ビルド結果と照合する場合
(cd build/msisvc && sha256sum -c ../../tests/msisvc/PACKAGES.sha256)
(cd tests/services && sha256sum -c SHA256SUMS)
```

[自作サービス用 MSI の SHA-256](../tests/msisvc/PACKAGES.sha256) と [PE の SHA-256](../tests/services/SHA256SUMS)。参照 Windows の SCM への導入は行わない。

`c2e23c8e` の IPC 操作番号の修正後、手元の `tests/long-names` も全 135 記録、48 境界例、上限超過試験が両 ISA で成功した。

### Windows Installer 製品の再照会

2026-12-28。Linux x86-64、ゲストは両 ISA ともインタープリター。`tests/install-product` は x64 版の導入を ARM64 のサービスに、ARM64 版の導入を x64 のサービスに依頼する。媒体を外した後の x64 / ARM64 両方の検査 PE から、同じ製品の列挙、状態 5、版 1.2.3、言語 1041、発行者、製品コードとパッケージコード、キャッシュからの再オープンを確認した。自作 MSI は順に 11,264 / 11,776 バイトで、保存したデータを元のファイルと全バイト比較した。

関連製品検索は両列で 16 / 32 ビットの属性それぞれ 9 行中 5 行が一致。版の上下限、4 番目の数値、言語一覧、除外、別ファミリー、既存値への追記、再実行、制限セッションを検査した。別の空の保存領域では製品、関連製品とも 0 件。壊れた GUID を含む導入、再導入、上位ビットの異常を含む検索のいずれも失敗し、保存領域のメタデータは不変。未検証の顧客アプリの隔離と Windows 実機上のシステム変更はこの合否に含めていない。

`tools/host` の後に `tests/install-product` を実行する。未生成の場合、`tools/author-msi --product`、`--search`、`--search-wide` を各 1 回実行し、テスト資材の SHA-256 を照合する。PE はコミット済みの共通ファイルを利用する。再生成を照合する場合は空の build で `tools/msiproduct-probe`、`tools/msisearch-probe`、`tools/msiupgrade-probe`、`tools/msischema-probe` を各 1 回実行する。

### レジストリからの MSI プロパティ検出

2026-12-28。Linux x86-64 で `tools/host`、`tests/installer-search`。自作検査 PE は両 ISA で `10.0.26300.10253`、自作 MSI と検査 PE の組み合わせ 4 件で `AppSearch=0 registry=ok directory=ok rollback=ok` を確認。ユーザー領域と機器領域の同名キーを混同しないこと、負の整数、先頭の #、日本語、バイナリ、環境変数表現、既定値、値名の置換、フォルダー削除後の検索、未対応値での取り消しを含む。旧ハンドルと変更拒否は `tests/keys.c` で検査する。検査 PE の再生成は `tools/machinever-probe`、`tools/msiapp-probe`、`tools/msiloc-probe`、`tools/msisignature-probe`。自作の媒体は `tools/author-msi --locator` で生成。Windows 補助機の実行と対象ビルド実機での合否を区別する。

### MSI の実行順、条件付き失敗と保存

2026-12-28、Linux x86-64。`tools/host` と `tests/install-sequence`。自作 MSI と読み手の 4 通りで、表の物理順を崩してもユーザー設定を保存後に検索し、複数プロパティを参照できた。条件が偽の DLL、実行が必要な未対応 DLL、LaunchConditions 不成立を別のケースで検査。後者 2 件でそれぞれ 50、1603。通常の導入サービスでも、DLL が必要なケースでは保存ファイル全体のハッシュ不変、成功ケースでは 2 ファイルを再オープンし内容を比較した。`tests/msiver` は両 ISA とも VersionNT と VersionNT64 が 603、版の条件が真。補助 Windows での実測は別記する。

再生成は `tools/msiver-probe`、`tools/msiwhen-probe`、`tools/msiseq-probe` と `tools/author-msi --sequence`、`tools/author-msi --sequence-install`。検査では同じ列の PE と MSI をハッシュ照合して共有する。

### MSI 即時実行 DLL の試験

2026-12-28。Linux x86-64 で [tests/install-dll](../tests/install-dll) を実行。x64 と ARM64 のどちらも自作 PE をインタープリターで実行した。最初は実行権の照会に任意読み出し専用の関数を使い、両 ISA で停止した。エクスポート検証と同じ実行権の必須検査にそろえて再試験した。

| 媒体・サービス・DLL | DLL の SHA-256 | 配置後に読み直した PE | 結果 |
| --- | --- | --- | --- |
| x64 | `314ab63d9047a36d66dbff918166e7ee62c27ffe1f7b5a954fed89a30d155b99` | ARM64 | 0、30 バイト一致 |
| ARM64 | `4a07aafab942055628cde1c39046230a2147e3edb121ce3c59762a7f8fb9def0` | x64 | 0、30 バイト一致 |

DllMain のアタッチ、IsWow64Process2 の実行、プロパティの読み書きと後続条件を検査した。承認なし、別のキー、媒体中の DLL 改変、別 ISA の参照、別 ISA のクライアント、エクスポート欠落、キャンセル、後続条件の不一致では配置されず、ボリューム全体のハッシュも一致した。Linux ARM64 へのクロスビルドは実行結果に含めない。日本語版の参照 Windows は未検証。

```bash
source tools/workspace-env
tools/host
# 空のビルド先で自作 DLL を再生成する場合のみ各 ISA を一度ビルドし、ハッシュを照合する
tools/msidll-probe
tests/install-dll
```

### MSI の Binary 表

2026-12-28、Linux x86-64。`tests/install-binary` で x64 / ARM64 の自作 MSI と x64 / ARM64 の自作検査 PE の 4 組が通った。`tools/host` 後に実行する。自作 DLL の埋め込みは `tools/author-msi --dll` と `--objects` で行い、同じ 2,560 バイトの DLL を使う。PE の再生成は空のビルド先で `tools/msibinary-probe` と `tools/msibind-probe` を各 1 回。ハッシュは各試験ディレクトリにある。

初回に 5 件目でエラー 8 となった。再現用の 6 件入り MSI では、4 件を保持中の拒否、レコードを一つ閉じた後の再取得、既存レコードと未取得ビューのデータ維持を試した。別の検査では `Binary` と `_Streams` から同じ自作 DLL を 61 バイトずつ最後まで比較した。存在しないストリーム、不正な主キー、オブジェクト列の不正な値も拒否した。Linux ARM64 のクロスビルドと Windows の実行結果は別扱い。対象 Windows ビルドでの比較は未検証。

2026-12-28、同じ外部媒体を繰り返し開く [小さい再現 PE](../tests/msireopen/client.c) を追加した。Linux x86-64 上の x64 と ARM64 の修正前は `pass=2 index=0 status=1620`。修正後は両方で `opened=18 bytes=7755`、終了 0。各項目の長さと先頭 1 バイトを照合する。再現は `tests/install-binary`。Linux CI では f626746d の自作 DLL 試験が x64 と ARM64 の各ホスト上で両 ISA とも通過した。

Windows Server 2025 x64 の補助参照で 9d352509 の `msiver` は VersionNT と VersionNT64 が 602、WindowsBuild が 9200、MSI は 5.00、gate は 1 だった。実機報告の NT ビルドは 26100.34034。現行の 603 との差を記録し、対象の日本語版 Windows 11 とマニフェストの有無をそろえた比較は保留する。サーバー版の値をクライアント版に一律適用しない。

### 大きな DLL と別の DLL を使う導入

2026-12-28、Linux x86-64 から自作 x64 と ARM64 の MSI を実行した。自作 DLL は各構成 1 回生成し、ハッシュの記録を両ホスト用に共有する。`tests/install-pair` で同一パッケージにある 2,560 バイトの Actions.dll と [Verify.dll](../tests/msipair/verify.c) を実行した。許可の列挙順が正順・逆順のどちらでも、後者の再配置、アタッチ、デタッチ、再ロード、セッション引数、条件、終了値 0 と別 ISA からの再読込を検査した。後者の許可が欠ければ 599 番でエラー 50。キー重複、組み合わせ違い、最後の 1 バイトの改変も拒否し、保存領域の全体ハッシュは不変。

最大長の入力では当初 2 領域が必要になり、8 MiB の境界試験がメモリ不足で失敗した。入力用の私有領域を兼用し、同じ上限のまま 8 MiB ちょうどのゼロ列がヘッダー検査に進み、1 バイト超えると長さで拒否することを確認した。この試験から 8 MiB の任意のプログラムが動作するとはいえない。ホスト単体試験は移動前後のデータを独立した配列で作り、空白・方向・未初期化領域の 65,536 通りを照合した。

実装作業中の測定。空の保存領域に対する CLI 起動から導入終了まで。3 回の中央値を項目別に算出した。時間はミリ秒、ピークメモリは wait4 の ru_maxrss で KiB。保存領域作成と再読込は時間外。他の試験も同時に動いているため、小差を性能改善とは判定しない。

| Windows PE | 大きい DLL のバイト数 | 1 本の時間 | 2 本の時間 | 2 本の CPU 時間 | 2 本のピーク、領域別 | 2 本のピーク、領域兼用 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| x64 | 3279872 | 147.99 | 301.38 | 220 | 22504 | 21472 |
| ARM64 | 3280384 | 209.97 | 281.16 | 180 | 22488 | 20880 |

```bash
source tools/workspace-env
tools/host
tools/unit
tests/install-pair
tools/msi-profile | tee build/msi-profile.tsv
tests/msi-records
```

再生成する場合は空のビルド先で `tools/msidll-probe` と `tools/msipair-probe` を各 1 回使う。`tools/author-msi --pair` は二つの生成済み DLL を自作媒体に格納する。通常の試験は記録済みの DLL を使用する。実行スクリプトはハッシュ、コミット、実行方式、時間、CPU、ピーク、標準出力、終了値を記録し、`tools/collect` が両 Linux CI の結果を別ファイルに抽出する。ARM64 ホストへのクロスビルドは実行に含めない。

### MSI から見た OS とプロセッサー

2026-12-28。[Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52310686103/job/161780230110) の 26200.10251 と [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52315450341/job/161796428420) の 26100.34034。`tests/msiver` の対応 OS 宣言なしで VersionNT / VersionNT64 はともに 602、WindowsBuild は 9200、SP は 0、MSI は 5.00、UI は 3、条件の判定は真。製品種別は順に 1 と 3、Msix64 / MsiAMD64 は各機で同値の 3460 と 26。Arm64 プロパティは両方とも空だった。指定の日本語版 26H2 は未検証。

`tools/host && tests/install-sequence` で手元の Linux x86-64 から両 ISA の宣言なし、8.1 宣言、現行宣言の計 6 件を検査した。対応 OS の宣言なしは 602 / 9200、宣言ありは暫定 603 / 9600。ビルドは `tools/msiver-probe` が自作ソースを ISA ごとに一度コンパイルし、それぞれの構成で一度ずつリンクする。従来の 2 本の SHA-256 は不変。1.106.6 の MSI 2 種について、実行順の照会 4 件と空の専用領域での通常導入 4 件を再試験した。すべて 28 件処理、36 件スキップ、337 番で 50。第三者の DLL は実行していない。

[44fd2f33 の手元の計測記録](msi-44fd2f33-local.tsv) は自作 MSI を各 3 回。DLL 2 本の導入で x64 は平均 261.2 ms、最大 RSS 21,268 KiB、ARM64 は平均 249.8 ms、最大 RSS 21,692 KiB。起動と終了を含み、専用領域の準備と導入後の再読込は別に行った。

### ファイル位置で参照する PE 証明書表

2026-12-28、Linux x86-64。`tools/host && tests/certtable-layout` で x64 と ARM64 の 12,336 バイト、2,109,624 バイトの 4 本が終了値 0 になった。[自作ゲスト](../tests/certtable/client.c) がヘッダーの位置と長さを読み取り、同じ値を RVA とした場所がゼロ初期化のままであることを確認し、書き込みと再読込に成功した。各 ISA でファイルの切詰め、セクションとの重なり、不正な長さ、型、詰め物など 44 件をロード中に拒否し、ドライバーへの付加も拒否した。`tests/negative`、`tests/driver-service`、`tests/delay-imports` と `tests/install-pair` も通過。`tools/host aarch64` はクロスビルド後の ELF 監査のみ。署名者が空の試験用データであり、信頼確認の試験は未実施。

[44fd2f33 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52317622071/job/161803869953) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52317622071/job/161803869810) で `tests/install-pair` を確認。両ゲストの DLL 2 本、通常順と逆順、最終バイトの差、権限、導入後の別 ISA からの読込が通った。物理機の結果は未検証。

### MSI からのサービス状態照会とインストール後の起動

2026-12-28。手元の Linux x86-64 で `tools/host && tests/install-dependencies`。自作 MSI の 337 番が CPU を調べ、599 番は別の自作 DLL がプロパティから読み取った 4 サービスを照会する。修正前は x64 と ARM64 で 599 番がともに 1603 だった。同一ハッシュで修正後は両方とも 0。登録後に媒体を外し、保存ボリュームのサービス PE を独立した許可済み PE と照合して起動した。それぞれ逆の ISA から停止、実行中、再停止を確認した。

4 種のサービス名を一つずつ存在しない名前に差し替えると計 8 件とも 1603 で中止。DLL 1 本だけを許可した 2 件は 50 で中止。全件でボリューム全体の SHA-256 は不変、サービスは未登録、配置ファイルもなかった。`tests/scm.c` で他の送信元、期限切れの要求、未受領とコミット後、過大な権限、停止中、別所有者、解放済みハンドルを確認した。再生成時は `tools/msideps-probe` の後に `tools/author-msi --dependencies`。元の service、product、pair、dll の各 MSI を生成済み PE から再構成して従来のハッシュと照合した。

[26e2981f の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52319436744/job/161810080659) で `msiver` は 602 / 9200、`msieight` は 603 / 9600、`msicurrent` は 1000 / 26100。暫定実装との違いを修正し、手元で両方の現行 PE が 1000 / 26300 を得た。指定した日本語版の補助比較は未実施。

### インストーラーからゲストへの通知

2026-12-28。Linux x86-64 で `tools/host && tests/installer-messages`。`tests/msiui` の自作 PE 2 本はいずれも初期レベル 1、非表示にした後の UILevel 2、モードのビット集合 8。INFO と USER のハンドラーはこの順に各 1 回呼ばれ、両方の文字列と 64 ビット引数が一致した。戻り値は 1 と 7。フィルター対象外と登録解除後の戻り値は 0。`tools/msiui-probe` は新しいビルド先でのみ再生成する。Windows 参照試験では同じ PE の観測値を記録し、独自実装の期待値は与えない。ここで試したパッケージは自作で、Tailscale の導入結果は含まない。

### 導入中の起動と停止

2026-12-28。手元の Linux x86-64 で `tools/host && tests/install-start`。`tools/author-msi --start-service` が [固定した MSI](../tests/msistart/PACKAGES.sha256) を作る。各 PE は [同一のハッシュ](../tests/msistart/SHA256SUMS) のものを使用する。サービス PE と MSI の CPU は同じ。各セルの CPU 実行はインタープリターである。

| クライアントとサービス | x64 の msiserver | ARM64 の msiserver |
|---|---|---|
| x64 | DRLPSX | DRLPSX |
| ARM64 | DRLPSX | DRLPSX |

D はディスパッチャー開始、R は稼働報告直前。L はクライアントが導入成功後に両サービスの稼働、異なる PID、停止権限の拒否を確認した時点。P は停止処理、S は停止報告直前、X はディスパッチャー終了。いずれもゲストが出力し、終了値 0。新しいプロセスからは保存したサービスが停止中と見え、同じ PE の再承認による自動起動時に反対 ISA の PE から状態 4 を取得した。

開始指定なし、未対応の操作、削除の要求、予約ビット、パスの不一致、内容が 1 バイト違う承認ファイルを拒否した。サービスへ渡す名前を変えた場合は D だけを出して稼働前に終了し、クライアントが 1603 を取得。公開済み 2 世代の SHA-256 は不変で、再読込すると両サービス名に 1060、ファイルは存在せず、正しい条件で再試行できた。ARM64 の Linux はこの時点ではクロスビルドと ELF 監査まで。比較用 Windows のサービス登録や実ホストの SCM 変更は行わない。

### 2 本の DLL とサービスの同時検査

2026-12-28。`tools/host && tests/install-dependencies --start`。Linux x86-64 で x64 版と ARM64 版の [自作 MSI](../tests/msiflow/PACKAGES.sha256) を使用。最初は 3 プロセス構成が読み取り終了の検証で停止した。明示起動の場合だけプロセス数を 3 とし、DLL の照合権限はインストーラーに限定した。追加したサービスのプロセスに読み取り権限も終了処理の権限もないことを `tests/deploy.c` で検査した。

両版で 337 番が CPU を確認し、599 番が前提サービスを照会し、イベント 163 で別プロセスのサービスが起動した。導入時の出力は DRLPSX、終了値 0。媒体を外し、反対 ISA のクライアントから再起動後の状態 4 を確認した。最初の DLL のみ許可した 2 件は 50、必要なサービス名を一つずつ変えた 8 件は 1603。全件でボリューム全体の SHA-256 は不変。既存の 2 プロセス版も再試験した。

### MSI の Windows 補助比較

[Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52319436744/job/161810079745) はアプリの宣言なし、8.1、現行の順に 602 / 9200、603 / 9600、1000 / 26200。MsiNTProductType は 1、Msix64 と MsiAMD64 はともに 3460、Arm64 は空。対象ビルドでの値は未検証。

[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52324539684/job/161827515782) は `msiui` で 2 回の通知、順序 67、戻り値 1 と 7 が一致。modes は 8200、matched は 0 で、独自実装の 8 と 3 に差がある。追加のビットは [MSIRUNMODE_ZAWENABLED](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetmode)。[オンデマンド導入](https://learn.microsoft.com/en-us/windows/win32/msi/installation-on-demand) はまだ実装していないので対応済みと返さない。

`tests/msitext` は [MsiFormatRecordW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiformatrecordw) の結果と [外部 UI](https://learn.microsoft.com/en-us/windows/win32/api/msi/nc-msi-installui_handlerw) の文字列を同一レコードで比較する。出力は処理結果、呼出回数、整形結果、通知内容の順。自作の短い文面に含まれない文字は伏せ、空白を _、復帰を R、改行を N、タブを T とする。`tests/installer-messages` で手元の両 ISA の 4 件ずつを確認した。

### MSI に含まれる PE の公開ヘッダーの検査

2026-12-28。Linux x86-64 で `tools/host && tests/installer-linkage`。自作 MSI 2 版を両 ISA の検査 PE から読み、2,560 バイトの DLL の通常インポート 6 件と約 3.3 MB の DLL の 2 件を取得。名前を 1 文字変えると未対応 1 件。名前への改行混入、指定のない媒体検査、存在しない Binary キーを拒否した。`tests/peinventory.c` は短縮した各長さ、範囲外と重複セクション、PE32 と PE32+ の取り違え、混在形式、CLR、名前と番号の不正値を検査する。32 ビット命令実行の試験には数えない。

[d5858ef2 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52326515520) は Linux x86-64 と AArch64 の両ランナーで `tests/install-start` の 4 組ずつが成功。どちらも自作サービスだけを起動した。ベアメタル確認、第三者プログラムの起動、商用の顧客隔離は未検証。

### 日本語文字列と MSI レコードの再利用

2026-12-28。Ubuntu LLVM 18.1.3。`tools/strprofile-probe` と `tools/msishape-probe` は設定ごとに各 PE を一度生成し、対応する `tests/*/SHA256SUMS` と照合する。再実行には `source tools/workspace-env`、`tools/host`、`tests/character-types`、`tests/installer-messages` を順番に使う。手元の Linux x86-64 で自作インタープリター両方が同じ値を返し、`tests/locales.c` の境界、未対応時の出力保持と比較順の試験も通過。Linux AArch64 版はこの時点でクロスビルドと静的監査まで。

[0d207e4d の Server 2025 x64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52327402489/job/161837360121) では `msitext` の初回の整形結果が `item_79`、受信側が `??_79?item_79` になった。次の呼び出しでは整形側にも同様の接頭部が見える。`?` は試験側で伏せた文字。未特定の文字を推定して補わず、フィールド 0 を追加で観測する。日本語版 Windows 11 26H2 実機での一致は未検証。

### スレッド終了時の解放と画面の読み戻し

2026-12-28。`source tools/workspace-env`、`tools/host` の後に `tests/fiber-values`、`tests/console-screen`、`tests/installer-messages`、`tests/installer-linkage`。手元の Linux x86-64 で両 ISA の同一テストに成功。`FlsFree`、復帰、`ExitThread` を合わせて 4 値を各 1 回解放、別スレッドと主スレッドの分離を 5 回反復。画面に「日本」を書いた直後の座標は (4,0)、左右の属性は 286、542。`tools/unit` に枯渇、再入、閉鎖済みハンドル、読み書き権限、スクロール、無効な UTF-16 と CP932 を追加。Linux ARM64 バイナリはクロスビルドと監査、実機 4 セルは未検証。

[サーバー x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52330668665/job/161848631110) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52330668665/job/161848630358) で `msiord` の 29 件の名前が一致した。その後 `msishape` の角括弧を正規表現で受け付けられず両ジョブは失敗。検査の誤りを修正し、接頭部の有無と末尾異物を自動試験にした。INFO 通知前後の差は、外部ハンドラーがなくてもフィールド 0 に残る。追加の `msitag` と `msislots` で接頭部の文字と公開関数の番号を分離して調べる。

[別の x64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52329524789/job/161844661714) の `bxstop` は存在とラベルのマスクが 196、表示が 0。モーダルループ内のタイマーが親の表示前に動く可能性に備え、親ウィンドウが可視になるまで試験操作を保留する。既存の期待値、時間上限、失敗検査は維持。`tools/class-probe` で `tests/bxbase/api.h` を使う 29 組をそれぞれ 1 回再生成し、ローカルで全 30 組の通常・負例を再確認。

### Windows Installer の番号による呼出しと読取専用操作

2026-12-28。`source tools/workspace-env`、`tools/host` の後に `tests/installer-linkage`、`tests/installer-database`、`tests/installer-messages`、`tests/character-types`、`tests/console-screen`。Linux x86-64 の隔離プロセスで自作 x64 と ARM64 PE を同じコマンドで実行した。自作 PE は `tests/{msiimport,msiview,msicost,msimodes}/SHA256SUMS` で固定。番号だけの 6 インポートによるレコード結果は両方 `4109,2,26085,26412`。存在しない番号、0、予約ビットは起動前に拒否。ビュー照会、重複、必須列、バッファ不足、費用計算の順序、設定変更後の無効化、セッション間の要求ビット独立性を検査した。再起動要求テストは互換環境だけで実行する。

[自作 PE による 29 番号の照合](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52330668665) は補助 Windows 2 環境で一致。[Server 2025 x64 の追加観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52332871303/job/161856145740) から 64 個の名前の番号、製品言語 1041 の INFO 通知（正の番号でフィールド 0 に `情報 [1]。` が累積）、日本語文字属性、リダイレクト時の WriteConsoleW エラー 1 を確認した。画面 CP は参照先 65001、互換環境 932。MSI モードのマスクは参照先 8200、互換環境 8 で ZAWENABLED に差がある。この Windows ジョブは別の `editsecret` で貼り付けが選択範囲の削除だけに終わり失敗した。使い捨てクリップボードの補助試験だけでその全 96 語を記録後に最大 2 回再試行し、通常の正解との完全一致を求める。原因は未確定。

### 4 プロセス画面の再試験と OLE の基本値

2026-12-28。手元の x86-64 Linux で `c0ab13b6` の `tests/appdesk-ui --tall` が 1,114,112 バイトの状態領域予約で ENOMEM。親のスタック上限を 1,536 KiB に下げた再試行は通過。画面の予約を変更後は親の通常設定 8,192 KiB で同じテストと通常版が成功。1024×720 の 4 クライアント用画素配列は計算上 18,284,544 から 17,694,720 バイトに縮小。RSS の差とは区別する。13 行の入力、最大化、保存、再読込と両 ISA を入れ替えた再起動を確認。`tests/monitor` と `compose` の追加試験は 321×97 の端の独立性を含めて成功。

`source tools/workspace-env` と `tools/host` の後、`tests/ole-values`、`tests/file-positions`。自作 PE の x64 と ARM64 で BSTR の埋め込み NUL、奇数長 3、値の深いコピーと参照の保持、540 回の確保・解放、未対応型、異常な長さと解放位置を検査。ファイルは 3 バイトのまま 4 GiB 境界をまたぎ、失敗後の位置、短い名前の長さと同一バッファへの書戻しを検査。Linux ARM64 向けはクロスビルドと静的監査まで。OLEAUT32 の番号と位置変更時のエラー値は Windows 参照待ち。境界試験 `oleguard` は互換環境専用。

### 分離した MSI の状態試験と単方向リスト

2026-12-28。`b6cf463f` の補助 CI で [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52336580001/job/161868816444) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52336580001/job/161868817273) の両方が同じ 2 版の PE に成功。[Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52336580001/job/161868816983) で MSI 番号による 6 呼出しは一致。初回費用計算前のパス 267、コンポーネント 1607 と出力引数の保持、CostFinalize 後も CostingComplete が 0 の点を反映した。コンポーネントを選択してもドライブ全体の空き容量評価は完了していない。連続操作したビューで次行が 259、検証が 1627 になった差は、ビューを毎回開き直す `msicursor` と別に追跡する。比較ジョブの通過だけで出力一致と判定しない。

手元は `source tools/workspace-env`、`tools/host`、`tests/runtime-values`、`tests/installer-messages`。Linux x86-64 上で自作の x64 と ARM64 がともに、2 スレッドから登録した 256 件を重複なく回収し、各スレッド内の逆順と最後の空リストを確認。これとは別にリスト一括追加、全件取出し、未整列ヘッダーの停止、実行ファイルとそのデータの所属、ポインター往復を検査した。両 ABI の Windows でのリスト内部値の比較は保留。

### グローバルアトムの共有範囲

2026-12-28。Linux x86-64 で `source tools/workspace-env`、`tools/host`、`tests/atom-tables`。2 セッションに各 2 プロセスを同時起動し、両者の文字列が存在する間に双方向で照会した。各セッション内の x64 と ARM64 が共有名を取得し、相手セッション名とプロセス専用名は取得できず、両方の参照を削除した後に名前が消えた。担当 CPU を入れ替えて同じ結果。仲介側の `handletable` 単体試験で奇数バイト、埋込み NUL、範囲外番号、参照数上限を拒否した。初回は新規 IPC 番号を描画命令に振り分けて停止したため、専用の分岐と同時実行の回帰試験を追加した。

[Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52338880891/job/161876736093) で `b18bce72` の `olevalues` が 10 個の番号すべてと一致し、`shortseek` の全フィールドも一致。[Linux 2 環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52338880891) ともに両方の PE を実行した。補助 Windows 11 ARM64 では [先の 64 件](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52332871303/job/161856146065) も確認した。対象の日本語版の結果とは区別する。

### 2026-12-28 Tool Help と画面の再試験

`tools/host && tests/task-snapshots`。手元の Linux x86-64 コンテナで単独では 1 プロセス、異種 PE 同時起動では 2 プロセス。各々のスレッド合計が 1→2→1 と 2→3→2。停止状態で採った一覧をスレッド終了後に読み、古いハンドル、一覧種別、ANSI/Wide 切り替えと独立した走査位置もテストした。両方の ISA を先頭にして合格。`tests/child.c` で未起動の枠の非表示、子の親 PID、他所有者と不正な通知の拒否を確認。Linux ARM64 向けは手元で静的ビルドと監査のみ。実機と日本語 Windows 11 上の比較は未検証。

同じ実行ファイルで既定スタック 8192 KiB のまま `tests/appdesk-ui --tall` と `tests/appdesk-ui` が通った。大きい画面での編集、保存・再読込、最大化、PE の ISA を逆にした再起動を含む。`c0ab13b6` の全 220 工程の再試験にはスタック 1536 KiB を使用。試験はローカルの机であり Tailscale 接続ではない。

### 2026-12-28 検索と費用計算の修正

[比較 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52340185902/job/161881217007) の `ca5c1f24` と同じ自作 `msiview`、`msicursor`、`msiphase` を使用。手元の x86-64 で `tests/installer-database`、`tests/runtime-values` の両ゲストの当該記録が一致した。2 行目の SEEK 後の Fetch は 259。失敗後はレコードが空になり、次は先頭行。検証表なしの VALIDATE/VALIDATE_NEW は 1627 で列エラーなし。別途 `tests/compound.c` で独自の検証表を使い上下限、重複、不足列、未対応のカテゴリを試した。

CostInitialize 以降はソースの取得が 0、宛先は最終段階まで 267。INSTALLLEVEL 変更直後にも既存の計算結果は読める。`tests/installer-messages` の `msicost` の非公開モード用に変更後の値と明示的な再計算、出力先が作成されないことを再検査した。手元では両ゲストとも合格し、Linux ARM64 ランタイムはクロスビルドと監査を実施した。比較先は対象の日本語版 Windows 11 とは区別する。

### 2026-12-28 プロセスの所有権と時間

手元の Linux x86-64 コンテナで `tools/host && tests/process-access`。両 PE で疑似ハンドルと自分の実ハンドルの時刻・ファイル名、個別の照会権と待機権、終了コード 79、古いハンドルを検査。親子の ISA 全 4 組で停止中の子の取得、終了要求の拒否、再開、親へのアクセス拒否、自分の終了、終了コード 2146435131 と終了時刻の取得を確認。`tests/processes`、`tests/process-libs`、`tests/task-snapshots`、単体の child、handletable、boundary も合格。ARM64 は手元で静的ビルドと監査まで。対象 Windows と実機は未検証。

[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52341340812/job/161885192101) で既存の `atomname` の短い出力、未登録の名前、番号指定、範囲外の結果が一致。[Linux 両環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52341340812) で 2 セッション 4 プロセスの相互不可視も再確認した。

### 2026-12-28 FormatMessage

`tests/runtime-values` の自作 PE `messages` で x64 / ARM64 とも `insert=18,1 module=12,1 alloc=8,1,1 va=13,1 ignore=12,1 ansi=9,1 short=0,122 absent=0,317`。私有モードの CP932 と UTF-16、既知のサービスエラー、無効な書式、引数なしも検査した。`tests/nls.c` で表の途中切れ、不正な範囲・オフセット・終端・フラグ、ID の最大値を検証。手元の Linux x86-64 コンテナで両 PE が成功、Linux ARM64 は手元ではクロスビルドと監査。対象の日本語 Windows 11 は未検証。

### 2026-12-28 サービスの説明文と既存領域

`tools/host && tests/service-description && tests/service-persistence`。手元の Linux x86-64 コンテナで自作制御 PE とサービス PE の ISA 全 4 組に成功。設定した日本語説明文を反対の ISA から再読込。短い出力先、権限不足、改行、未実装レベルを拒否し、読取り専用再開では領域ハッシュ不変。空文字列で削除し再開後も空のまま。従来の登録・起動・停止・削除と他セッションの試験も成功。当初、長さ 4 バイトを 2 バイトに変更した偽装を検知できなかったため、末尾のゼロも記録する方式に修正した。`tests/scm.c` の短縮、範囲外、不正終端、途中切れ、未知バージョンすべてに合格。手元の ARM64 向けはクロスビルドと監査のみ。比較 Windows の実 SCM には登録しない。

### 2026-12-28 既知の SID と名前の往復

`tests/runtime-values` の `sidcheck` を手元の Linux x86-64 で実行。両 PE で `probe=0,122,16 group=4,1,1 name=16,1` を確認。私有モードでは 0〜15 要素、番号の最大値、旧形式を含む識別子の往復、余分な区切り、不正な要素数、他ドメインとリモート指定の拒否も合格。Linux ARM64 向けは手元では静的ビルドと監査のみ。対象の日本語 Windows 11 は未検証。

### 2026-12-28 トークンの照会と変更

手元 Linux x86-64 で `tests/runtime-values` の `tokenview` が x64 と ARM64 の両方で `user=valid type=1 world=1 privilege=23`。Windows 比較側は照会のみ。InchikiBox 限定の private でバッファ不足時に変化なし、照会と変更の分離、無効化・復元・削除、未割当を試験。`tests/child.c` で親子を越えた利用・取得、継承指定の複製、解放後を拒否。ARM64 ホスト用は手元でクロスビルドと静的監査まで。対象 Windows 11 日本語版での照合は未検証。

### 2026-12-28 セキュリティ記述子の往復

手元 Linux x86-64 の `tests/runtime-values` で、自作 `sdcheck` は x64 と ARM64 共に `acl=2,52 flags=4102 relative=100 absolute=40`。拒否と許可の順、削除、再挿入、所有者とグループ、制御ビット、必要長、絶対形式への復元を検査。private では ACL の容量不足、末尾 ACE の切断、過大な SID、ヘッダー内と巻き戻るオフセットを拒否。ARM64 用のホストは手元でクロスビルドと静的監査まで。日本語版 Windows 11 の結果は未検証。

### 2026-12-28 許可と拒否の合成

`tests/runtime-values` の `trustee` で、手元 Linux x86-64 の両 PE が `count=2 modes=3,1`。元リストを保持して拒否を追加し、再取得した SID・マスク・順番を検査。private では名前解決、既存マスク変更、置換・取消、未知の名前と上限超過の拒否を検査。Linux ARM64 は手元でビルド・監査まで。日本語版 Windows 11 は未検証。

[62cc5b8a の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52347303506) では Linux x86-64 と ARM64 で `sidcheck` の両 PE が同じ値を返した。ホストされたランナーで、物理機の検証とは区別する。

### 2026-12-28 補助 Windows のサイズ・リスト比較

[Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52348460251/job/161909600305) の `tokenview` は手元の両 PE と一致。ジョブ全体は `rwbig` で失敗した。追加の完全な記録と PE ハッシュを `tests/growth-samples.tsv` に保存し、各語を個別に壊した場合を比較側に追加。手元で PowerShell の実行は未検証。手元 x86-64 の `tests/runtime-values` では両 PE で `sidcheck` が `name=72,1` を返す。

[Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52340185902/job/161881217701) と [Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52340185902/job/161881217007) で単一追加後の [SLIST](https://learn.microsoft.com/en-us/windows/win32/api/interlockedapi/nf-interlockedapi-interlockedpushentryslist) の第 1 語のビット 16〜47 は 0 と 2。現行実装は共に 1。`syswide` は上位も調べるため、第 1 語を 32 ビットずつ、リンクの下位 4 ビットを別に記録する。手元で両 PE を実行し [一括追加](https://learn.microsoft.com/en-us/windows/win32/api/interlockedapi/nf-interlockedapi-interlockedpushlistslistex)・取り出し・全削除・繰り返し後の深さと順番を確認。構造の予約ビットと版差は未解決。

### 2026-12-28 SDDL の往復

`tests/runtime-values` の `sdstring` で、手元 Linux x86-64 の両 PE は `bytes=100 text=40 canonical=1`。private では空と NULL の DACL、監査と整合性、個別 SID、16 進マスクの往復、不正入力 11 種の拒否を検証した。Linux ARM64 用は手元で静的ビルド・監査まで。日本語版 Windows 11 は未検証。[直前の記述子試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52349318727)ではホストされた Linux 2 種の各 PE で `acl=2,52 flags=4102 relative=100 absolute=40`。

### 2026-12-28 ネットワーク管理用バッファとゲスト内の所属

手元 Linux x86-64 の `tests/runtime-values` で `netlocal` は両 PE が `preserved=64 sum=7392`。Windows 照合では専用バッファの操作だけを実行する。private でトークンとの SID 照合、ローカルとグローバルの区別、メンバーの逆引き、容量不足、無効な名前、外部ホスト、別種の領域や二重解放の拒否を確認。手元の ARM64 ホスト向けは静的ビルドと監査まで。日本語版 Windows 11 は未検証。

[dbf7441f の Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52349318727/job/161912557131)で `sdcheck` は `acl=2,52 flags=4102 relative=100 absolute=40`、`tokenview` は `user=valid type=1 world=1 privilege=23`。双方とも手元の自作 PE と一致。

[00d8be02 の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52351626220) は記録を 28 件に増やした後に `tests/long-names` 側に残った 27 件の条件で停止。手元で両 PE の 135 記録と 48 境界の両方式、28 件の試料と上限超過の拒否を再試験して合格。[1638b5c8 の Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52350802402/job/161917651675) では `trustee` が `count=2 modes=3,1`。同じジョブの `qdeofbatch` は [ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile) が末尾で直接 38 を返し、[完了ポート](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatusex) は 258 で失敗。補助 Server x64 の NTFS でこの 96 語すべてが一致した場合に限り、新規ファイルで 1 回再試験する。再試験では元の非同期結果との完全一致を必須とし、対象 Windows の判定は変更しない。PowerShell 実行は CI で要確認。

### 2026-12-28 権利とサービスと 16 ビット DEC

手元 Linux x86-64 で x64 版 `policyview` の `DEC word ptr [rdx]` を `tests/arena.c` に縮小して停止を再現。同じ PE のまま修正後は両 ISA で `mapped=5,6,1313,259`。隣接バイト、上位ビット、CF、OF、AF、PF、SF、ZF、両 LOCK 接頭辞順と書込拒否時の不変性を検証。`tests/child.c` はトークンとポリシーの混同、別プロセスからの解放、権限違反、範囲外を拒否。

`tests/runtime-values` は両 ISA の制御 PE とサービス PE の計 4 通りで、開始前・停止中の変更拒否、途中に未知の権利を含めた場合の不変性、実行中の追加・照会・削除を確認。Windows 比較側はステータス値の変換に限定。ARM64 ホスト用は手元でビルドと静的監査のみ。日本語版 Windows 11、実機は未検証。

### 2026-12-28 列挙と送信の待機

手元の Linux x86-64。`tests/runtime-values` 内の `popupview` は両ゲストで `enum=3 timeout-calls=3 zero=0`。`popupwire` は 2 種の PE の全組合せと受信側の順序を変えた 8 通り。応答のない相手を 20 ms で打ち切り、同じ相手へ再度送って上位 32 ビットを含む結果とゼロの結果を個別に確認。修正前は送信者が先の場合だけ続く呼び出しが失敗した。後のプロセスの期限処理で起きた送信者が待受一覧から抜けたため、一覧の作成を最後に移した。`tests/mailbox.c` では期限直前と期限到達時、処理開始後の遅い返信、再送の混同、二重応答、不正な長さも直接検査。

`905cd12b` は [Linux CI の両 ISA](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52354042237) と補助 Windows Server 2025 x64 の比較ジョブが通過。バッファの再確保は `netlocal` で `preserved=64 sum=7392`。これは上の新規ウィンドウ試験を含まない。物理ホストと目標ビルドでの結果は未検証。

### 2026-12-28 サービス照会と文字数の比較試験

Linux x86-64 の `tests/runtime-values` で `serviceid` の x64 / ARM64 ともに `log=1231231 miss=2147500037 directory=absent`。176 番指定のインポート、名前との一致、照会成功・失敗・未提供の順で参照数を検証した。`tests/systems.c` では公開番号と実装内部の名前専用スロットを区別し、未知番号と欠番を拒否する。`assocslot` で公開番号に一致する 2 関数は現在 0 件。

[補助 Windows Server 2025 の結果](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52354042237/job/161928775452) で `sdstring` は 39 文字の同じ出力に対し長さを 41 と報告し、手元の 40 と相違。[文字列変換 API](https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertsecuritydescriptortostringsecuritydescriptorw) の返す文字数と終端位置の関係を調べるため、`sdlength` を 10 ケース追加。現状は両ゲストで `4,5/4,5/8,9/2,3/3,4/14,15/31,32/39,40/19,20/15,16`。この差は保留。ARM64 ホストはクロスビルド・静的監査のみ。最新の日本語版で未検証。

### 2026-12-28 NetAPI の端末名と参加状態

手元の Linux x86-64 で `tests/runtime-values` を実行。`netstation` の AMD64、ARM64 で `join=0 workstation=0`。非公開の試験モードでは端末名の一致、レベル 101、102 の権限、他ホスト指定、DC 非存在、フラグの競合、異常名、NULL ポインターを確認。Windows 参照用の通常モードはローカル照会の成否のみを出力し、実機名やワークグループ名を記録しない。Linux ARM64 は手元でクロスビルドと監査。日本語版の比較は未検証。

[fcf8e7f6 の Linux 2 ジョブと Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52355455750) で `policyview` は `mapped=5,6,1313,259`。Windows は状態コードだけを比較。実アカウントやポリシーを変更しない。

### 2026-12-28 ディスク共有と実機差の切り分け

手元 Linux x86-64 で `tests/runtime-values` を実行。x64 / ARM64 の `shareview` と `shareedit` の全 4 組で、サービス起動前・停止中と一般利用者の管理拒否、実行中の追加・コメント変更・削除、UNC からの作成とローカルパスでの共有違反・再読込、同名ディレクトリの差し替え拒否が通過。`tests/child.c` は直接送信した不正な要求も拒否。外部共有や顧客隔離の合格結果には含めない。手元の ARM64 はビルド・監査のみ。

[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52358016137/job/161942420720) と [Windows 11 25H2 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52358016137/job/161942421299) は `4f9ebccd` の `sdlength` で終了値 3。長さの返却値が終端を含むと仮定した検査を変更し、文字列の終端を上限付きで独立に測る。以下はその失敗より前に得た個別の結果。

* `popupview` はどちらも `enum=3 timeout-calls=3 zero=0`。`serviceid` で 3 番と ADsGetObject の一致を確認した。サービスプロバイダーの照会が E_NOINTERFACE を返す場合は両者で 0x80004001。公開文書の E_FAIL と異なり、観測した E_NOTIMPL をこの分岐だけに適用した。
* [SLIST](https://learn.microsoft.com/en-us/windows/win32/sync/interlocked-singly-linked-lists) の公開操作に伴い、`syswide` で実際に観測した深さ以外の部分は 1 回の追加ごとに x64 では 0x20000 増加、ARM64 では 0 のまま。ホストに依存させず、手元で同じ PE の先頭 64 ビットが一致した。内部表現は公開保証とみなさない。
* [別の補助 Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52357363603/job/161940197022) は `qdeofbatch` で再試行も即時 EOF。どちらも `immediate.txt` と全フィールド一致を確認。[完了ポートと同期エラー](https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports) に従い、補助 x64 Server の NTFS でこの完全一致が 2 回続いた場合は、キュー経由の分岐を未検証と明示する。Linux の固定期待値、対象 Windows、他の結果は従来通り。

`4f9ebccd` の Linux CI は両 ISA で成功。日本語版 Windows 11 26H2 での比較は未検証。

### 2026-12-28 パス検査の単体ビルド

[51a50ea6 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52361277686) で `tests/aliases.c` は両 Linux とも `local_unc` の宣言不足でコンパイル停止。ブローカー全体を取り込まずに使えるよう、自作のパス判定だけを共通ヘッダーへ移した。手元で x86-64 は自作単体試験を実行して通過、AArch64 は同じファイルのクロス構文検査を通過。

### 2026-12-28 セッション内利用者と主スレッドの復帰

作業環境 Linux x86-64、外部通信を許さない解釈実行。`tests/runtime-values` の `usercall` と `useredit` は制御側とサービス側をそれぞれ x64 / ARM64 とした 4 組で通った。開始前・停止時の変更拒否、日本語名、改名後の SID 一致、削除後の旧 SID 失効、同名での再作成を検査した。Windows の実アカウントに対する書き込み試験は行わない。

`entryback` は変更前に両 ISA でアドレス 0、終了 255。修正後は単独で 73、`--args private` は残ったスレッドが `worker` を出力し 61 で終了した。`tests/handlers`、`tests/negative`、単体試験、TLS・同期・巻き戻しなどの既存 PE も確認。Linux ARM64 は手元ではクロスビルドと静的検査のみ。Windows 11 26H2 日本語実機は未検証。

### 2026-12-28 グループ名と所属の一括変更

手元の Linux x86-64 で `tests/runtime-values` の `groupcall` / `groupedit` を解釈実行。最初の 4 組ともサービス側 12、制御側 76 で停止。`Domain Users` をパスと同じ規則で検査していた。`tests/child.c` に空白と予約名の最小例を追加し、名簿の処理だけを修正した。

同じ PE で 4 組とも通過。制御側で作成、改名、コメント、SID と名前での所属変更、分割列挙、重複・欠落を含む一括要求の無変更、削除後の同名再作成を確認。単体試験で権限外の要求、古い更新番号、範囲外のビット、空き枠、グループ自身を拒否。Linux ARM64 は手元ではクロスビルドと静的検査のみ。参照 Windows の利用者やグループは変更していない。

[7de4c0ea の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52363522733) は両 ISA で `tests/vectored.c` の例外 3 による終了を報告した。変更された初期フレームの戻り先を単体試験だけが 0 のまま合成していた。手元で終了値 3 を再現し、試験で `THREAD_RETURN` を使用した。両 ABI で正しいフレームは最外、戻り先 0 または SP が 16 バイトずれたフレームは不正になることを検査し、終了 0 を確認。実行時の受理条件は変更していない。

### 2026-12-28 SDDL、SHLWAPI、ローカル共有の補助比較

[51a50ea6 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52361277686/job/161953587124) と [fceda8f8 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52362298300/job/161957078918) で `sdlength` は `4,4/4,4/8,8/2,2/3,3/14,15/31,33/39,41/19,19/2,2`。`assocslot` は `wide=591 ansi=588`。変更後は作業環境 Linux x86-64 の x64 / ARM64 で同じ値を確認し、`sdstring` の報告サイズも 41 に一致した。`sdlabels` は 10 例の表示長、報告サイズ、ACE の種類を記録する。対象版 Windows 11 26H2 での一般性は未検証。

[fceda8f8 の Linux 両 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52362298300) では共有を使う 4 組がそれぞれ通過。`7060d3f3` で手元の `tools/unit` 全件も再度成功。物理ホストでの計測とは区別する。

### 2026-12-28 クラス名の試験と初期スレッドの補助比較

手元の Linux x86-64、`tests/runtime-values`。`classid` の x64 / ARM64 で GUID の入出力、38 と 39 文字の境界、NULL、Shell.Application の解決を確認。`--args private` で利用者定義の登録、繰り返し照会、破損値とサブキー指定の拒否を検査した。参照 Windows では登録を書き換えない。手元の Linux ARM64 はクロスビルドと静的検査のみ。

[7de4c0ea の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52363522733/job/161961296494) の `entryback` は単独 73、残ったスレッドは `worker` を出力して 61 で終了した。Windows 11 26H2 日本語の検証は別途必要。

### 2026-12-28 COM のクラスオブジェクト

手元の Linux x86-64 で `tests/runtime-values` の `factory` は x64 と ARM64 の両方で `register=0 made=1 denied=1 refs=1`。登録元の IUnknown と IClassFactory の先頭アドレスが異なる場合、取得、生成、非対応 IID の拒否、取り消し、取り消し後の未登録エラーを確認した。`--args private` で重複登録、集約拒否、解除番号の不一致、COM の入れ子の終了、プロセス外要求の拒否も試した。`tests/associations` はクラス照会の変更後も両 ISA で文書の再読込まで通過。既存の `tests/native-entrypoints` は作業環境で `7de4c0ea` 相当の初期スレッド復帰修正後に全件終了 0。実機 Windows 11 26H2 日本語は未検証。

### 2026-12-28 シェルの仮想関数表と貼り付けの比較

作業環境 Linux x86-64 で `tests/runtime-values` の `comfolder` を x64 / ARM64 で実行。IUnknown の同一性、7 引数の呼び出し、参照の解放、属性、表示名、大小文字を無視する比較、破損 PIDL、削除済みファイル、UNC の拒否を確認。`tests/systems.c` は生成前のページ、書き込み、データページの実行とコード末尾の越境を拒否した。SHGetDesktopFolder からの取得は成功。直接の CLSID_ShellDesktop 起動は 0x80040154 で未対応。日本語版 Windows 11 26H2 は未検証。

[7060d3f3 の Linux CI 両側](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52364907254) はグループ変更と主スレッドの復帰を含めて成功。[同じ版の補助 Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52364907254/job/161965978100) で `editpaste` の 8 番目の貼り付けだけが空になった。96 ワード中 0 始まりの 43、44、45 が 0。同じ PE ハッシュの先行 3 回はすべて完全一致。手元も両ゲスト各 3 回一致。原因は未確定。結果を `deleted-only.txt` に保存し、使い捨ての補助 Windows に限ってこの全記録と一致した場合だけ既存の `editsecret` と同様に再試行する。最終的に通常の期待値への完全一致が必要。対象版の合格条件は変更していない。

### 2026-12-28 ADSI の呼び出し

作業環境 Linux x86-64 の `tests/runtime-values` で `adscall` と `adsedit` の 4 組が通過。両 PE は 3 番によるインポートを使用。`serviceid` も名前と番号の一致を確認した。9 引数の Invoke、改名後の照会、削除と同名再作成、権限外の変更、仮想端末以外への要求を試した。`tests/systems.c` は全モジュールを一覧に入れ、最後の枠の 259 文字と終端を検査した。Linux ARM64 は手元でクロスビルドと静的検査のみ。Windows の実名簿に対する実行はしていない。

[4619024b の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52365571750/job/161968253609) の `sdlabels` では監査、整合性ラベルの単独および同時指定を確認。数値の権限を含む場合に表示 39、報告 43、NULL DACL は表示 19、報告 20。現時点の出力はそれぞれ 39/41、19/19 で差が残る。

### 2026-12-28 明示的な制御移動と COM の比較

作業環境 Linux x86-64 で `tests/runtime-values` の両ゲストが `jumpback` で `calls=1 action=4294967295 clean=123 value=1 flags=2 resumed=1`、`legacyjump` で `frame=1` を出力。不正フレームを与えた自作試験は 255 で停止。`tests/handlers`、`tests/negative`、systems、vectored、frames、boundary、child、peinventory を確認。Linux AArch64 は手元ではクロスビルドと監査のみ。対象 Windows は未検証。

[自作 PE の補助 Server 2025 x64 観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52366235533/job/161970515292) に合わせ、不正 IID は CO_E_IIDSTRING、Shell.Application は既知のクラス ID とした。同じ回の `editclog` で最後の貼り付けによる挿入がなく、全 96 値中 0 始まりの 70、71、74、75 がそれぞれ 65537、65、65537、65。先行 3 回と手元の両ゲスト各 3 回は通常値と完全一致。原因未確定。使い捨てクリップボードかつ補助 Windows に限り、この全記録に一致した場合のみ最大計 3 回試す。通常の期待値との完全一致を要求し、対象 Windows の判定は変えない。

### 2026-12-28 ファイルの DACL と再起動

作業環境 Linux x86-64 で `tests/runtime-values` を実行。自作 `fileacl` の x64 / ARM64 が名前とハンドルで取得した記述子の各要素、不在時の 2 を確認。私有ボリュームの追加試験では空のリスト、NULL、拒否と許可の順序、不正なリストでの変更拒否、旧ハンドルからの読み取り、新規書き込み、削除、複製と置換の拒否を確認。補助 Windows に送るのは通常の照会試験だけ。`aclcall` と `acledit` で x64 / ARM64 の組み合わせ 4 通りを実行。別プロセスからの権限変更と旧ハンドルの書き込み、改名とコピー後の独立性、同一スコープで再起動した相手側 ISA での再照会と復旧が成功。`tests/watch.c` では仲介側で不正な要求、切れた SID、未対応 ACE を拒否し、有効な変更でのみ通知。`tests/persistence` と `tests/watch-pairs` も成功。実機と対象 Windows 11 は未検証。

[befce7e8 の Linux CI 両側](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52368566588) で WinNT のプロセス対を確認。[補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52367557404/job/161975046047) の `comfolder` は activate=0、手元は 2147746132。直接のクラス生成が課題として残る。

### 2026-12-28 シェルのクラス生成と長さの補正

[補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52367557404/job/161975046047) の `comfolder` と `sdlabels` に合わせた。作業環境 Linux x86-64 で `tests/runtime-values` の両ゲストが `attributes=0 folder=1 activate=0`、十六進マスク入り 2 ACE は表示 39 / 報告 43、NULL の DACL は表示 19 / 報告 20。`shellclass` は取得、ロック、生成を確認し、私有試験で未知の IID、集約と過剰なロック解除を拒否。`sdrights` は桁数、複数 ACE、保護付き NULL 等の 10 ケースを追加。新しい観測項目の日本語版 Windows 11 26H2 での値は未検証。

[fc5030ae の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52369620145) は両ホストで明示的な巻き戻しを含め成功。CI は物理ホストの検証と区別する。

### 2026-12-28 障害報告と優先度設定

作業環境 Linux x86-64。`tests/runtime-values` の自作 `faultmode` が x64 / ARM64 とも `process=1 thread=1 wer=0 set=0 read=0 noheap=1`。追加試験で権限不足、失効済みハンドル、未知フラグ、アップロードの拒否と設定値の維持を確認。`tests/systems.c` では待機完了後の選択、次回の通常順、設定による抑制とタイムアウトを確認。`tests/process-access` は全 4 組で成功。Windows 11 26H2 日本語版は未検証。直前の 59857fc9 で `tools/unit` の全項目が成功した。

[fc5030ae の補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52369620145/job/161982125888) の `jumpback` は終了処理 123、戻り値一致、フラグ 2 を確認。転送そのものは成功しているが、復帰後に引数の作業用 CONTEXT を照合した項目のみ resumed=0 で手元は 1。作業領域に残る PC と SP を分けて調査する。

### 2026-12-28 停止中のゲストレジスター

作業環境 Linux x86-64。`tests/runtime-values` の自作 `threadstate` は x64 / ARM64 とも `nested=2 context=1 waited=1 exit=73`。二重停止、再開、レジスターの往復、待機中の停止とイベント、終了コードを確認。私有試験では SIMD 単独の指定、範囲外スタックによる全体拒否、非対応フラグ、未整列と閉じたハンドルも検査。`tests/localwait.c` は 127 回の停止と上限超過、通知後の再開順を確認。systems、vectored も通過。Linux AArch64 は手元ではクロスビルドと監査のみ。

`unwindbuf` は [補助 Server 2025 との差](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52369620145/job/161982125888) を調べる自作 PE。巻き戻し後の作業用 CONTEXT に残った PC の関数表と SP を、転送先、外側、内側、その親の順にビットで比較する。生のアドレスは出力しない。手元の両ゲストは function=1 stack=1 result=1。対象 Windows の一致は未確認。

### 2026-12-28 コンソール制御

作業環境 Linux x86-64 で `tests/runtime-values` の `ctrlsignal` を両ゲストで実行。登録と解除、別スレッド、Ctrl+C の無視、Ctrl+Break の逆順配信、配信中に解除された関数、処理済みの打ち切り、非対応イベントとグループの拒否を確認。未処理の既定終了は Linux 終了値 58、即時終了は例外指定なしで 2、指定ありで 86。登録済みの例外ハンドラーを経ず、いずれも標準出力と標準エラーは空。これらは終了コード下位 8 ビットの観測。Windows で実行する通常試験は登録と解除に限定。console、localwait、systems、vectored、boundary、child、peinventory を確認。手元の Linux AArch64 はクロスビルドと監査のみ。

[59857fc9 の Linux 両 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52371058339) は権限変更、再起動を含め成功。[同版の補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52371058339/job/161987094005) で `fileacl` の通常試験も手元と一致。対象版 Windows 11 と実機の判定は保留。

### 2026-12-28 プロセス間タイマー

作業環境 Linux x86-64 で `waitalarm` の両ゲストが手動・自動リセット、周期、取消し、待機と変更の権限を確認。`alarmcall` と `alarmedit` のクライアントとサービスの 4 通りで同名タイマーを共有し、最終クローズ後の消滅を確認。`tests/runtime-values`、watch、child、systems、localwait、Linux AArch64 クロスビルドと監査を通過。物理 AArch64 と対象 Windows のこの変更は未検証。

[68ddcaed の補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52371923380/job/161990059889) で `sdlabels` と `sdrights` の全観測列、`comfolder` と `shellclass` が手元の x64 ゲストと一致。[079db3a1 の同環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52372560570/job/161992271743) は `faultmode` の WER 初回取得が 0x80070490、手元は 0。OS 設定による差を含め要確認。

### 2026-12-28 CRT の割当てと初期化

手元の Linux x86-64 で `tests/runtime-values`。`crtmem` の両ゲストで順序 12、重なりのある移動、拡大と縮小、スレッド別 errno 42 と 73、異常終了値 3。専用試験では初期化途中の失敗、積の桁あふれ、失敗後も読み取れる元の領域、サイズ 0 への縮小を確認。systems、localwait、child、boundary、peinventory と Linux AArch64 クロスビルドおよび監査も通過。

[d00d9f26 の補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52373223013/job/161994545903) で `threadstate` は両 Linux CI と同じ nested=2 context=1 waited=1 exit=73。`unwindbuf` は転送に成功したが、作業 CONTEXT に残る関数とスタックのビットは 8 と 8、フラグは 1048591。手元の x64 ゲストは 1 と 1、1048587。残存状態の差は要修正。[4619024b の補助 Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52365571750/job/161968253628) では `sdlabels` の 10 例と `entryback` の終了値 73 と 61 を再確認。対象版と物理ホストの成績には含めない。

### 2026-12-28 標準ストリームの所有権

Linux x86-64 作業環境から `crtlock` の両ゲストで stdout=1 stderr=2 handle=1。番号の異なるロック、別スレッドの待機、ストリームの再入と二度の解放、所有者以外の解放で診断と終了値 255、ゲストが書いた番号でハンドルを選べないことを確認。`tests/runtime-values`、systems、child、localwait、Linux AArch64 クロスビルドと監査を通過。

[21b59883 の両 Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52373963776) はコンソール制御を含め成功。[補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52373963776/job/161997115220) で ctrlsignal の登録・解除各 1 回を確認。

### 2026-12-28 CRT の書き出し

手元の Linux x86-64 で `crtwrite` の両ゲストが標準出力 XYab elements=2。仮想ファイルに向けた標準エラーで LF 変換、バイナリの NUL と LF、ロックをまたぐ別スレッドの書き込み、2048 バイトの境界を 2 回通る転送を実施。再度開いて全 4111 バイトを照合。クローズ後と読み取り専用宛てのエラー、桁あふれ、エラー解除も確認。`tests/runtime-values`、systems、child、localwait、boundary、peinventory、Linux AArch64 クロスビルドと監査を通過。実機と対象版の比較は未検証。

別に保存した 079db3a1 相当の Linux x86-64 実行ファイルで `tests/native-entrypoints` を両ゲストについて完走。従来の実行時間枠では途中だったため、外側の制限を 2400 秒に拡大。現在版で再確認する。

### 2026-12-28 可変引数

手元 Linux x86-64 の `tests/runtime-values` で両ゲストの `crtprint` が返す 59 と 31、および全出力を照合。レジスターとスタックにまたがる引数、コンパイラー生成の va_list、符号、16 進と 8 進、可変幅と精度、整数の幅、CP932 のあ、2 バイト文字を途中で切らない精度を確認。%n はどちらも標準出力 0 バイト、指定の診断と終了値 255。systems、child、localwait、boundary、peinventory、Linux AArch64 クロスビルドと監査も通過。

[02bc39c9 の両 Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52375034461) を確認。[同版の補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52375034461/job/162000767865) で待機可能タイマーの通常試験は manual=1 auto=1 period=2 rights=1 cancel=1。対象版 Windows と物理ホストによる判定は保留。

### 2026-12-28 RtlUnwindEx の深さ

[巻き戻しの試験](../tests/unwinddepth/client.c) では対象関数から直接呼ぶ場合と、余分なフレームを 1～4 段通る場合を比較する。復帰後の実レジスターの戻り値とスタック上の番兵を別に検査し、作業領域については SP、PC が目的の関数と一致すれば 1 と 2、呼び出し元と一致すれば 4 と 8、戻り値が指定と一致すれば 16 を加える。続く数は CONTEXT のフラグ。

最初の ARM64 用試験では、任意の PC への復帰時にも最適化で x20 に残った計算途中の値を参照し、番兵検査に失敗した。RtlUnwindEx に RtlCaptureContext の全レジスターが渡るわけではない。測定する関数だけ最適化を外して、以前の PC での一時値に依存しないよう変更した。手元の Linux x86-64 では 5 段階とも x64 は 19,1048587、ARM64 は 19,4194311。補助 Windows との比較後に残存状態を判定する。`tests/runtime-values` の他の項目も通過。

### 2026-12-28 Ctrl+V の一時的な差

[671bc267 の補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52375869003/job/162003605822) で `editpastekey` の 96 値中、0 始まり 20～22 が 5 104790361 262148 から 2 3107 65537 に変わった。選択の削除後に貼り付けの文字がなく、残った文字は ad。原因は未確定。[3255c1f1 で同じ PE](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52376458824/job/162005633443) は通常値、手元の 3349dacb で両ゲスト各 3 回も通常値。先行する 3 試験と同じく補助 Windows の使い捨てクリップボードに限り、この 96 値の完全一致なら別の起動で最大計 3 回確認する。最終的に通常値との完全一致を必須とし、日本語対象版の判定は変更しない。

同じ 3255c1f1 の補助 x64 で crtmem と crtlock は手元と一致。Linux 両 CI の 4 組でも番号付き CRT ロックの所有者以外からの解除を検出した。

### 2026-12-28 MSI の同時利用、再起動と拒否

手元の Linux x86-64 で `tools/host`、`tools/unit` の該当項目、`tests/isolation`、`tests/tenants`、`tests/install-tenants`、`tests/install-pair`、`tests/install-dependencies`、`tests/negative` を実行。Linux AArch64 はクロスビルドと監査。自作試験の再現は `source tools/workspace-env` の後に上記コマンドを順に実行する。試験用 PE はリポジトリ内の同一ハッシュを使用し、生成元は `tools/msitenant-probe`。自作 MSI は `tools/author-msi --tenants` が両版を用意する。

| 観測対象 | 結果 |
|---|---|
| 自作インストーラーの起動と実行 | 4 セッション、手順 337 と 599 の自作 DLL が同じサービス内で動作 |
| 同時利用 | 4 組が同じ数値のループバックポートを使用し、各自の 8 バイトだけを受信 |
| 保存と再読込 | 別 ISA の再起動で設置した 2 ファイルと固有値を検査 |
| 取り違えと隔離 | 8 組の保存先交換を拒否。通常の 8 セッション試験も 32 組拒否。Linux 権限試験 56 通り通過 |
| デスクトップ操作、実 Pod 間の隔離 | この試験の対象外 |

両ゲストの再配置を持たない 2 本の DLL が同じ基底を指定した場合は拒否を確認。2 本目の試験 DLL で再配置されたポインターを DllMain で検査するようにした。既存の --pair、--dependencies、--flow で MSI のハッシュは不変。

手元では 3349dacb の 3 MiB 超の自作 DLL の照合が仮想空間上限 31、32 MiB でエラー 8、30 MiB で成功した。任意の描画領域と検査領域の確保順で結果が逆転した。変更後は両ゲストで 30、31、32 MiB とも成功し、末尾だけを変更した場合は 5 で拒否。逆順の通常試験も 31 MiB 以下の上限で実行する。surfaces、scaled、systems、child、localwait、boundary、peinventory を確認。

[3349dacb の両 Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52377636844) では変更前も大きな DLL の試験が通っている。同版の [補助 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52377636844/job/162009667585) で crtmem、crtlock、crtwrite、crtprint の通常出力は手元と一致。[補助 Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52371058339/job/161987094130) では fileacl と comfolder が手元と一致し、jumpback は resumed=0。対象ビルドと実機試験は未検証。

### 2026-12-28 x64 例外の復帰先と貼り付けの比較

手元の Linux x86-64 で自作 x64 PE の `unwinddepth` は 28,1048591/19,1048591/28,1048591/19,1048591/28,1048591。`unwindbuf` は clean=123、value=1、flags=2、resumed=0、function=8、stack=8、result=1、cf=1048591。resumed は作業領域に復帰先の PC と SP が両方残ったかを表す。復帰後の実行と戻り値は別に検査し、全 5 段で一致した。両ゲストの runtime-values、handlers、negative と systems、vectored、frames、boundary、child、peinventory、Linux AArch64 のクロスビルドと監査を実施。

[0f7a48f1 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52378887028/job/162013955600) は例外試験の後、別試験 editcread が不一致で失敗。全 96 値のうち 0 始まりの 12、19～21、38～40、51～53 が異なり、読み取り専用欄の選択をコピーしても次の貼り付けに以前の b が残った。原因未確定。[3349dacb](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52377636844/job/162009667585) と [02bc39c9](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52375034461/job/162000767865) の同じ PE、手元の両ゲスト各 3 回は通常値。補助 Windows の使い捨てクリップボードで、この記録と全項目が同じ場合だけ起動を最大計 3 回繰り返す。最終的に通常値との完全一致を要求。対象版の比較基準に変更なし。

### 2026-12-28 仮想ボリューム上の PE 読み取り

手元の Linux x86-64。`tools/filelink-probe` の自作 PE は x64 565477a91d6a6a75738e29ab4c543e4ff1d5847a6e10af72b9778752f8b09c2e、ARM64 9a57a1a174f674927c2342e2c447695c916f72122589748cfc65d31a678141df。`tests/install-dependencies` と `tests/install-dependencies --start` で設置した job.exe を両ゲストで読み直す。x64 用 4096 バイト、ARM64 用 4608 バイト。各 11 件の参照に対応名があり、属性だけを許したハンドルは 5。前後のボリューム SHA-256 一致。`tests/installer-cabinet` のテキストは 193。`tests/installer-linkage` と `tests/runtime-values`、peinventory、systems、child、boundary、frames、Linux AArch64 のクロスビルドと監査を実施。対象 Windows の試験は行っていない。

### 2026-12-28 スレッドの優先度

自作 threadrank は x64 f8b1a4c96594f2b6bb6faf3a07c35acc252ea5c7c03d94d5fff6042877da12a2、ARM64 1d5715c8c7ce41d14fe2bd1daa3b2ea8dbfdab1fb13b73bc748ceebae5b8b6ed。手元の Linux x86-64 で両ゲストの `tests/runtime-values` は levels=127 entered=1 exit=73。休止中の 7 段階、親子の分離、復帰した子の自己変更と不正ハンドルを確認。private では未対応の値、バックグラウンドモード、低優先度の子への実行権譲渡も確認し、追加で各 3 回再実行。tls、parallel、threads、locks、sync、lifetime、両 ISA の threads 同時実行、fiber-values、systems、localwait、frames、child、boundary、peinventory が通過。手元の Linux AArch64 はクロスビルドと監査のみ。対象の日本語 Windows 11 は未検証。

### 2026-12-28 40 MiB の配列と 32 MiB の DLL データ

Linux x86-64 作業環境。自作 zeroimage の x64 は 567b2ea916507e0fe56fcbf46e812497f323e6e40d5aa03ef4092c0903d0133a、ARM64 は a43050e820b0d01a17eb36fdd2806fd3103c2f7d7d12029ee2e87e976aeb2135。CLI 全体の実測例は次の通り。同時に他の試験も動いている。物理ホストやデスクトップの性能には換算しない。

|PE|実行方式|stdout|終了|経過 ns|ピーク RSS KiB|CPU µs|
|---|---|---|---:|---:|---:|---:|
|AMD64|自作インタープリター|bytes=41943040 sum=30|0|24634716|11000|30000|
|ARM64|自作インタープリター|bytes=41943040 sum=30|0|19355676|9280|30000|

```bash
source tools/workspace-env
tools/host
tools/unit
tests/runtime-values
tests/negative
tests/installer-linkage
tests/install-pair
for cpu in x86_64 aarch64; do
    build/measure build/inchiki "tests/zeroimage/$cpu.exe" </dev/null
done
```

両版で内部と後続領域へのポインターを再配置し、書き込みと読取専用ページを VirtualQuery で区別。全域に書く private 試験は両方とも sparse image storage quota、255。壊れた PE を各 6 ケース追加。systems で 64 KiB 境界の 4 バイトを保存・復元し、新たな確保を 3 回解放して非連続の読み取りを拒否した。

msipair の Verify.dll を強化し、従来の 3 MiB を超える実データに加えて 32 MiB の配列を置いた。両 ISA ともファイル長 3280384、仮想長 36851712 バイト。各 2 順で同一セッションの 2 回目の DLL に前の変更が残らず、別 ISA から読み戻せた。1 バイトの改変は拒否。追加で 30、31、32 MiB の上限で各 2 版とも導入成功。handlers、delay-imports、certtable-layout、install-dll、install-tenants、7 単体試験、Linux AArch64 のクロスビルドと監査を実施。対象 Windows 日本語版は未検証。

最初の全体ビルドでは bytes.h を使わない CPU 単体の構成で memset が未宣言だった。新規ブロックのゼロ初期化を直接の書き込みに直し、`tools/unit` の全項目、両ゲストで zeroimage と拡張した install-pair、Linux AArch64 クロスビルドの監査を再確認した。

2026-12-28。[Windows 11 ARM64 25H2 での比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52378887028/job/162013954827) を反映。unwinddepth の深さ 0〜4 の出力は ARM64 が `28,541065223/19,541065223/28,541065223/19,541065223/28,541065223`、[Windows x64 補助参照](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52384205195/job/162032168922) が `28,1048591/19,1048591/28,1048591/19,1048591/28,1048591`。ARM64 の unwindbuf も `resumed=0 function=8 stack=8 result=1 cf=541065223`。いずれも再開したコードが受け取る実際の戻り値とローカル変数を検査。Linux x86-64 で `source tools/workspace-env && tools/host && tests/runtime-values && tests/handlers` を両 PE で実施。Linux AArch64 はこの変更をクロスビルド。対象 26H2 日本語実機は未検証。

2026-12-28。Linux x86-64 で `source tools/workspace-env && tools/host && tools/unit && tests/isolation`。boundary の追加試験で、空文字を含む模擬スタックと実際の 2 変数の初期スタックを使い、値とポインターの消去、終端、引数、補助ベクトルを検査。tests/tenants、tests/install-tenants の同時 8 セッションと MSI の 4 セッションで別の保存先を使う 32 件と 8 件を拒否。両 PE の tests/runtime-values、tests/rdp-check、tests/rdp-link も通過。RDP はローカルの試験クライアントを使用。AArch64 はクロスビルドと ELF 監査。実顧客間の隔離と標準クライアントでの接続は未検証。

2026-12-28。Linux x86-64 で `source tools/workspace-env && tools/host && tests/installer-linkage && tests/install-dependencies && tests/install-dependencies --start`。両 ISA の自作 DLL 2 種と保存済みサービスに対して両 ISA の loadmeta で照合。Verify.dll の 36851712 バイトのうち 33488896 バイトを省き、残る 3362816 バイトを確認。壊れたインポートは 193。検査後も保存先のハッシュは一致。peinventory の単体試験で PE32、PE32+、欠落、順序差、重なり、読取専用領域と実行領域を確認。AArch64 はクロスビルド。私設 API のため Windows 用の比較試験には含めない。

2026-12-28。自作 msiimport の KERNEL32 と MSI の記述子を IAT の配置を保ったまま入れ替えた最小例。変更前は 255。Linux x86-64 で `source tools/workspace-env && tools/host && tests/installer-linkage` により両 PE で元と同じ `record=4109,2,26085,26412`、終了値 0。記述子複製、非整列、範囲外、未使用スロット、ILT 不一致、実行領域への IAT 配置の 6 種を各版で 255、stdout 空で拒否。tests/install-dependencies は通常と --start の両方、tests/runtime-values、tests/negative、tests/handlers、tests/delay-imports、tests/install-pair、tests/install-dll、tests/certtable-layout を実施。Linux AArch64 はクロスビルドと監査。

2026-12-28。`source tools/workspace-env && tools/host && tests/runtime-values && tests/negative`。Linux x86-64 の変更前は両 PE で未対応ディレクトリ 6、終了値 255。変更後は自作 debugdir がゲスト内で VirtualQuery による保護属性、ファイル名と長さを検査し `records=1 bytes=36 age=1` で終了値 0。作業コピーで表を移して 4 件にした例も実行し、不正な配置や未対応の型を含む各 23 ケースを拒否。AArch64 はホスト用 ELF をクロスビルドし監査。参照用の Windows に渡すのは元の PE のみ。

2026-12-28。自作 msiimport でディレクトリの長さだけを変えると従来は 255。Linux x86-64 で `source tools/workspace-env && tools/host && tests/installer-linkage`。両 PE で 373、376、377、168 バイトの 4 通りを実行し `record=4109,2,26085,26412`、終了値 0。終端、パディング、参照の途中、未参照、上限、領域の重なりなどを変えた 9 件を各版で拒否。tests/runtime-values、tests/negative、tests/handlers、tests/delay-imports、tests/certtable-layout、tests/install-dll、tests/install-pair、peinventory、systems、frames、child、boundary と Linux AArch64 クロスビルド・監査を実施。

2026-12-28。Linux x86-64 で `source tools/workspace-env && tools/host && tests/installer-linkage && tests/install-dependencies && tests/install-dependencies --start`。自作 DLL 2 種の名前付き関数は 3 と 2、保存したサービスは 0。AMD64 と ARM64 の読取側で一致し、破損時は 193。peinventory で PE32 と PE32+ のオフセット、未要求時の従来動作、サイズと件数の越境、デバッグ種別の上限を検査。Linux AArch64 はクロスビルドと監査。

2026-12-28。Linux x86-64 の変更前は 72 関数の自作 IBMany.dll が両 ISA で invalid export table、終了値 255。変更後は名前と番号から各関数を検索して結果を照合し、解放後に逆順で再度実行。4 モジュールまでの作業コピーで合計 72、216、256 枠が成功。257 と 288、単独で 257 の不正申告を拒否。6 通りの DLL 順、TLS と巻き戻し、tests/installer-linkage、tests/install-pair、単体 5 件、AArch64 ホストのクロスビルドと監査も実施。

```bash
source tools/workspace-env
tools/host
tools/unit
tests/runtime-libs
for cpu in x86_64 aarch64; do
    d="tests/exportpool/$cpu"
    build/measure build/inchiki --dynamic "$d/client.exe" "$d/IBMany.dll" </dev/null
done
```

Linux x86-64 で他の試験も並行中の単発の CLI 実測。自作インタープリターと DLL 1 本を使用。デスクトップや Tailscale 全体の値には換算しない。

|PE|stdout|終了|経過 ns|ピーク RSS KiB|CPU µs|
|---|---|---:|---:|---:|---:|
|AMD64|exports=72 total=11520|0|81733175|11400|10000|
|ARM64|exports=72 total=11520|0|53995439|10964|10000|

2026-12-28。`source tools/workspace-env && tools/host && tests/runtime-values && tests/negative`。Linux x86-64 上で gscookie と gsunused の各 2 PE は従来ディレクトリ 10 で停止。変更後にそれぞれ `size=320 flags=0 initialized=1` と `size=320 flags=2048 initialized=0` をゲスト内から確認。配置、宣言の矛盾、未対応フラグや設定、クッキーの格納位置を変えた 18 件と 15 件を各版で拒否。AArch64 向けの Linux ホストをクロスビルド・監査。Windows 用は初期化の有無を記録し、比較未了の段階ではこの 1 項目の一致を合格に含めない。

2026-12-28。`source tools/workspace-env && tools/host && tools/unit && tests/runtime-values && tests/negative`。手元の Linux x86-64 で保護付き自作 cfguard は従来 255。変更後は両 ISA とも `indirect=2 args=8 sum=324`、終了値 0。コンパイラーの生成した検査呼び出しを通してレジスターとスタックの 8 引数を検証。許可先の末尾だけ削除した試験と、表の配置や検査スロットなど各 17 ケースを拒否。作業コピーで 5 バイト形式、GuardFlags 0x10017500、アドレスを使用する IAT 2 件、対応する再配置を構築。通常実行と、個別抑止など 15 ケースの拒否を検査。systems の単体試験で両 ABI のレジスター保持、戻り位置、サービスの途中のアドレスの拒否を確認。Linux AArch64 はクロスビルド・監査。Windows 比較には正常な計装済み原本だけを使用する。

2026-12-28。手元の Linux x86-64。70e4d671 の `tests/kanban-ui installed` はこの環境のシェルのスタック上限 8192 KiB で 2 回、逆配置のスナップショット確保時に ENOMEM。試験の終了値は 141。2048 KiB に絞った再試験は通過した。変更後は `source tools/workspace-env && tools/host && tools/unit && tests/kanban-ui installed && tests/folio-ui tray-installed` の条件でシェルは 8192 KiB のまま。両配置で 4 窓の共有作業、再接続、再オープン、編集、2 回目の再起動、および 2 DLL のトレイ操作を確認。逆配置で 1 MiB のボリュームを扱う仲介プロセスの観測例は VmSize 25,764 KiB、VmRSS 20,008 KiB、スタック上限 2 MiB、仮想アドレス空間上限 32 MiB、Seccomp 2。瞬時値でありピークや顧客間隔離の合格には使わない。AArch64 ホスト用はクロスビルドと監査。

`build/compose` は両サイズの元の全画素ハッシュと、幅 1〜1024 の前後の番兵を検査。`for mode in f r; do build/measure build/compose "$mode" | sha256sum; done` で 512 回分の送信内容が変更前と全 3 回一致した。並行試験中の CPU 時間中央値は全画面 f が 350 → 370 ms、行更新 r が 100 → 140 ms。単純な 1 画素ずつの展開では f が 670 ms だった。負荷変動が大きく、メモリ削減と引き換えの CPU コストは引き続き計測する。

2026-12-28。`source tools/workspace-env && tools/host && tools/unit && tests/runtime-values && tests/negative`。Linux x86-64 で自作 [manyframes](../tests/manyframes) の両 PE が従来は表の長さで 255。変更後は `rows=24576 calls=5 gaps=5 walks=5`、終了値 0。各 ISA の先頭、4095、4096、12288、24575 番を実際に呼び、関数の前後の探索と NOP 位置からのスタック復元、戻り位置を検査した。

|ゲスト PE|SHA-256|経過 ms|最大 RSS KiB|
|---|---|---:|---:|
|AMD64|708b6dfdb34ff6024cc51f77b6d7c4fc4c9c7f2ccfe1254b1ab9e5293dad7ce3|30.966222|10488|
|ARM64|33e6e442132fabfc144c1333f9fdb697f8a46e458ed82728b2fa90ec6df84615|27.082352|10956|

`for arch in x86_64 aarch64; do build/measure build/inchiki tests/manyframes/$arch.exe </dev/null; done`。各 1 回の実測。双方とも自作インタープリター。表の最終行の範囲と情報を別々に破損、32768 件ちょうどでの空レコード検査、32769 件の事前拒否を確認。x64 では共有の巻き戻し情報の繰り返しによる処理量超過も拒否。Linux AArch64 用のクロスビルド・監査を実施。実 Windows 比較は別集計。

2026-12-28。Linux x86-64。`source tools/workspace-env && tools/host && tests/runtime-values && tests/negative`。gspreset は従来両 ISA でロード失敗、変更後は双方 `changed=1 checks=2`、終了値 0。Clang が挿入したスタック検査が関数 2 回の復帰で呼ばれた。別の初期値を使った gsother は 255 で明示的に拒否。Linux AArch64 用クロスビルドと監査を実施。自作 PE の Windows 比較では初期値が置換されたかを記録する。

2026-12-28。手元の Linux x86-64。`source tools/workspace-env && tools/host && tests/install-sequence && tests/install-dll && tests/install-pair && tests/install-dependencies && tests/install-dependencies --start`。自作の各 ISA の MSI で実行許可がない場合、2 本目だけ承認がない場合、エントリー欠落、テンプレートの機種不一致の診断を区別。最後のケースは DLL の呼び出しよりも前に 1633 で終了した。拒否時は保存先の不変、正常時は DLL のゲスト呼び出し、別 ISA からの再読込、サービスの起動を検査。Linux AArch64 向けはクロスビルド、監査。

2026-12-28。e4872d49 の [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52392375351/job/162059906657) と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52392375351/job/162059906761) の比較は共に exportpool の 14 で失敗した。72 名前と序数の最初の呼び出しは通過後、存在しない 73 番の戻り値と最終エラーを合わせた検査で停止。gscookie のゼロ初期値も両 Windows で initialized=0 という差を確認した。

[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) の再試験では元の DLL と client.exe をそのまま残す。追加の report.exe は同じ DLL を 2 回ロードし、存在しない名前、73、65535 の順で NULL を検査し、毎回直後の最終エラーを出力。Windows 比較では従来の 14 と独立に、往復で全 144 回の実呼び出し、計 11520 とエラー値の再現性を検査する。`tests/runtime-libs` で変更前の自作ランタイムは両ゲストに対し `miss=127,127,127/127,127,127 exports=72 total=11520`。

2026-12-28。Linux x86-64 で両 CPU 向け `tools/host` を同時に起動した際、共通フォント配置時に一方が File exists で失敗した。各ビルドで workspace の `build/.host.XXXXXXXX` に生成し、同じファイルシステムで完成したファイルごとに置き換えるようにした。ビルド全体を 1 つの不可分な切り替えとしては扱わない。実行中のファイルを再利用して書き込まない。

`source tools/workspace-env; tools/host aarch64 & pid=$!; tools/host x86_64 && wait "$pid" && tools/audit build/{inchiki,seat}-{x86_64,aarch64}`。両方が 0、同じソースの直列ビルドと 4 ELF がバイト一致。フォント、ライセンスと、ホストと同じ ISA だけに作成するリンクも確認した。ARM64 のバイナリ自体はここでは実行していない。

### 大きい EXE と後方の関数

2026-12-28。`tools/host` と `tools/unit` の後に `tests/large-image`。単独は `tools/large-exe tests/largeimage/x86_64.exe` と `tools/large-exe tests/largeimage/aarch64.exe`。各 17960960 バイト、ゼロ領域 32 MiB、初期化済みの大きなセクションを越えた関数を間接呼び出し。共通の標準出力は `dense=17956864 zero=33554432 call=82`、終了 0。下記は開発中の最適化ビルド、Linux x86-64 上で個別に各 1 回の測定。計測器は事前検査を含めず起動から終了までを測る。

|ゲスト|SHA-256|方式|経過 ns|最大 RSS KiB|CPU µs|
|---|---|---|---:|---:|---:|
|AMD64|18d27d22d73ea1dcdd12b8fb3bada77a58f2d14c9cf969b4ee114c8241ac17e3|インタープリター|56368508|25956|30000|
|ARM64|5be7e5657770946166fd6bd6e3c0b2f8a134eb23914356855294db7005babb69|インタープリター|99299707|27432|20000|

通常枠、DLL 枠、20 MiB 超、重複オプション、リソースの過大申告、末尾の実行保護、書き込み可能な実行領域、高い位置の境界違反をそれぞれ検査。Linux AArch64 はこの時点でクロスビルドと静的検査のみ。Windows 参照も未検証。

### ゲストが用意したスタック検査用データ

2026-12-28。[8d4ff987 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52397056303/job/162075776793) では `gscookie` のゼロは 0 のまま、`gspreset` の既定値だけ changed=1、`gsother` の別の初期値は changed=0。いずれも終了 0。後二者の検査回数は 2。[e6c55ed8](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52396463133/job/162073779519) でも同じ結果。各ジョブの後段に別の比較失敗あり。Linux x86-64 で `tests/runtime-values` を修正後の両ゲストに実施し、同じ三つの結果を確認した。`tests/negative` では後二者のポインター破損時はローダーが停止し、値をゼロにした場合は PE 自身が最初の検査で 34 を返す。

[e6c55ed8 の補助環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52396463133/job/162073779519) では `editpaste` の最初の貼り付けで削除だけが起きた。96 値の添字 1、2、3 が 3、93593、196611 から 0、0、0 に変わった。クリップボードを破棄可能と指定した Server x64 の補助試験だけで、この記録全体と完全一致した場合に既存の再試行を適用する。上限は計 3 回で、合格には元の 96 値すべてが必要。対象の日本語版 Windows と Linux の判定は変更しない。

### 関数名と範囲外番号

[626f5835 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52397741959/job/162078107155) で Server 2025 x64 は `miss=127,182,182/127,182,182 exports=72 total=11520`、終了 0。元の `client.exe` は範囲外の 73 番に 127 を期待する検査で終了 14。これを保管し、`tests/runtime-libs` で両方の観測を厳密に比較する。Linux x86-64 で両 ISA の PE が同一の結果。72、216、256 枠は再読み込みにも成功、257、288 枠は拒否した。`tests/runtime-values` の `ordstatus` はこの時点で両 ISA とも組み込み 3 DLL で 127、127、127。

### 大きい主実行ファイルの両ホスト比較と拡張

2026-12-28。[f5d9fa9c の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52399639115/job/162084507562) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52399639115/job/162084507925) で `tests/large-image` を実行。先の largeimage と同じ 2 本、各列同一 SHA-256、インタープリター、全件 `dense=17956864 zero=33554432 call=82`、終了 0。数値はランナー内の観測で、専用ベアメタルを確認したものではない。

|Linux ランナー|ゲスト|経過 ns|最大 RSS KiB|CPU µs|
|---|---|---:|---:|---:|
|x86-64|AMD64|12195282|19008|12259|
|x86-64|ARM64|11977326|18968|12030|
|AArch64|AMD64|11097494|18772|11165|
|AArch64|ARM64|11453958|18756|11504|

[Server 2025 26100.34034 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52399639115/job/162084507940) でも AMD64 版の出力と終了値が一致。日本語版 Windows 11 は未検証。

`tests/serviceimage` はサービス本体に近いファイル長の自作コンソール PE。サービス登録の試験とは別。大きなセクションより後ろのコードを 2 スレッドで実行し、`dense=26738688 scratch=262144 workers=117,467`、終了 0 を確認した。開発時の Linux x86-64 で `tests/large-image` を実行した 1 回。インタープリター使用。Linux AArch64 はクロスビルド、Windows 参照は未検証。

|ゲスト|ファイル長|SHA-256|経過 ns|最大 RSS KiB|CPU µs|
|---|---:|---|---:|---:|---:|
|AMD64|26744320|2b44c2b63d11529426584f2bdb2dd8cf7691f168468af5817216ca8688a766d1|58690484|32548|40000|
|ARM64|26745344|e4d884b585ff79013243127330d388c67a0a2a40b764f9294a6ec7cf0c57889a|68641175|32440|50000|

`tools/large-exe --args private tests/serviceimage/aarch64.exe` のように実行すると、ヒープ拡張と確保、仮想ページと 4 本目のスレッドが上限を超えて失敗することも照合する。`--args quota` はシステム DLL の保管領域を使い切って終了 255。ホスト側の `tests/arena.c` は縮小した領域の末端への CPU 書き込み、隣のデータの不変性、解放後の再確保でのゼロ初期化を検査した。

### 64 KiB より大きいサービスの導入と再起動

2026-12-28、手元の Linux x86-64。`source tools/workspace-env && tools/host && tools/unit && tests/install-long`。自作サービスと自作 msiserver はそれぞれ AMD64 と ARM64 を使い、照会はサービスの反対の ISA とした。4 組とも導入時に `VDRLPSX`、終了 0。V は PE 内の離れた位置の値を照合済み、L は 2 件の実行中のサービスに別々の PID があることをゲストから確認済み。停止後の状態は 1、保存先から再起動後の状態は 4、停止と終了を観測した。サービス PE は AMD64 2232320 バイト、ARM64 2232832 バイトで、[PE](../tests/longsvc/SHA256SUMS) と [MSI](../tests/longsvc/PACKAGES.sha256) を固定した。

承認用 EXE の最終 1 バイトだけを変更した場合は導入が 1603、製品のサービスが未登録のまま、既存の発行済み領域も不変。再起動でもエラー 193、ランタイムの終了 255 で保存先の SHA-256 は不変。`tests/volumeimage.c` ではページの途中から始まる 3 部分を使い、承認後の途中と最後の変更、読み出しエラー、要求長、再送、別の所有者を試験した。従来の小さいサービスと 120 MiB の CAB の生成結果は同じハッシュを維持した。Windows でのこの MSI の実行および実際の Pod 間の分離は未検証。

### DLL の検索キーと名前なしの公開

[5ac92927 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52400978257/job/162089080721) では `ordstatus` が組み込み 3 DLL とも不存在名 127、65535 番 182、0 番 87 を記録した。反映後の Linux x86-64 で `tests/runtime-values` により AMD64 と ARM64 の両 PE の出力を確認。`tests/runtime-libs` は自作 DLL の読み直し前後で、ともに 7 番の結果 42、9 番の結果 32、番号 8 の空きは NULL、エラー 127。空きの Windows 比較は未検証。

[同じホストの f4829e69](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52402562505/job/162094455387) で AMD64 の serviceimage は `dense=26738688 scratch=262144 workers=117,467`、終了 0。このジョブは別の `lcwidth` で 5 秒を超えて停止。原因不明。先の 5ac92927 では同じ 96 項目が完了しており、時間制限や期待値を変えていない。[ARM64 Windows 11 25H2 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52396463133/job/162073779654) では gscookie、gspreset、gsother、manyframes の出力が Server x64 と一致。従来の範囲外番号の検査で後段が失敗した版。いずれも英語版の補助比較。

### 大容量のコンソール PE とサービスの比較

2026-12-28。f4829e69 の `tools/host && tools/unit && tests/large-image` のうち、`tests/serviceimage` の同一 PE を使用。自作命令解釈器、出力 `dense=26738688 scratch=262144 workers=117,467`、終了 0。Linux の実行ホストは GitHub の各 ISA のランナーで、物理機の専有は未確認。実測は CLI 1 回の経過時間、wait4 の最大 RSS と CPU 時間。

|Linux|PE|経過 ns|最大 KiB|CPU µs|
|---|---|---:|---:|---:|
|[x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52402562505/job/162094455306)|AMD64|25156490|28160|25202|
|x86-64|ARM64|23440697|28120|23490|
|[ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52402562505/job/162094455351)|AMD64|17282312|28188|17322|
|ARM64|ARM64|16788319|28172|16834|

`tests/serviceimage` の [SHA-256](../tests/serviceimage/SHA256SUMS) を列ごとに照合した。80c558e6 の小型サービス試験 `tests/install-long` も [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52404067309/job/162099575273) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52404067309/job/162099574792) の各 4 組が通過。

`source tools/workspace-env && tools/host && tools/unit && tests/install-long --large` は [別の自作 PE](../tests/fullsvc/SHA256SUMS) を使用。テストは作成済み PE から [MSI](../tests/fullsvc/PACKAGES.sha256) を生成する。別の空の作業ツリーで PE 生成を再検査する場合は `tools/longsvc-probe --large`。手元の Linux x86-64 で 26742784 バイトの AMD64 と 26743296 バイトの ARM64 をそれぞれ両 ISA の msiserver と組み合わせた。すべて導入と停止が `VDRLPSX`、反対 ISA からの再起動時照会と停止は `VDRIBoxTest-F64A19D5 state 4` の後に LF と `PSX`、いずれも終了 0。各組の計測を CI に出力する。

末尾 1 バイトだけ異なる原本は導入 1603、未登録 1060、保存済みの再起動でも 193。ウィンドウ作成要求は終了 255。拒否後に保存内容が不変であることと正しい原本での再起動を確認。`tests/deploy.c` では比較位置の飛び、重複、部分重なり、全位置の不一致、状態リセットを検査。Windows 参照環境での大容量サービスの登録は未検証。

### 保護付きの間接呼び出しを行う MSI

2026-12-28。手元の Linux x86-64 で `source tools/workspace-env && tools/host && tests/runtime-values && tests/negative && tests/install-dll && tests/install-dll --guarded`。自作 [cfdispatch](../tests/cfdispatch/SHA256SUMS) の ARM64 は修正前に `Guard CF check and dispatch`、終了 255。修正後は両 ISA とも `dispatch-slot=1 indirect=2 args=8 sum=324`、終了 0。ARM64 の実際のディスパッチ要求、スロットの重複、範囲や権限の不正は拒否した。

[msiguard の DLL](../tests/msiguard/SHA256SUMS) と [対応 MSI](../tests/msiguard/PACKAGES.sha256) で両 ISA とも `MsiInstallProduct=0`、終了 0。反対 ISA で保存内容を再読込。両方のコピーでクッキーをゼロにした試験は DLL 初期化で 1603、許可表を 7 件から 1 件にした試験は間接呼び出し時に `Guard CF target` で終了 255。両方とも保存の変更なし。公式 DLL は実行していない。

[Windows Server 2025、80c558e6](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52404067309/job/162099575469) で前回タイムアウトした lcwidth と同じ SHA-256 が成功した。1025bb73 の Windows 比較は PowerShell の文字列の閉じ忘れと末尾の重複で実行に進まず、27796a3b で修正した。

2026-12-28。[27796a3b の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52406423745/job/162107440704) で ordgap は欠番のアドレスが null、エラーが 182 だった。Linux x86-64 の `tools/host && tests/runtime-libs` は AMD64 と ARM64 の双方で `miss=127,87,182,182,0,182/127,87,182,182,0,182`、終了 0。ロードし直した後も同じ結果。[Windows 11 ARM64 25H2、f4829e69](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52402562505/job/162094454976) の ordstatus はシステム 3 DLL の不存在名 127、最大番号 182、0 番 87、serviceimage は `dense=26738688 scratch=262144 workers=117,467`、どちらも終了 0。

### 大容量サービスを両ホストで実行

2026-12-28、[49bffbf8 の x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52406995594/job/162109353402) と [同じコミットの AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52406995594/job/162109353303) の Linux ランナー。`source tools/workspace-env && tools/host && tools/unit && tests/install-long --large`。各セルで自作 msiserver を AMD64 と ARM64 に入れ替えて実行。反対 ISA のクライアントで再起動を確認した。[16 回分の SHA-256、出力、終了コード、時間、最大 RSS と CPU](msi-49bffbf8-ci.tsv) を記録した。単位は ms、各 CLI の開始からサービス停止後の終了まで。再起動行の installer_pe は最初に状態を作った msiserver の ISA を示す。

|Linux|サービス PE|導入 2 件|再起動 2 件|
|---|---|---|---|
|x86-64|AMD64|220.1 / 205.2|133.7 / 139.0|
|x86-64|ARM64|213.4 / 211.6|136.5 / 134.1|
|AArch64|AMD64|251.2 / 254.7|125.6 / 124.2|
|AArch64|ARM64|250.6 / 241.4|119.6 / 122.3|

最大 RSS は各呼び出しで 27012～27384 KiB。全プロセスの同時 RSS 合計は未測定。ARM64 はネイティブ ELF で試験し、両ランナーとも物理機の専有は未確認。

[同一コミットの Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52406995594/job/162109352912) は editcread の最後の貼り付けで選択が削除され、挿入内容が空で不一致。補助ホストの使い捨てクリップボードに限り、記録した 96 個の値に全件一致したときに既存の上限内で再試験する。合格には元の期待値との完全一致が必要。発生原因は未確定。

### CNG の分割入力試験

2026-12-28。Linux x86-64、両 ISA の `tests/cng` で一括、複製と独立した追記、再利用、空入力、古いハンドルの拒否を確認。`tools/host && tests/cng-check` でビルド後に生成する 0～32,768 バイトの 18 ケースをホストの `sha256sum` と比較。1,000,000 バイトの標準入力は IPC 上限で失敗したので、既存の制限を維持し `tools/unit` の `hashbytes` で a の 100 万回反復を 1、64、4097 バイトずつ供給した。3 通りとも一致。Linux ARM64 はこの時点でクロスビルドまで。正規 Windows での比較は通常入力だけで、拒否動作や上限は独自の試験。

### MSI のオブジェクト全体の照合

2026-12-28。`tools/host && tests/install-digest`。Linux x86-64 ホストで x64・ARM64 の自作 MSI を両 ISA の検査用 PE で読み取り、元 DLL の独立した SHA-256 と照合した。2,560 バイト、保護付き DLL と 3,280,384 バイトの DLL を確認。最終バイトだけ変えた試料のハッシュの変化と、対象外のキー、通常モードの上限による拒否も 4 通りで確認した。ビルド済み PE の再生成手順は `tools/msidigest-probe`。

### 予約された保護用スロット

2026-12-28。Linux x86-64、`tests/runtime-values` の `cfslots` で両 ISA の通常の CFG 呼び出しは `reserved=5 call=79`。5 スロットへの直接の遷移は計 10 件をすべて終了 255 と個別診断で拒否した。`tests/negative` に両 ISA 各 10 件の破損・未対応の検査を追加。部分的な XFG 表を作る際は 3 番目の VA と対応する DIR64 再配置をセットで消す。VA だけを消した場合は再配置差分が加わり、表の完全性検査の前に境界検査で止まった。生成用は `tools/cfslots-probe`。Windows 参照側には正常系だけを渡す。

[9f95d4c6 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52410792528/job/162122062714) では同一の CNG 用 x64 PE が SHA-256 の 3 値と終了 0 で一致。[同コミットの両 Linux ランナー](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52410792528) で両 ISA の比較も通過した。日本語版 Windows 11 の結果は未検証。

### IPv6 のループバック試験

2026-12-29。Linux x86-64、`tools/host && tools/unit && tests/winsock`。x64 と ARM64 の自作 PE それぞれで TCP の片方向終了、UDP の往復、28 バイトの入出力を確認。4 セッションで同一ポート、同一イベント名を使い、サーバーとクライアントの ISA 4 組それぞれを両起動順で検査した。セッションごとのタグ、別所有者の拒否、IPv4 と IPv6 の同じポートの分離、短い受信元アドレス領域でのキュー保持、番号の枯渇、外部宛先の拒否を確認した。従来の IPv4、DNS、IP Helper、WinHTTP も通過。Windows 用の生成は `tools/net6-probe`。比較ホストには単独のループバック試験だけを渡す。

2026-12-29。[27796a3b の Windows 11 ARM64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52406423745/job/162107440587) で `ordstatus` は 127、182、87 の順を 3 回、`gsother` は変更 0 と確認 2 回、`serviceimage` は `dense=26738688 scratch=262144 workers=117,467`。いずれも終了 0。同じ [サービス試験 PE](../tests/serviceimage/SHA256SUMS) を使用。英語版 25H2 26200.10251 の参照結果であり、日本語版 26H2 は未検証。

[76fb2980 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52413394609/job/162130737892) で `cfslots` は [同じ x64 PE](../tests/cfslots/SHA256SUMS) で `reserved=5 call=79`、終了 0 を確認。未実装の保護機能は実行していない。

### IPv6 の数値表現

2026-12-29。手元の Linux x86-64 で `tools/host && tools/unit && tests/winsock` のうち netloop と Winsock 一式を実行。全 256 種のゼロ欄の配置を含む 65,536 回の往復を確認。不正な区切り、桁数や IPv4 末尾を拒否した。自作の [iptext の両 PE](../tests/iptext/SHA256SUMS) は起動時に WSAStartup なしで狭い文字列と UTF-16 の変換、値とエラーを検査し、両方とも終了 0。ほかの Windows 固有の表記は要比較。

[8040a940 の Linux 両 CPU](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52415095679) で IPv6 ソケットの試験を通過。[同じコミットの Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52415095679/job/162136500399) でも同じ [net6 の x64 PE](../tests/net6/SHA256SUMS) のループバック試験が終了 0。セッション間隔離とホスト外への接続は別の項目とする。

### IPv6 の DNS レコードとキャッシュ

2026-12-29。Linux x86-64 で `tools/host && tools/unit && tests/winsock && tests/network-services && tests/system-services` の関連部分。netloop、scm、systems と各スクリプトを確認。自作 [DNS クライアント](../tests/dns/SHA256SUMS) の両 ISA と [ネットワークサービス](../guest/network/SHA256SUMS) の両 ISA の 4 組で localhost と端末名の AAAA、IP6.ARPA、A と AAAA の交互照会、ANY、循環させたリストの解放、外部通信の拒否を確認した。仲介層で A と AAAA の独立した期限切れ、型と所有名の取り違えを検査。更新した [システムサービス](../guest/system/SHA256SUMS) も 4 組で自作 MSI の導入と別 ISA での再読込を確認した。IPv6 の DNS 試験は private 指定に限定し Windows 比較環境で外部の問い合わせを発生させない。

2026-12-29。Linux x86-64 で `tools/host && tests/winsock && tests/network-services && tests/system-services`。更新した [iptext](../tests/iptext/SHA256SUMS) と [wslookup](../tests/wslookup/SHA256SUMS) は両 ISA で成功。アプリとサービスの ISA 4 組で IPv6 と IPv4 のアドレスリスト、相互の逆引き、解放、スコープ付き数値と不正入力を確認。数値として表現できる外部アドレスへの接続も 10013 で拒否した。Windows 比較の wslookup は ::1 の数値変換のみ。iptext 旧版で失敗した比較実行 082db265 と、旧版を含んだ 3e03b60b はこの修正版の合格に含めない。

2026-12-29。[9f95d4c6 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52410792528/job/162122062389) で CNG の 3 値が一致し終了 0。[3e03b60b の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52418068664/job/162146661936) で net6 は終了 0、修正前の iptext は 84。短いバッファーで返る 10022 は [同コミットの Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52418068664/job/162146662369) と一致した。比較用 Windows 11 は英語版 25H2、26200.10251。

2026-12-29。Linux x86-64 の `tests/install-dll --guarded` で [拡張した DLL](../tests/msiguard/SHA256SUMS) と [自作 MSI](../tests/msiguard/PACKAGES.sha256) を使用。両 ISA のインストールが成功し、他方の ISA の自作 PE で保存した 2 ファイルを再読込した。関数表に残したまま抑止した対象、整列不良の公開属性、XFG の有効化、検査用スロットとの重複と追加欄どうしの重複、計 10 件を追加で拒否し各回保存先のハッシュが一致した。通常の `tests/install-dll` と `tests/install-digest` も通過。

2026-12-29。Linux x86-64 の `tools/unit` 内の netloop で別所有者や未受理の接続に対する設定の拒否、保留の送信が受信容量を増やすと再開可能になることを確認。`tests/winsock` で [sockopt の両 PE](../tests/sockopt/SHA256SUMS) を試験。3 バイトのキューへの TCP の部分送信、UDP のデータグラムの破棄、その後の容量拡大と内容保持、排他 bind、解放済み番号を確認した。Windows 参照側では接続のないオプションと IPv4 のループバックでの listen の確認だけを行う。

[aaf700b4 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52418648123/job/162148648839) で iptext と wslookup の修正版 x64 PE はいずれも終了 0。短いバッファーで 10022 を検査し、狭い文字列の必要サイズちょうどでは成功した。Linux の両 CPU の同一コミットでも通過。

2026-12-29。Linux x86-64、`tests/winsock` 内の [wsabuf](../tests/wsabuf/SHA256SUMS) の両 PE で IPv4 と IPv6 の TCP、UDP、WSABUF の順序、境界の番兵、接続の終了を検査。`--args P` で長さ上限、巨大な要素長、ゼロ長のデータグラム、途中の NULL、短い送信元アドレス領域、MSG_PEEK 後の切り詰め、非ブロッキング、容量 3 の TCP 受信を確認した。手元での ARM64 ホスト向けビルドと ARM64 上の実行は別扱い。Windows 側は引数なしの試験に限定。

### IPV6_V6ONLY の参照差

2026-12-29。[7d61048d、Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52421218784/job/162157397408) と [同じ版、Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52421218784/job/162157397060) は両方とも sockopt で終了 14。TCP または UDP の IPv6 の既定値を調べる getsockopt に失敗、出力サイズ不一致、または番兵変更のいずれかを意味する。互換環境では 0。前提が異なる参照試験を成功とは扱わない。

原因を分けるため、同じ PE で引数 T0～T3（TCP）、U0～U3（UDP）を使えるようにした。末尾の 0 は生成直後、1 は値 1 を明示設定後、2 は既定のまま ::1 へ bind 後、3 は値を明示して bind 後。終了 0 は 4 バイトで値 1、85 は値 0、86 は他の値。取得時の Winsock エラーはそのまま、設定と bind の失敗はそれぞれ 100000、200000 を加算し、サイズ違いは 300000 に長さを加算する。手元の `tests/winsock` は両 PE の全 8 条件で 0。参照環境で通常の合否を引き続き検査し、先に独立した wsabuf の結果も取得する。

[5a55965d、Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52422868452/job/162162930102) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52422868452/job/162162930261) で wsabuf はともに終了 0。sockopt の T0～T3 は 0、U0～U3 はすべて 300001。共用の終了 14 は UDP の出力サイズが 1 だったためで、TCP の取得失敗とした当初の記録を訂正した。後続 3 バイトを検査するよう [PE](../tests/sockopt/SHA256SUMS) を更新。手元では変更後の両 ISA で 8 状態とも 0。

2026-12-29。Linux x86-64 の `tests/winsock` で [wsaover](../tests/wsaover/SHA256SUMS) の両 PE を確認。初回はイベント番号 16 が描画要求の番号として解釈され、両方が 255 で停止した。先にキュー用の要求を区別し、同じ PE で IPv4 と IPv6 の TCP と UDP について受信の先行発行、配列変更、完了イベント、完了ポートのキー、CancelIoEx と完了結果を検査。`--args P` は複数の保留、二重発行拒否、イベント下位ビット、切り詰め、即時完了の通知抑制、クローズによる中止と再割り当てを追加で検査。

`tests/netloop.c` は最後のプロセスだけが待機したときの進行、他の所有者による取得・登録・中止の拒否、異常な長さとモード、完了の二重受領の拒否を検査。従来は先頭 2 チャネルのみに保留がないと早期に戻っていたので全チャネルを確認するようにした。`tests/native-entrypoints` の apcqueue から fx 系までの抜粋で 648 レコードを照合した。`tests/isolation` のローカル結果は顧客間・実 Pod 間の隔離合格には含めない。

2026-12-29。Linux x86-64 の `tests/winsock` で [wsanotify](../tests/wsanotify/SHA256SUMS) 両 ISA を確認。イベント 2 個の全件・いずれかの待機、TCP 受理、TCP・UDP の FD_READ、TCP の通常の切断、通知の解除をテストした。`--args P` では容量 3 の送信先、空きの再通知、未読時の再通知と MSG_PEEK、イベントを指定しない記録取得、拒否された接続のエラー欄も確認。`tests/netloop.c` は他の所有者による操作、変更権限のないイベント、関連付けたハンドルのクローズ後に新しいイベントを作った場合の信号と参照の解放を検査した。

非同期の `wsaover`、`wsabuf`、修正した `sockopt` は [fccc2886、Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52425092604/job/162170499076) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52425092604/job/162170499080) の CI が通過。各ホストで両 PE を使用。専用のベアメタル、一般の顧客アプリや Tailscale はこの試験対象に含まない。

### IP Helper の IPv6 経路と保護

2026-12-29。Linux x86-64 上の `tests/winsock`、`tests/network-services`、`tests/system-services`。自作 [iphelper](../tests/iphelper/SHA256SUMS) を単独、および [4 サービス](../guest/network/SHA256SUMS)・[5 サービス](../guest/system/SHA256SUMS) の各構成で試験。サービスごとにクライアントとホスト PE の全 4 組で成功。バッファーが 1 バイト不足した場合の未変更、2 種のリストの連結と末尾、::1 の経路、非対応のスコープや外部宛ての拒否を検査した。`tests/scm.c` ではサイズが不正な要求と、別の番号や外部宛ての経路を返す不正な完了を検査。ARM64 ホスト用はクロスビルド。日本語版の Windows 11 26H2 実機は未検証。

先行の非同期送受信は [Windows Server 2025 x64 fccc2886](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52425092604/job/162170499049) で wsaover、wsabuf、sockopt（T0～3、U0～3 を含む）の終了値が 0。IPv6 表記と名前検索の iptext、wslookup は [Windows 11 ARM64 146e24f0](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52419144068/job/162150325886) でも終了値 0。

2026-12-29。[Windows Server 2025 x64、28108f7e](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427032249/job/162176988576) の wsanotify（9ce8e49c…）の終了値は 0、wsaover、wsabuf、sockopt も 0。[Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427032249/job/162176988649) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427032249/job/162176988514) の CI でそれぞれ両 ISA の Winsock 試験が通過。管理証明書の結果は [RDP の比較](rdp-comparison.md#windows-既定の信頼判定と管理証明書) に記載。

### x64 の追加情報を持つ保護付き DLL

2026-12-29、Linux x86-64。`tests/negative` が自作の cfguard のみを使って 5 バイトの保護表と 2 件の IAT 参照を設定し、読み取り専用位置を示す追加の DIR64 を適用した。間接呼び出し 2 回の結果は 324。不正な配置、別の制御情報への重なり、隣の未対応項目、許可を失った呼び出し先を拒否した。`tests/install-dll --guarded` は自作の MSI と照合用 DLL の片方だけを変えた場合に 5 で拒否、両方が一致した場合に x64 版で導入し、ARM64 版で 2 ファイルを再読込した。`tests/install-dll`、`tests/install-digest`、`tests/install-dependencies`、`tests/handlers`、`tests/delay-imports`、`tests/certtable-layout`、`tests/runtime-libs`、`tests/isolation` が通過した。ARM64 向けはクロスビルド。

IPv6 の経路を含む先行の iphelper は [Windows Server 2025 x64 deb293a9](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427930054/job/162179958851) で 8d1b4684… が終了値 0。[Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427930054/job/162179959253) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427930054/job/162179959215) の両 CI で 2 種類のゲスト PE を実行した。

### 登録状態とファイルの検査

2026-12-29、Linux x86-64。`tests/install-product` は自作 MSI の両版をそれぞれ他方の ISA の msiserver で導入し、両 ISA の [検査 PE](../tests/installstate/SHA256SUMS) で登録 1、導入済み 1、サービス停止 1 を確認。保存した実行ファイルとローカル MSI のハッシュがホスト側 sha256sum の結果と一致。アーカイブなしの「訪問.bin」1 バイトも照合した。別スコープ、検査中の作成、読み取り専用モード以外の API 使用を拒否。1 バイト変えたアーカイブは 23、検査 PE の終了値 39、標準出力なし。`tests/isolation` の実記述子を使う 70 構成で検査時の書き込み禁止を含めて確認。公式 [1.106.6 の保存領域](tailscale.md#保存領域から登録状態を確かめる) はファイルのみ。実行対象は自作 PE に限定。AArch64 ホストはこの時点ではクロスビルドのみ。検査専用 API は Windows 比較の対象外。

### MSI の保存、製品登録、起動と再起動

2026-12-29、Linux x86-64、両 ISA ともインタープリター。`tools/host && tools/unit && tests/install-cache`、上限は `tests/install-cache --limit`。入力は [自作サービス](../tests/longsvc/SHA256SUMS)、[自作 MSI と SHA-256](../tests/msicache/extents.txt)、[起動要求](../tests/msistart/SHA256SUMS)、[反対 ISA の msiserver](../guest/system/SHA256SUMS)。時刻とメモリは build/measure による導入時の単発実測。ほかの試験を並行実行した。各行とも標準出力 VDRLPSX、終了 0。全バイト照合後に原本を外し、保存状態の停止 1 と登録 1 を照会した。再起動後に稼働中 4 を確認した。

| 主 PE | MSI バイト数 | 経過 ns | ピーク KiB | CPU µs |
| --- | ---: | ---: | ---: | ---: |
| AMD64 | 2261504 | 421270692 | 13720 | 290000 |
| ARM64 | 2262016 | 452842890 | 15736 | 330000 |
| AMD64 | 171610112 | 13946226204 | 12776 | 1290000 |
| ARM64 | 178188288 | 6800403200 | 15372 | 1380000 |
| AMD64 | 268435456 | 9718869499 | 15596 | 1800000 |

容量不足、承認したサービスの末尾 1 バイト不一致で製品、サービス、キャッシュを公開しないことを確認。32 MiB 超のキャッシュは試験側で全体を比較。通常のゲスト用ハッシュ照会は上限を保持。前の [Linux x86-64 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52430353992/job/162187967132) はジョブ上限 12 分で中断され、[30ed5e6b の同ホスト](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52432094670/job/162193931232) は完走した。Linux ジョブの上限を 20 分に変更。ゲストと個別試験の実行上限は据え置く。

### 依存先を持つ自作サービスの登録

2026-12-29、Linux x86-64。`tests/install-requirements` で [自作パッケージ](../tests/msirequires/PACKAGES.sha256) と msiserver の各 ISA を入れ替えた 4 組が DRLPSX、終了 0。各保存先を再度開き、[両 ISA の照会 PE](../tests/svcconfig/SHA256SUMS) が説明 58 文字と MULTI_SZ 4 件の全要素、最後の空要素とバッファー境界を確認した。依存先がない場合、大小文字違いで同じ名前を繰り返した場合、未対応の展開式がある場合は設定を公開しなかった。依存先を同時に起動しない単独再開は 1075 で拒否した。`tests/scm.c` は途中の切断や変更、準備中のサービスを含む状態も試験する。AArch64 ホストはこの時点ではクロスビルドのみ。

[30ed5e6b の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52432094670/job/162193931232) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52432094670/job/162193931993) は登録、読み取り専用の状態照会と権限検査 70 件を完走。[deb293a9 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427930054/job/162179959361) は IPv6 を含む iphelper、wsanotify、wsaover、wsabuf、sockopt の比較に成功。標準 RDP の画面は未確認。

### 保存後の依存サービスの再開

2026-12-29、Linux x86-64。`tests/install-requirements` で [登録済みの自作 PE](../tests/services/)、[共有サービス](../guest/network/)、[制御側](../tests/svcconfig/) を x64・ARM64 からそれぞれ選ぶ 8 組が DRRPSX、終了 0。誤った格納先、別途渡した PE の最終バイト変更と MSI 媒体の同時指定は実行前に拒否。正常な再起動と停止 2 回の前後で保存領域の SHA-256 は一致。`tests/network-services`、`tests/system-services`、`tests/install-product`、`tests/install-service`、`tests/install-start` も完走。新しい Linux AArch64 版はクロスビルド済み。

[186fa67c の Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52433559872/job/162198875149) と [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52433559872/job/162198875182) でも 2,261,504、2,262,016、171,610,112、178,188,288 バイトの自作インストーラーキャッシュの保存と照合を確認した。

### 別の Windows プロセスに依存するネットワーク照会

2026-12-29、Linux x86-64。`tools/svcroute-probe`、`tools/author-msi --route-service` で [サービス](../tests/svcroute/SHA256SUMS) と [パッケージ](../tests/msiroute/PACKAGES.sha256) を再生成できる。`tests/install-net-client` は媒体を取り除いた後、サービス、ネットワーク側、制御側を x64・ARM64 から独立に選択した 8 組で各 2 回起動。設定の照会は DNRRPSX、続けて DNS を利用する場合は DNRPSX、終了 0。A と AAAA の応答から経路を選択し、::2 は 1003、不明なインターフェースは 1168、自動プロキシ未検出は 12180。前後の保存領域は同一。`tests/scm.c` は通知の返送先、誤った通番・ポート、期限と権限も検査する。

[28108f7e の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52427032249/job/162176988179) で既存の wsanotify が終了 0。インストールとサービス起動はこの参照試験の対象外。

[1aeebc29 の Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52434636992/job/162202510118) と [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52434636992/job/162202509749) は 4 依存先の MSI 登録と照会の全 4 組が成功した。別プロセスへの起動中の照会を加えた版は手元で AArch64 ホスト用にクロスビルド済み。

### 操作と同時のサービス照会

2026-12-29、Linux x86-64。`tests/install-net-client` の自作 PE を更新し、起動時に加え RUNNING 後 3 回、停止通知の後 1 回も照会した。[更新版サービス](../tests/svcroute/SHA256SUMS) と [MSI](../tests/msiroute/PACKAGES.sha256) で各 ISA の 8 組とも DNRRPQSX と DNRPQSX、終了 0。`tests/scm.c` が送信順 2 通りの競合、誤配信の防止、重複の拒否、応答前のクライアント終了を検査。各組で実際に競合したかはアプリケーションの出力だけからは判定しない。

[06a81817 での Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52435512846/job/162205475355) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52435512846/job/162205475012) は承認済みサービスの再開、異なる参照の拒否と状態の維持を通過した。

### 同じパイプ名での複数セッション

2026-12-29、Linux x86-64。`tools/svclocal-probe` と `tools/author-msi --local-service` が [自作 PE](../tests/svclocal/SHA256SUMS)、[インストーラー](../tests/msilocal/PACKAGES.sha256) の再生成手順。`tests/install-local-service` は保存済みサービスと共有プロセスの 4 組を別のセッションで並行起動し、各組で x64 と ARM64 のクライアントを順次起動。両端の PID、サービス管理側が返す PID、実行時に選んだ 16 バイトを 5 と 11 バイトに分けて送信し逆順にした応答を確認した。8 回とも終了 0、保存領域の SHA-256 は不変。名前の不一致、権限のない起動、許可していないプロセスでのパイプの作成も拒否。`tests/scm.c` は埋め込み NUL、他プロセスの作成・接続、継承、終了済みハンドルや別種の操作を検査する。実 Pod 間の隔離は未検証。

[e87fee41 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52436377446/job/162208371769) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52436377446/job/162208371542) で起動時のネットワーク照会が成功。[b3fa53c3 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52429362916/job/162184729843) は PowerShell 7.6.11 と 5.1 で TLS 1.3 の証明書照合、一致しない証明書と未信頼証明書の拒否を確認した。標準 RDP の画面は未確認。

### サービスの接続待ちの取り消しと再接続

2026-12-29、Linux x86-64。`tools/svcasync-probe` と `tools/author-msi --async-service` は [サービス](../tests/svcasync/SHA256SUMS) と [MSI](../tests/msiasync/PACKAGES.sha256) の再生成手順。`tests/install-local-service --async` で 4 セッション、計 8 通りが終了 0。最初の接続待ちは 997、取り消しの完了は 995、既に完了した要求への再取り消しは 1168。同じサーバーハンドルで再度接続し、完了ポートから 64 ビットキー、要求のアドレス、状態とバイト数を照合。同期版と同じクライアントと双方向にデータを渡した。

[7a6d41b5 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52439158796/job/162217620975) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52439158796/job/162217621220) で同期パイプの同時利用を確認。[518dab45 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52437779284/job/162213005999) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52437779284/job/162213006181) で稼働中と停止中のネットワーク照会を確認した。

### MSI 内の PE を実行しない検査

2026-12-29、Linux x86-64。`tools/host`、`tests/action-layout`。自作 msiguard 2 版の 5120 バイトの DLL を Machine と Cancel の名前で確認し、標準出力なしで終了 0。異なる CPU、存在しないキー、大文字小文字の違い、壊れた署名フィールド、無効な CFG 属性、他モードの併用は 255。前後で MSI の SHA-256 が一致。`tests/deploy.c` で権限のないワーカーと読了後の要求、永続化と入出力を拒否することを確認した。

### 未使用の CastGuard と CFG の併用

2026-12-29、Linux x86-64。`tests/install-dll --guarded`。両版の自作 DLL にゼロ初期化と対応する再配置なしの組を作る。修正前に x64 で RVA 0x21c8 の拒否を再現。修正後は両版の検査、導入、別 ISA からの 2 ファイルの読み戻しに成功した。同じ変更を CFG の検査・分岐、XFG、memcpy 用の欄に施した 4 種、CastGuard の有効指定と範囲外の初期値は両版で拒否。失敗時のディスク内容は不変。Linux AArch64 用のビルドも通過。

### 例外の復帰アドレスと CONTEXT

2026-12-29。Linux x86-64。`tools/ctxclear-probe` で生成した [2 版](../tests/ctxclear/SHA256SUMS) を `build/inchiki tests/ctxclear/$arch.exe` で実行。初期値の異なる 2 回ずつのフラグをビット 0、1 に並べた。ARM64 は修正前に 0xec を拒否。修正後は `walks=4 ordinary=3 exact=0`、x64 の通常のスタック 2 種は `walks=4 ordinary=0 exact=0` で終了 0。`tests/frames.c` でプロローグ、関数本体、エピローグの 5 位置と、対象外フラグの保存を検査。EC の特殊形式、予約値、不正なレジスタ対の 3 例を拒否した。Linux AArch64 のホスト用バイナリはクロスビルド。Windows 用照合を `tests/reference.ps1` に追加した。

[d161ff28 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52441277969/job/162224695814) と [Linux AArch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52441277969/job/162224696382) のログで、自作サービスとクライアントの非同期接続、取り消し、相手の PID と双方向のデータ照合を確認した。

### 例外処理用のゲスト関数

2026-12-29、Linux x86-64。`tools/langentry-probe` と `tools/langcall-probe` は [参照先確認用](../tests/langentry/SHA256SUMS) と [例外発生用](../tests/langcall/SHA256SUMS) の生成手順。`build/inchiki tests/langentry/$arch.exe` は両版で `entries=2 handler=local data=1237066519`。自分自身、データ、範囲外、関数内部、ARM64 の非整列なアドレスは `tests/negative` で拒否。`build/inchiki tests/langcall/$arch.exe` は両版で `handlers=4 order=7373`。内側で検索を続け外側で実行を再開する順序を 2 回確認。`tests/reference.ps1` に実行と照合を追加した。

### 分割領域と関数復帰の検査

2026-12-29、Linux x86-64、Linux AArch64 はクロスビルド。`tools/splitwalk-probe` と `tools/armframes-probe` で [分割領域](../tests/splitwalk/SHA256SUMS) と [実際の呼び出し](../tests/armframes/SHA256SUMS) の試験用 PE を生成する。`build/inchiki tests/splitwalk/$arch.exe` は `return=1 stack=1 nonvolatile=1`。x64 は 3 領域、ARM64 は通常の圧縮形式との対照。`build/inchiki tests/armframes/$arch.exe` は `calls=2 walks=2 returns=2`。ARM64 は圧縮と展開の両形式、x64 は 2 関数の通常のフレームを扱う。いずれも終了 0。`tests/frames.c` は x64 のバイアスと ARM64 の各 9 命令位置を確認する。`tests/negative` は連結先の改変、循環、予約値、復帰命令とフレームの異常を検査する。Windows 用に同一ハッシュを使用する比較も追加した。

### エピローグの位置と DLL 別の記述子参照

2026-12-29、Linux x86-64 で両 ISA を解釈。`tools/endwalk-probe` で生成した [同一の試験 PE](../tests/endwalk/SHA256SUMS) に `build/inchiki tests/endwalk/$arch.exe` を適用。x86_64 の v2 と aarch64 の通常形式でいずれも `body=1 restore=1 return=1 tail=1`、終了 0。`tests/negative` に異常系 8 件、Windows の参照試験にも両 PE を追加した。`tests/installer-linkage` では 5 件の名前と 6 件の序数のインポートを含む自作イメージで、正しい記述子参照列と 6 通りの改変を両 ISA で試験した。`tests/action-layout` と `tests/install-pair`、`tests/install-dll` も通過。手元での Linux ARM64 はクロスビルドまで。

### 保存したサービスの EXE 検査

2026-12-29。Linux x86-64、AMD64 と ARM64 の自作イメージ。`tests/install-product` で同じサービスが導入された保存先の検査を行い、権限の異なるスコープ、CRC 不一致、切り詰め、ディレクトリ、絶対パスと親参照を拒否した。`tests/install-long` と `tests/install-long --large` は 2 MiB 超と 20 MiB 超で最終ページまでの読取、通常上限の適用、ファイル長、標準出力なし、状態ハッシュの一致を確認。`tests/deploy.c` は空の DACL、所有者、オフセット、サイズ、再送、終了後を含めた要求の制約を検査した。`tests/install-local-service`、`tests/install-net-client`、volumeimage、systems、boundary も合格。手元の Linux ARM64 はクロスビルドまで。

### 例外表の追加比較と IP Helper の照合

`a91305b2` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52446437515/job/162241687884) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52446437515/job/162241687981) の両ジョブで endwalk、armframes、splitwalk、ctxclear の両 PE を解釈実行した。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52446437515/job/162241688197) の AMD64 でも 4 本とも終了値 0、出力一致。GitHub の比較用マシンの実績であり、指定されたベアメタルと日本語版 Windows 11 26H2 での結果は未検証。

2026-12-29、手元の Linux x86-64 で [iproutes](../tests/iproutes/SHA256SUMS) と [ipaddresses](../tests/ipaddresses/SHA256SUMS) の両 ISA を使用。`tools/iproutes-probe`、`tools/ipaddresses-probe` で生成し、`tests/winsock`、`tests/network-services`、`tests/system-services` を実行。通常の照会とゲスト限定の `--args private` を分けた。両方のサービス構成でクライアントとサービスを 4 通り組み合わせ、各 PE は標準出力なし、終了値 0。経路、送信元、複数表、インデックスと LUID、存在しない宛先、エラー時の出力を検査した。Windows での比較はループバックの読取だけに限る。`tests/install-net-client`、`tests/install-local-service` と netloop、systems、arena、boundary、pipequeue も合格。手元の Linux ARM64 はクロスビルド。

2026-12-29。`tools/msifeatures-probe` と `tools/msiplanslots-probe` は各 ISA の PE を一度生成し、[機能照会](../tests/msifeatures/SHA256SUMS) と [公開番号の照会](../tests/msiplanslots/SHA256SUMS) で固定した。Linux x86-64、`tests/installer-cabinet` で両媒体の宣言を両方の PE から読み、対応関係を比較。Tailscale 1.106.6 では AMD64 43、ARM64 44 個のコンポーネントと同数の紐づけ、各 4 機能、2 条件。各媒体で両読み取り結果と検査前後の SHA-256 が一致した。

2026-12-29、Linux x86-64 の両インタープリター。`tests/installer-choice` で自作 MSI と照会 PE の全 4 組を確認した。`tests/installer-pick` でクライアントとサービスの 4 組、未選択、入力拒否、既存の保存内容の保護、CAB 破損と巻き戻しを確認した。媒体は [PACKAGES.sha256](../tests/msichoice/PACKAGES.sha256)、自作 PE は [照会](../tests/msichoice/SHA256SUMS)、[選択要求](../tests/msipick/SHA256SUMS)、[サービス](../guest/pick/SHA256SUMS) に固定した。Tailscale の私有 MSI を使った照合手順と数値は [導入状況](tailscale.md) に分離した。

### Windows Installer の機能の状態と比較環境の観測

[ada65879 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52450091387/job/162253812451) で 32 個の [公開番号](../tests/msiplanslots/observed.txt) を確認した。`MsiGetFeatureStateW` は 58。Linux x86-64 の `tests/systems.c` に 71 個の公開関数、58 番の一致と 57 番の拒否を追加した。新しい [自作比較 PE](../tests/msichoiceref/SHA256SUMS) は自身の無害な MSI を開き、コスト計算だけを行う。手元では確定後の Main と Documents がいずれも現在 2、予定 3。Windows との差分は別途確認する。

同じ比較ジョブでは iproutes、ipaddresses が終了 0。`editpaste` が最後の貼り付けで不一致となり、ジョブ全体は失敗した。96 個中の 55～57 番だけが 3、12174045、196611 から 0、0、0 に変化した。[全観測値](../tests/editpaste/last-deleted.txt) を保存した。使い捨てクリップボードを明示した補助 Server x64 だけで、この完全一致を既存の再試験対象に加える。最大 3 回、合格には通常の全値一致が必要。日本語版の期待値、Linux の挙動と対象 Windows での判定は変更しない。

2026-12-29、Linux x86-64。`tests/peinventory.c` で PE32 x86、PE32+ AMD64・ARM64 の順序数表を自作し、名前と添字の異なる表、境界、無効な転送、架空のコード領域、大小文字と重複などを試験した。`tests/action-layout` では両媒体と両読み取り側の組み合わせで直接エクスポートの宣言を検査。従来の配置検査は異なる Machine を拒否し続ける。

2026-12-29、Linux x86-64（4.19.0-gvisor）。`source tools/workspace-env && tools/host && tests/install-tenants --service` と `tests/install-tenants --service-128` が合格した。自作プログラムだけで各試行につき AMD64 2 組、ARM64 2 組を同時に実行。前者では各 4 MiB、後者では各 128 MiB の保存用領域を使う。[MSI](../tests/msiscope/PACKAGES.sha256) は `tools/author-msi --tenant-service` で再生成する。保存後のトークン、サービス名と状態、ファイルのサイズと SHA-256、メモリ共有、ファイル、タイマー、UDP の相互隔離を確認した。隣の ISA 用イメージ 4 回とスコープ交換 8 回を全て拒否。担当セッションでのサービス再起動と停止を確認した。検査前後で 4 保存領域の SHA-256 は不変。

2026-12-29、Linux x86-64。`tools/unit` に含む `tests/boundary.c` は CPU の 2 秒から 30 秒、アドレス空間の 32 MiB から 64 MiB への緩和要求後にも厳しい両上限を確認。試験プロセスで 32 MiB の追加マッピングは ENOMEM。隔離後の上限照会は EPERM。`tests/isolation` では状態、媒体、無関係のファイルとパイプについて 70 種類のワーカーと仲介側の権限を確認する。

2026-12-29、`tests/installer-pin`。Linux x86-64 で通常、保護付き、大きな DLL の 3 構成と 2 命令セットの自作 MSI を比較した。各原本の全バイトが一致し、それぞれ 10 通りの不正指定や FD の誤用を空出力で拒否。内容の異なる自作 MSI に同じ DLL がある組も照合し、同一媒体の流用と異なる原本を拒否した。`tools/record-source aarch64` はクロスビルドと監査のみ。

[0a2bea62 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52452832946/job/162262863475) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52452832946/job/162262863440) の CI は、サービスを登録する 4 セッションの試験とファイル記述子に対する 70 種類の権限制御を通過。ベアメタルの Kubernetes での測定は未実施。

[Windows Server 2025 x64、f50ef91b](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52452016902/job/162260188716) の msichoiceref で、状態と数値は手元と一致したが `&Unlisted=3` は 0、手元は 3。未定義の機能とコンポーネントの比較を切り分けるため、[msistates](../tests/msistates/SHA256SUMS) を用意した。自作 MSI の開始時、CostInitialize、FileCost、CostFinalize 後に 8 個の項を各 7 通りで比較する。Windows のデスクトップやサービスを変更しない。

### MSI の ANSI 版 4 件

2026-12-29。Linux x86-64、[msinames の 2 PE](../tests/msinames/SHA256SUMS) を各 1 回生成。`tests/installer-choice` の通常呼び出しと異常系で、両 ISA の結果が一致。確定後は機能とコンポーネントの状態が 2、操作が 3。存在しないものは 1606 と 1607、書き込み前の 71 と 72 を維持。1 バイトのパス用領域に対して 234、必要長と境界を確認。不正な CP932 は 1113。`tests/installer-linkage`、`tests/installer-messages`、`tests/installer-pick`、`tests/install-dll`、systems と deploy も合格した。AArch64 の本体はクロスビルドと監査まで。Windows は比較用 PE の通常呼び出しだけを独立して測る。

### 権限の読み直しと閉じた導入試験

2026-12-29、Linux x86-64。権限を持つ親からの起動、設定の再実行、複製したプロセス、seccomp 後の再設定拒否を `build/boundary` で確認。`tests/isolation` は 70 件、`tests/tenants` は同時 8 セッションと取り違え 32 件が通った。`tests/install-tenants`、`--service`、`--service-128` は各 4 セッション。同名のファイル、マッピング、タイマー、内部 UDP とサービスを別々に処理し、別の起動イメージ 4 件と状態の交換 8 件を拒否した。負の PE 試験、インストーラーの権限、依存、原本照合も通過。クロスビルドした AArch64 版は手元で起動していない。

この時点の Linux x86-64 の実行ファイルは SHA-256 `b79263815024d48d69a93d14b400b6d75131ab2c7744319e601e7b5630fa519e`。次の条件式修正前のビルド。旧バイナリと修正後の期待値を組み合わせた試験は既知の条件式の差で失敗し、修正前同士および修正後同士で個別に再検証した。

### 状態に対する条件式の実測

[15e5d1c3 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52454691251/job/162268917160) を [msistates の期待値](../tests/msistates/observed.txt) と [msichoiceref の期待値](../tests/msichoiceref/observed.txt) に固定した。2026-12-29、Linux x86-64 の x64 と ARM64 の両 PE で `tests/installer-choice` に合格。8 項、各 7 条件と 4 段階の 224 件が一致。`&Unlisted=3` は 3 から 0 に修正した。比較に使用した OS は目標の日本語版 Windows 11 と異なる。Windows の試験でも正規表現の確認後に全体を比較する。

### 初期化を拒否する DLL

2026-12-29。Linux x86-64、`tests/install-dll`、`tests/install-dll --guarded`、`tests/install-dependencies`、`tests/installer-choice`、`tests/installer-messages` を実行した。[attacherr](../tests/attacherr/SHA256SUMS) は DLL_PROCESS_ATTACH で存在しないモジュールを検索後に初期化を拒否する。DLL_PROCESS_DETACH では別の失敗を発生させる。両ゲストとも 1603、`last-error=GetModuleHandleW/126` でバイト単位の診断が一致。照会名を含めず、空の状態を維持した。元のクッキー破損例は該当 API エラーがないため従来の出力を維持した。

### ゲストイメージのデータページの保護

2026-12-29。Linux x86-64 の `tests/page-permissions` で [自作クライアントと DLL](../tests/pageperm/SHA256SUMS) の両 ISA を確認した。DllMain で 4095 バイト目から 2 バイトを指定して 2 ページを変更。個別に復元した後の先頭ページの旧属性、隣接した範囲の照会、内容の保持、破棄して再度ロードした際の初期値を確認。ヘッダーとコードへの書き込み許可、データへの実行許可、長さのオーバーフローを拒否した。保護された領域への書き込みは両方で page permission、終了値 255。systems は疎な領域の境界を検証。Windows では通常の保護・復元と再読み込みだけを別に比較する。

### ロックの同時利用と再利用

2026-12-29、Linux x86-64。[lockpool](../tests/lockpool/SHA256SUMS) は x64 と ARM64 の両方で変更前に `process lock limit 0x40` で終了値 255。変更後の `tests/lock-pool` は 512 個を同時保持、半分を解放して逆順に再利用、全て再帰獲得と解放に成功した。513 個目、同じ場所の二重初期化、使用中の削除は個別に診断して停止。localwait の単体試験で同一バケットの途中の削除と枠の再利用、条件変数の再取得、共有ロックの引き渡しを確認。既存の locks、crtlock、alloc の 2 ISA も成功。Windows 比較では通常の初期化・獲得・解放だけを実行する。

### 即時終了の通知

2026-12-29、Linux x86-64。`tests/fail-fast` で自作の [子 PE](../tests/failcode/SHA256SUMS) を単独で実行し、両 ISA でハンドラーに戻らずに終了値 9。直接 API の呼び出し、追加引数の非表示も確認した。[自作の親](../tests/codeparent/SHA256SUMS) と子の 4 組み合わせ全てで GetExitCodeProcess と GetExitCodeThread が 0xc0000409。`tests/cpu-features` は両 ISA で 2 回一致。Windows ホスト側の障害報告を開始する試験は実施しない。

### 保護用の値の形式と文字分類の比較準備

[gsformat](../tests/gsformat/SHA256SUMS) は PE32+ のローダーが初期化する /GS の値の上位 16 ビットが全て 0 かと、コンパイラーが挿入した検査の回数だけを確認する。値は表示しない。[latinclass](../tests/latinclass/SHA256SUMS) は U+0000～00FF と Windows-1252 で追加される 27 文字を明示長で分類し、GetStringTypeW と GetStringTypeExW の一致、出力境界、分類の総和と個別のフラグを比較する。2026-12-29、手元 Linux x86-64、同じ x64 と ARM64 の試験 PE で修正前はどちらも `initialized=1 high-clear=0 checks=2`、文字分類は最初の呼び出しで失敗し終了 1。参照結果と照合する前の測定。

### MSI の ANSI 版と日本語の 1 バイト文字の比較

[94d20b43 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52458287462/job/162280743980) で msinames の機能、コンポーネント、展開先、展開元の戻り値と終端、バッファー不足時の長さが Linux x86-64 の両ゲストと一致。`tests/installer-choice` の比較対象に固定した。Windows 11 Arm 25H2 26200.10251 en-US（ジョブ 162260188778）でも msichoiceref の未登録機能の状態と条件を確認。

[singlejp](../tests/singlejp/SHA256SUMS) は CP932 を明示し、先行バイトを除く 196 バイトを 1 つずつ通常変換と厳格変換に通す。0xA0 と 0xFD～FF は厳格変換が 1113 を返すときの書き込みも確認する。GetStringTypeW と GetStringTypeExW の分類を 3 種類比較し、外字の両端も観測する。2026-12-29、修正前の Linux x86-64 の両ゲストで変換は通過、最初の分類が未対応で終了 11。

### DLL の初期化中と再ロード後の保護の比較

[guardload](../tests/guardload/SHA256SUMS) の EXE と DLL は独立した PE32+ のロード構成とスタック検査を持つ。DLL_PROCESS_ATTACH で独立のデータページを読み取り専用にし、入れ子の関数から戻るときにコンパイラーの検査が 8 回動くことを確認。エクスポートの呼び出し時に文字分類と 6 回の検査、解放後の再ロードでも初期値への復元、EXE と DLL の値の独立性を確認する。2026-12-29、手元の Linux x86-64、`tests/guard-reload` で修正前の両ゲストは `two=1 high-clear=0 new=0`。再ロードで同じ値に戻る。保護値はプロセスの外に出さない。

### e80b7412 の RDP 経路

[Linux の両 CPU の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52444315654) で [メモ帳 2 本](rdp-e80b7412-ci.tsv) と [4 窓](desk720-e80b7412-ci.tsv) の起動、待機、操作、切断後、再接続を測った。手元の Linux x86-64 でも同じコミットの `tools/check` と RDP のパッケージ、保存、再接続の試験を通過。表の値は CI での入力から画像照合までの p95 と全プロセスの RSS 合計。各セッションで 32 回操作した。自作クライアントとサーバーが同じホストで動く測定で、外部回線、Tailscale、mstsc.exe での表示は検証していない。

| CI の Linux | セッション | メモ帳 p95 ms | RSS KiB | 4 窓 p95 ms | RSS KiB |
|---|---:|---:|---:|---:|---:|
| x86-64 | 1 | 15.23 | 92596 | 19.53 | 118636 |
| x86-64 | 2 | 19.76 | 190964 | 26.58 | 236520 |
| AArch64 | 1 | 12.67 | 92600 | 15.80 | 113404 |
| AArch64 | 2 | 19.94 | 181128 | 26.09 | 225988 |

再現には `tools/rdp-profile` と `tools/rdp-profile --desk720` を用いる。約 500 ms の待機と切断後の計測のうち、4 窓は全組で 100 Hz の CPU カウンターの増分が 0。分解能未満の消費は区別できない。未取得の PSS は空欄。`tools/verify-records` でコミット、組数、測定値の関係を検査する。

### 文字方向と追加属性の比較

[latindir](../tests/latindir/SHA256SUMS) は latinclass と同じ 283 文字の CT_CTYPE2 と CT_CTYPE3 を GetStringTypeW と日本語を指定した GetStringTypeExW で照合する。2026-12-29、手元 Linux x86-64 で拡張前は両ゲストとも CT_CTYPE2 で終了 12。

### x64 の保護値を参照実測と比較

[34d4bc0f の Windows Server 2025 x64、26100.34034 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52460005864/job/162286354166) で gsformat は `initialized=1 high-clear=1 checks=2`。2026-12-29、Linux x86-64 で修正後の同一の x64 用 PE の出力と一致。`tests/guard-reload` は x64 で `two=1 high-clear=1 new=0`、ARM64 で `two=1 high-clear=0 new=0`。ロード後の検査、全モジュールの初期値の区別、既定値以外の保持、ゼロや予約値と重複の拒否を自作のホスト試験でも確認。

[同じ Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52460005864/job/162286354166) の latinclass と比較。`tests/character-types` で 283 文字の重み付き合計 26711299 と 123 文字の個別のフラグを照合する。参照ログにある 2 つの API の比較は同じバッファー長を使う。ホストの単体試験で U+201B を含む未対応入力への部分書き込みがないことも確認。

### 戻り命令と仮想巻き戻し

2026-12-29、手元 Linux x86-64。[自作の callret](../tests/callret/SHA256SUMS) は外部には通常の Windows ABI を使用し、内部で呼び出す関数だけが x64 の RET 16 を使う。修正前は命令 0xc2 で終了 255。修正後、`tests/runtime-values` に組み込んだ試験の x64 は `clean=1 skip=16`、ARM64 は通常の RET で `clean=1 skip=0`。CPU テストで即値の全 65536 通り、F3 C3、読み取り失敗時の RSP とフラグの保持を検査。frames ではエピローグの 3 命令の境界と不完全な即値を検査した。

### 文字分類を領域ごとに比較

[02b9cc6a の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52460568790/job/162288215416) の singlejp では CT_CTYPE1 の合計 22110015、CT_CTYPE2 が 165136、CT_CTYPE3 が 535735112。手元の途中版の両 PE では 3 番目だけ 535453128 となった。[cpclass](../tests/cpclass/SHA256SUMS) で制御、ASCII の記号、半角片仮名を分けた合計と個別の属性を比較する。

2026-12-29、Linux x86-64。[userlevel](../tests/userlevel/SHA256SUMS) は AMD64 で CS の特権レベル、ARM64 で CurrentEL の読み取りを試す。修正前はそれぞれ命令 0x8c、0xd5384250 が未対応、両方とも終了 255。Windows 参照環境では自作の読み取り命令の結果、例外件数、コード、引数の個数とフラグだけを出力する。

### 保護付き DLL の再初期化

2026-12-29、Linux x86-64。`tests/guard-reload` で x64 は `two=1 high-clear=1 new=1`、ARM64 は `two=1 high-clear=0 new=1`。[guardruns](../tests/guardruns/SHA256SUMS) の 2 重の参照取得と解放を 25 組まで実行し、26 組目で上限を検出した。`tests/systems.c` の合成入力で取得エラー、短い読み取り、割り込み、ゼロ、予約値、重複、再取得後の成功と打ち切りを検査。ホストの 64 ビットのマスクの維持と使用済みスロットの破棄も確認した。各テストの失敗時にも保護用乱数は表示しない。

### 単体版と一括配布版のオフライン比較

2026-12-29、Linux x86-64。`tools/unit` の対象のうち mszip、lzx、compound を個別に実行して成功。長さ 16 の符号、反復符号 19 の過長・入れ子拒否、辞書一周、フレーム間の参照、終端・切断、E8 変換前の履歴と通常 MSI での LZX 拒否を確認。`tests/installer-pin`、`tests/archive-input`、`tests/bundle-record` の順に実行。自作の 2 種の 9728 バイト MSI の照合と、各 8 件の拒否に成功。通常ファイル出力、別名、媒体破損、メンバー外の破損も拒否。比較リーダーは aarch64 にクロスビルドのみ。物理 ARM64 はこの時点で未検証。Tailscale 媒体による比較、導入失敗と再現手順は [専用記録](tailscale.md) を参照。

2026-12-29。Linux x86-64、`tools/unit` の cpu、frames、vectored と `tests/denied-access`。x64 の全 16 レジスターで 3 幅、アクセス境界、ARM64 の全 32 宛先を確認。`tests/userlevel` は x64 が `value=3 exceptions=0 code=0 args=0 flags=0`、ARM64 が `value=85 exceptions=1 code=3221225501 args=0 flags=0`。両方で読取り、書込み、未処理の例外と任意引数の非表示に成功。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52464413872/job/162300808373) の userlevel、callret も同じ x64 の結果。Linux ARM64 本体はクロスビルドのみ、実機は別記。`tests/handlers`、`tests/condition-flags`、`tests/runtime-values`、`tests/install-pair`、`tests/install-dll --guarded` と 4 セッションの隔離試験に成功。

2026-12-29、Linux x86-64。[threadspace](../tests/threadspace/client.c) は ee54380d の本体で両 PE とも最初の 2 MiB 予約で終了 20。`tests/thread-stacks` は通常と private の 2 条件で両 PE とも `reserve=101 commit=111`、終了 0。数字は順に下限と割当起点の一致、開始時と再帰後の上端から 96 KiB 下の読み書き可否を表す。128 KiB を超える再帰、解放後の VirtualQuery、失敗時の ID 不変も検査。自作の CPU 単体試験で枠の共有・枯渇、解放済み領域とゼロ初期化、ガードを飛び越す操作、別スレッドからの拡張、32 MiB の仮想予約を検査した。Linux ARM64 はクロスビルド、参照 Windows の同じ PE は CI の結果待ち。

bd6b4dc7 の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52469145908/job/162316309811) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52469145908/job/162316310108) で単体試験 bits のビルド時に memset が未宣言で失敗。個別に起動した cpu 以外にも同じヘッダーを直接使う箇所があった。[スタック処理](../src/threadstack.h) から自作のバイト操作を明示的に読み込み、重複定義を防いだ。Linux x86-64 で atomic、bits、floatops、ieee、parallel、cpu を再ビルドして実行、すべて成功。

2026-12-29、Linux x86-64。`tests/install-dll --threads` は修正前に `blocking wait inside guest callback` で停止。修正後は両ゲストで自作 DLL の初期化中の生成、ゼロ時間の確認、スレッド開始・終了通知、有限の待機、再ロード、8 枠の枯渇とロールバック、終了を待たない DLL の解放拒否、異なる ISA での再読み取りに成功。通常・`--guarded` の導入、2 本の DLL 順序別、4 セッション 128 MiB の隔離も成功。ARM64 Linux 本体はクロスビルドのみ。

2026-12-29。[ee54380d の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52467497623/job/162310951617) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52467497623/job/162310952020) は当時のアクセス拒否試験に成功。ただし [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52464413872/job/162300808764) と比較すると ARM64 の CurrentEL は異なる。上記の訂正後 `tests/denied-access` と `tests/guard-reload` は Linux x86-64 上の両 PE で成功。ARM64 は `value=0 exceptions=0 code=0 args=0 flags=0`、ガードは両方で `two=1 high-clear=1 new=1`。Windows 11 日本語版の結果とは分けて扱う。

2026-12-29。Linux x86-64 で `tests/systems.c` が仮想枠と実メモリの境界、疎なイメージ、初期値がゼロのページを含む DLL 再読み込み、拡張スタック 8 MiB と 1 バイト超過の拒否を検査。変更前に 4 MiB までだった同規模の自作データの確保試験で 8 MiB に到達。`tests/install-pair` は 3,280,384 バイトの自作 DLL を使い、x64・ARM64 の両方で順序を入れ替え、再読み込み、末尾改変拒否、別 ISA の再読み取りに成功。`tests/install-dll` の通常、`--guarded`、`--threads` と `tests/install-tenants --service-128` が成功。ARM64 Linux 本体はローカルではクロスビルドのみ。

2026-12-29。Linux x86-64 の `tests/shared-features` は x64・ARM64 とも API と 64 要素が一致し、34 番は順に 0 と 1。`tests/cpu.c` で両端と書き込み・実行拒否、`tests/negative` で共有ページから始まる PE と前方から重なる PE を拒否。4 セッションのサービス隔離とアクション DLL の生成スレッド試験にも成功。ARM64 Linux ビルドは実行していない。Windows 参照結果とは分ける。

2026-12-29。Linux x86-64、`tests/random-bytes`。x64・ARM64 とも通常と自作の境界試験で動的 DLL 解決、ゼロ長、連続 3 回各 257 バイトの相違、両端、失敗後の残量、完全消費を確認。乱数列そのものは出力しない。`tests/systems.c` は疑似入力のみで短い取得、割り込み、異常終了、失敗時と消費後の消去、長さの切り詰め拒否を検査。既存のハッシュ、インストーラー、隔離と 4 セッションを再確認。ARM64 Linux はここではクロスビルドのみ。

[77649525 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52470196376/job/162319741890) で threadspace は `reserve=101 commit=111`、editclock は最初の自作テキスト準備の段階 23 で失敗。他の試験と切り離して記録する。クリップボードの一時的な利用不可を想定し、同試験の出力ゼロ・作業ファイルなしの場合のみ既存の最大 3 試行に含めた。毎回同じハッシュの PE を使い、失敗が続く場合と部分出力は検査失敗。原因は未確定。

2026-12-29。Linux x86-64 で `tests/cpu.c` の PRFM / PRFUM の 10 例各 18 指定を検査。独立に組み立てた `prfm pldl1strm, [x1]` を含め、未割当先と非整列 SP でもレジスター、NZCV と排他予約を維持した。`tests/negative` で対象外の先読み種別・レジスター形式と不正な書き戻しも拒否。両ゲストで自作の同時 4 セッションと DLL 試験を再確認、ARM64 Linux はローカルでクロスビルドまで。

別途 [77649525 の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52470196376/job/162319742261) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52470196376/job/162319742354) はいずれも成功。両機で両ゲストのスレッド予約、コミット、アクションからの待機と通知、上限超過拒否、DLL 解放拒否、サービス 4 セッションのスコープ検査を確認。

2026-12-29。Linux x86-64 から `tests/lookup-faults` で両 CPU 向け自作 PE を実行。公開名のみの診断、非公開名の抑制、ハンドラーによる上書きの防止、元のアクセス拒否を確認。自作の [40 名リスト](../tests/ntlookup/client.c) に対し両ゲストとも ntdll 1 件、kernel32 8 件、kernelbase 0 件が解決した。Windows 参照結果の採取は独立に行う。ARM64 Linux 本体はここではクロスビルドのみ。

2026-12-29。Linux x86-64 で `tests/install-option` を実行。両ゲストで複数指定、不一致、旧サービス、値の差し替えを拒否。自作 MSI で ABORT=1 の A/W 双方が先行アクション 2 件の後に 1602 を返してロールバック、ABORT=0 は成功。128 MiB で自作サービスの登録と相手 ISA からの状態・ファイル長の検査も成功。`tests/deploy.c` では不正なキー、モード混在、媒体名、UTF-16 上位バイトの変更も検査した。ARM64 Linux はローカルではクロスビルドのみ。

[0e6aad2a の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52471850449/job/162325175616) で `tests/sharedcpu/x86_64.exe` は `flags=64 diff=0 lse=0 size=4096 kind=131072 initial=2` で手元と一致。Windows 11 日本語版は未検証。

2026-12-29。Linux x86-64 の `tests/current-peb` で両ゲストのプロセス照会と実行イメージ、2 スレッドの同一性および最終エラーの保持を確認。`tests/lookup-faults` の 40 名のうち ntdll は 2 名を解決。`tests/install-option` と 4 セッションの隔離試験も成功。ARM64 Linux はローカルではクロスビルドのみ。

2026-12-29。Linux x86-64 で `tests/resume-faults` の両 CPU 版が元の読み取り専用領域への書き込み違反を報告。レコード改変後の数値は出力されず、スタック 0 への復帰を拒否した。隔離・サービス 4 セッションと DLL のガードおよびスレッド試験も成功。ローカルの ARM64 Linux はクロスビルドのみ。

[別環境の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52472233861/job/162326421192) で `c7071f01` の自作 `randomapi` は `batches=3 distinct=1 bounds=1`。乱数の統計的な品質判定は範囲外。

2026-12-29。Linux x86-64 で `tests/cpu.c` は共有時刻の上位 32 ビットの複製、境界をまたぐ読み取り、桁あふれ長、書き込み・実行拒否を両 CPU 設定で確認。`tests/shared-time` の Windows PE は x64・ARM64 とも `elapsed=1 utc=1 split=1 wide=1`。同一点の経過時間を API で前後から挟み、UTC は 50 ms の許容幅で確認した。ローカルの Linux ARM64 はクロスビルドのみ。

2026-12-29。Linux x86-64 の `tests/wide-reserve` では同一構成で生成した x64・ARM64 両 PE が、8 GiB の予約 2 個と合計 5 ページのコミット、5 GiB 位置の保護変更、再コミットと再利用を検証。`tests/arena.c` の上限試験は予約サイズとコミット量を分離し、4 TiB、64 範囲、既存バッファとの競合、別予約との境界、分割アクセス、ガード、NT の領域解放を検査した。CPU・並列・アトミックの単体試験、4 セッションの分離試験も成功。ローカルの Linux ARM64 はクロスビルドのみ。

[Windows Server 2025 x64 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52475846884/job/162338267231) で `d95361d7` の初版 `sharedtime` は `0xc0000139` でロード失敗。Microsoft Learn が記載する Kernel32.dll からの静的インポートだけでは確認できないため、改訂版は Kernel32 と KernelBase の 2 関数ずつ計 4 件を動的照会し、両 API が揃うことを必須にした。元の時刻試験も維持した。改訂版 x64 と ARM64 は Linux x86-64 でそれぞれ `exports=1100` を確認。公開先は今後 Windows 実測に合わせる。

2026-12-29。[3464dd1e の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52474477380/job/162333757162) と Linux x86-64 の x64 および ARM64 版 `tests/wait-packets` が、登録・二重関連付け・通知消費・取消・タイマーの全 10 項目で一致。使用中は `0xc00000ef`、未使用または取得済みの取消は `0xc0000120`、キュー上の保持は `0x103`。`tests/objects.c` で満杯・周回、同じ内容の通知の選択取消、最後のハンドルと予約枠の解放、別所有者、幅、権限、上限を検査。両ゲストで 4 セッションの隔離と DLL 事前検査も成功。ARM64 Linux はローカルではクロスビルドまで。

同じ参照実験で `currentpeb` は `current=1 image=1 threads=2 error=preserved`。動的照会 `ntlookup` の 40 名中、参照の ntdll では最初の 32 名を解決し、現時点の独自実装は 5 名を解決。未実装 API の固定成功は加えていない。

2026-12-29。Linux x86-64 の `tests/lazy-commit` で x64・ARM64 の各自作 PE が 32 MiB のコミット、離れた 4 ページの読み書き、保護区間の分割・結合、デコミット後の初期化に成功。`tests/arena.c` は 80 ページを 640 回変更して独立な 1 ページ単位のモデルと照合し、128 MiB の仮想上限、実ページ 512 枚の枯渇、解放・再利用も検査。従来の小規模 `alloc` 両 PE、予約、CPU、アトミック、並列書き込みと別名処理の単体試験も成功。ローカルの Linux ARM64 はクロスビルドまで。

2026-12-29。Linux x86-64 の `tests/mailbox.c` で 1～8 スレッド計 510 通りの通常・短縮レコード混在を検査し、元の要求・応答に復元できた。番号超過、欠落データ、不正マスク、応答長の不整合は拒否。`tests/system-services` でクライアント 2 種とサービス 2 種の組合せ、`tests/network-services` で DNS、ルート、プロファイル、WPAD 検出と停止、未登録サービス拒否を確認。ローカルの ARM64 Linux はクロスビルドまで。

[6630ebbb の Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52476879443/job/162341660300) と [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52476879443/job/162341660984) でともに成功。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52476879443/job/162341660696) は改訂版 `sharedtime` で `elapsed=1 utc=1 split=1 wide=1 exports=0011`、`widereserve` で `regions=2 pages=5 preserved=1 zero=1`。前者は Kernel32 の 2 関数が未公開、KernelBase で両方公開を表す。

2026-12-29。Linux x86-64 で `tests/native-clock` は両ゲストで `frequency=1 monotonic=1 optional=1 preserved=1 cpu=1`。時刻の `exports=0011` も確認。`tests/ntlookup` の 40 名のうち ntdll は 15 名、Kernel32 は 8 名、KernelBase は 3 名を解決。合致はこの範囲のみ。時計、合成 DLL と別名の単体試験も通過。ローカルの Linux ARM64 はクロスビルドまで。

別途 [b9b5c8ba の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52477198146/job/162342729578)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52477198146/job/162342729006)、[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52477198146/job/162342729450) が完了。両 Linux ホストと両ゲストの組み合わせで待機完了通知とタイマーを確認。

2026-12-29。Linux x86-64 で自作 `tests/cpu.c` の PSHUFLW・PSHUFHW は旧実装で終了 254、実装後は 2 命令 × 256 即値 × 3 形式の 1536 通りを通過。フラグの保持と未割当アドレスでのレジスター不変も確認。`tests/floatops.c` と `tests/packed.c` も成功。ARM64 Linux はローカルではクロスビルドのみ。

`tests/negative` で SIMD の非整列メモリと未対応の符号化をともに拒否。別途コミット `2f58754f` の [Ubuntu 24.04 x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52478063113/job/162345564794) と [Ubuntu 24.04 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52478063113/job/162345565096) の各ジョブで、共通の合計計算 PE は 4 セル各 88 件合格。`shared-time`、`wide-reserve`、`lazy-commit` も両ホストで両ゲストに合格。いずれも GitHub の仮想ランナー。物理 Kubernetes のセルは引き続き未検証。

### 2026-12-29 コンソール再測定

[fd5b67f6](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/fd5b67f6be244bb76e067c39d42d97ce8347c564) の [全入力と実測値](console-fd5b67f6-local.tsv)。Linux 4.19.0-gvisor x86-64、公開 CPU は GenuineIntel family 6 model 85。ホストの ELF と CPU を事前照合。binfmt の登録表は参照不能。既存の [PE](../tests/pe/SHA256SUMS) を CPU ごとに 4 設定、各 22 入力。どちらもインタープリターを使い、ゲストの外部通信は遮断。CLI 全体の経過時間とピーク RSS は各列 88 回の中央値。並行作業中の測定であり、デスクトップの操作遅延は含まない。

| 実行環境 | AMD64 PE | ARM64 PE |
|---|---|---|
| 手元の Linux x86-64 | 88/88、22.42 ms、10060 KiB | 88/88、22.66 ms、9826 KiB |
| 物理 Linux x86-64、Kubernetes | 未検証 | 未検証 |
| 物理 Linux ARM64、Kubernetes | 未検証 | 未検証 |
| 日本語 Windows 11 26H2 26300.10253 | 未検証 | 未検証 |

再現は上記コミットで `tools/host` と既存の `tests/measure.c` のビルドを行い、`tools/cell x86_64 x86_64 >build/x86_64.tsv`、`tools/verify-records --cell x86_64 x86_64 build/x86_64.tsv`。第 2 引数と出力名を `aarch64` に替えて繰り返す。未知入力はビルド後に生成する。ランタイム SHA-256 は `2cfdb27367d27a39f666bb8b96cb43ec5601cc2971f45a07f863c27aa5bd8dbe`。

別途 [2f58754f の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52478063113/job/162345565478) でも `lazycommit` の `commit=32MiB pages=4 split=1 joined=1 zero=1`、`widereserve` の `regions=2 pages=5 preserved=1 zero=1` を確認。

2026-12-29。`8be336f9` と同じ本体では自作 `threadcopy` が両列で最初の複製に失敗し終了 1。修正後の手元の Linux x86-64 では `tests/thread-copies` が両列で `owner=1 alias=1 wait=1 restricted=1 exited=57`、終了 0。`tests/localwait.c` でアクセス権不足、閉鎖保護、失敗時の元ハンドル閉鎖、番号と同時数制限を確認。ローカルで Linux ARM64 向けはクロスビルドと ELF 監査まで。

[3464dd1e の Windows 11 ARM64 25H2 26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52474477380/job/162333757132) も完了。`currentpeb` は 2 スレッド、`waitpacket` は作成 0、待機中の再登録 3221225711、取出し前の取消 259、再取消 0、タイマー 258 で終了 0。`ntlookup` 40 名の 3 モジュール別の有無は Windows Server 2025 x64 と一致。日本語 26H2 の参照結果は未取得。

2026-12-29。`de5863b3` 相当の本体では自作 PE で `GENERIC_ALL` が両ゲストとも `c00000bb`。修正後は `tests/packet-rights` の両列で作成、関連付け、取消が成功し、権限 0 の関連付けと取消は `c0000022`、未知のビット付きは `c00000bb`。`tests/objects.c` はブローカーの付与値、キューと取消を確認。Linux ARM64 のローカル成果物はクロスビルドと ELF 監査まで。

[fd5b67f6 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52479545903/job/162350430685) で `sharedtime` の `exports=0011` と `ntclock` の周波数、単調性、任意引数、エラー保持、論理 CPU 番号を確認。同じコミットの [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52479545903/job/162350430962) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52479545903/job/162350431059) も成功した。

2026-12-29。手元の Linux x86-64 の自作 `tests/rtladdress` は実装前に両ゲストで解決失敗、終了 1。追加後の `tests/address-interoperation` で両列 `sizes=4 timeout=258 wake=3 preserved=1 invalid=3221225485`、終了 0。`tests/localwait.c` で混在時の登録順と各 TEB のエラー保持も確認した。ARM64 Linux 用本体のローカル検査はクロスビルドと ELF 監査。無効長の Windows での戻り値は別途照合。

2026-12-29。Linux x86-64 で `tests/installer-only`、`tests/install-dll --threads`。両ゲストとも通常構成は 3 回目の動的ロード時に CreateThread/8。専用構成は作成でき、同じ DLL の未終了スレッドを理由にアンロードを拒否した。いずれも未公開。正規の結合・終了はファイルを他 ISA から再読込できた。停止中の 4 サービスと実行中の msiserver、オプション不一致、許可のない DLL の拒否も確認。`tests/install-tenants --installer-128` と `--service-128` でそれぞれ 4 セッション同時のファイル、タイマー、共有メモリ、仮想 UDP の分離、置換 PE の拒否 4 件、スコープ交換拒否 8 件を確認。ホスト単体は deploy、scm、localwait が成功。手元での ARM64 Linux はクロスビルドと ELF 監査のみ。

`de5863b3` の手元の `tests/process-libs` が成功。`tests/native-entrypoints` は外側 274 秒の試行で途中終了したため各 PE の制限を維持して全体を再実行し完走。[同じコミットの Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52481428179/job/162356689640) で `threadcopy` は `owner=1 alias=1 wait=1 restricted=1 exited=57`。[Ubuntu x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52481428179/job/162356689586) と [Ubuntu ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52481428179/job/162356689473) の CI も成功。

2026-12-29、Linux x86-64。追加前は `rtlvectors` が両ゲストで 4 名を解決できず終了 1。追加後の `tests/vector-interoperation` は両列 `first=123 second=123 removed=6`。`tests/vectored.c` で例外と継続の取り違え拒否、`tests/lookup-faults` で ntdll の 22/40 名を確認。手元の ARM64 Linux はクロスビルドと ELF 監査。

2026-12-29、Linux x86-64。自作の `tests/many-waiters` が 5 スレッドを同じイベントに待機させて 1,500 回実行を譲る。変更前は両列で操作 7 の通信予算に達し終了 255。変更後は両列とも `waiting=5 yields=1500 total=215`、終了 0。1 回の要求の追加データはこの条件で 80 バイトから 0 バイト。実際のヘッダーと応答の通信はある。`tests/mailbox.c` で全タグ、期限の有無の全組み合わせ、未定義タグ、長さ、混在したタイマー・イベント・メッセージを確認。objects、localwait、scm の単体試験も成功。ローカル ARM64 Linux はクロスビルド、ELF 監査まで。

同じ本体で自作の pump、threads、locks の両 ISA 同時実行、`tests/interop`、`tests/process-libs`、`tests/shared`、`tests/named`、`tests/watch-pairs`、`tests/service-group`、`tests/runtime-values` に合格。サービス群とインストーラー専用の各 128 MiB 構成で 4 セッション隔離と DLL への個別許可を再試験した。

2026-12-29。Linux x86-64。`tests/cpu.c` の自作 SHLD は変更前に終了 254。変更後は左右、3 幅、即値と CL、回数 0〜255 の 3,072 条件で 1 ビットずつの計算と照合。定義範囲は x86-64 ホスト命令との比較も実施。同一レジスター、RIP 相対と即値、読取専用、`tests/negative` での LOCK 拒否も通過。ARM64 Linux はクロスビルドと監査。ライブラリや第三者の命令実装は追加していない。

2026-12-29、Linux x86-64。`tests/debug-output` は修正前に両 CPU の自作 PE が OutputDebugStringA の静的インポートで終了 255。修正後は W の動的解決、日本語、制御文字入りの ANSI 文字列、空文字列を確認し、両列とも標準出力は `debugger=0 wide=8123 ansi=5432`、標準エラーは空、終了 0。ホスト ARM64 はクロスビルドと ELF 監査。

2026-12-29。Windows Server 2025 x64 [ジョブ 162364987552](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52483896823/job/162364987552) の自作 PE で取得した 15 組の実効権限・関連付け・取消と `tests/packet-rights` の両列が Linux x86-64 で一致。`tests/objects.c` で他クライアント・古い番号・誤種別の拒否、複製、関連付け、権限 0 の照会を確認。systems、mailbox、4 セッション隔離両構成も通過。ARM64 はクロスビルド、ELF 監査。既存の自作コードと試験を更新し、依存は追加していない。

2026-12-29、Linux x86-64。`tests/native-dequeue` の自作 PE は追加前に両列で終了 1、追加後は `unchanged=1 poll=258 timer=258 posts=2 status=separate closed=1`、終了 0。`tests/lookup-faults`、`tests/wait-packets`、`tests/packet-rights`、4 セッション隔離両構成、直接システムコール拒否を再試験。手元での ARM64 ホストはクロスビルドと ELF 監査。

2026-12-29、Linux x86-64。`tests/installer-slices` の自作 DLL は Machine 中で 60 万回の排他的論理和を行い、照会した CPU を MSI に返す。当初は停止通知の照会コストでプロセスが CPU 上限に達した。専用モードでの不要な照会を除いた後、両ゲストとも初期 1 枠と 2 枠では命令数で打ち切り、状態ファイル全体が不変。8 枠指定では `MsiInstallProduct=0` で終了 0、逆の ISA でファイル再読込に成功。8 枠を使い切った意味ではない。`tests/boundary.c` は所有者、読み取り封印、番号、改ざんした消費数、再使用、超過、期限の境界を検査する。ARM64 Linux はクロスビルドと ELF 監査。

専用構成の測定手順。`tools/host && tools/unit && tests/installer-slices` の後、`tools/msi-profile --slices | tee build/msislice-profile.tsv`、`tests/msi-records --slices` を順に実行する。起動から終了までを各 3 回測る。新規ボリューム作成と別 ISA での検査は計測外。CPU 使用時間は wait4 のユーザーとシステムの合計、最大 RSS はプロセス群の合計ではない。欠損や不正な欄、重複、誤ハッシュを検出し、従来の `tools/msi-profile` の結果と別々に集計する。

2026-12-29。Linux x86-64 の [8fffe097 での専用インストーラー計測](msislice-8fffe097-local.tsv) は両列各 3 件。CPU 時間は子を含むため個々のプロセスの上限と単純比較できない。ホスト ARM64 は別の試験として扱う。`tests/cpu.c` に読み取り不可の実行ページ、同じ番地での命令変更、権限変更、2 ページ目の拒否、解放と再ロード、実際の保持範囲、DLL 数が減った後の再参照を追加。localwait、systems、arena、保護された DLL の再読み込み、直接システムコール拒否と 3 構成の 4 セッション試験も通過。新規依存なし。

補助参照の [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52488756519/job/162381291359) で `debugout` の `debugger=0 wide=8123 ansi=5432`、`rtlvectors` と `manywait` の値、`packetaccess` の 15 組が一致。`61153639` の Linux CI 両ホストも成功。日本語版 Windows 11 実測は未検証。

2026-12-29、Linux x86-64 4.19.0-gvisor。[24784463 での専用 MSI 測定](msislice-24784463-local.tsv) の CPU 時間の中央値は x64 690 ms、ARM64 540 ms。前回は 980 ms、620 ms。並行作業中の実時間は両列とも前回を上回り、時間短縮の保証には使えない。

自作 `manywait` 5 待機 1,500 回譲渡で `build/measure build/inchiki tests/manywait/x86_64.exe </dev/null` と ARM64 列を各 3 回。空照会の省略前後で実時間の中央値は x64 327.03 → 43.58 ms、ARM64 323.57 → 40.00 ms。期待値との完全一致と終了 0 を毎回検査。`tests/mailbox.c` で有限期限、追加入力元、タイマー、別プロセス、受理前の要求、信号後の応答を試験。新規依存なし。

`tests/installer-slices --usage` でオプションの誤用拒否、2 枠の制限終了、8 枠指定時の両ワーカーの計数、逆 ISA の再読込を確認。通常試験は出力追加がないことを検査する。ホスト ARM64 はクロスビルドと ELF 監査。既存の Linux 呼び出しを利用し、依存の追加はない。

2026-12-29、Linux x86-64。`tests/installer-resident` で各列の自作 DLL が 2 回のアクションを同じイベントとスレッドで接続し、終了時の DLL_PROCESS_DETACH を 1 回だけ通知。クライアントからの 2 件目を拒否し `first=0 second=170|detach=3`、終了 0、逆 ISA から内容一致。取消は `MsiInstallProduct=1602|detach=3`、終了 1、状態不変。承認ファイルの差し替え、補助スレッドによる MSI セッションの操作、保持指定なしでの生存スレッド付き解放を拒否。`tests/install-tenants --resident-128` で 4 セッション同時利用、未承認イメージ 4 件とスコープ入替 8 件の拒否に合格。手元 ARM64 ホストはクロスビルドと ELF 監査。

[Windows Server 2025 x64 補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52489025353/job/162382189609) で `ntdequeue` の出力と終了が一致。ポーリングと相対待機で出力が変わらず、2 件の取り出し、失敗通知と閉鎖済みハンドルを確認。日本語版 Windows 11 実機は未検証。

2026-12-29。Linux x86-64、`tests/scm.c` で未引受、所有者違い、無効・不足権限、停止中・実行中、解放済みを確認。`tests/install-dependencies` で自作 x64/ARM64 DLL の明示的な管理権限拒否後、診断指定時だけ 1 行で最初の拒否を返した。失敗時に両 ISA ともボリューム不変。直接システムコール、4 構成の並行 4 セッション隔離、両 PE の通常の依存関係照会、インストール、別 ISA からの再読込も合格。ARM64 本体はクロスビルドと ELF 監査。

2026-12-29。Linux x86-64。`tests/install-dependencies --peers` でクライアント・インストーラー x64 とネットワーク ARM64、およびその逆を実行。4 名を 1 件ずつ存在しない名前に変えた MSI は 1603、スコープの状態不変。正常時は 0。別 ISA から状態とファイルを再読込し、保存済みの自作サービスを起動・停止。`tests/scm.c` で所有者違いのサービス登録・応答・状態変更、別ポート待機、MSI 読み取り権限、PID、命令枠を確認。`tests/install-tenants --peers-128` は 4 セッション同時、双方向の DLL 同期、ファイル・共有メモリ・UDP 分離、未承認 PE 4 件、スコープ取り違え 8 件の拒否に合格。従来 4 構成の並行試験、直接 syscall と svc 拒否、待機・サービス・DLL 回帰も合格。ARM64 ホスト用はクロスビルドと ELF 監査。

2026-12-29。`tools/msiscmview-probe`（検査 DLL）、`tools/author-msi --catalog`（MSI）と `tests/install-dependencies --catalog` を使用。Linux x86-64 で両ゲストを実行。カタログ指定なしでは先行承認 DLL があっても管理オブジェクトを開けず失敗。明示時は実際の他プロセス PID、構成、説明、遅延なしを確認。状態照会だけのハンドルでは構成を読めず、全権指定でも実サービスの停止・起動・削除・説明の変更を拒否。各サービス名を差し替えた 4 件ずつはロールバック。正規の自作 MSI は終了 0、別 ISA からの再読込、再起動と停止に合格。`tests/scm.c` では要求、所有者、世代、マスク、状態、イメージ名、公開後の失効を検証。6 構成で各 4 セッションの並行試験、8 件ずつのスコープ入替拒否、直接 syscall と svc 拒否を確認。ARM64 ホスト用 ELF をクロスビルド・監査。

### 2026-12-29 自作 MSI の処理枠を両ホストで測定

[8fffe097](msislice-8fffe097-ci.tsv)、[24784463](msislice-24784463-ci.tsv)、[fb51b9ec](msislice-fb51b9ec-ci.tsv)、[c3280bf9](msislice-c3280bf9-ci.tsv) に GitHub Actions Linux ランナーの実測を保存。Windows 比較、ベアメタル、デスクトップ操作の測定は含まない。各版の `tools/msi-profile --slices` を実行した 2 ジョブについて、実行 ID、ジョブ ID、名前、コミット、成功を照合。ジョブ名と ID を先頭に付けたログを各コミットで `tools/msi-records ci --slices` に通した。列ごとに同一 SHA-256、全 48 回で `MsiInstallProduct=0`、終了 0、別 ISA のクライアントで再読込成功。

| コミットと Linux 実行ログ | x86-64 → x64 | x86-64 → ARM64 | ARM64 → x64 | ARM64 → ARM64 |
|---|---:|---:|---:|---:|
| 8fffe097 [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52490521866/job/162387224853) [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52490521866/job/162387224863) | 374.44 | 201.82 | 489.28 | 311.06 |
| 24784463 [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52491199230/job/162389510241) [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52491199230/job/162389510359) | 393.14 | 213.41 | 357.34 | 232.56 |
| fb51b9ec [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52492422248/job/162393627850) [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52492422248/job/162393627834) | 225.62 | 143.51 | 360.06 | 241.91 |
| c3280bf9 [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52493237526/job/162396408138) [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52493237526/job/162396407715) | 246.55 | 162.23 | 355.16 | 237.05 |

各値は稼働ホスト → ゲスト、3 回の経過時間の中央値（ms）。TSV に CPU 時間、最大 RSS、MSI ハッシュ、試行番号を保持する。共有ランナーの変動を含み、単一の変更の効果は切り分けられない。`msislice` は自作の計算負荷試験で、実製品の導入時間は別途記録する。

2026-12-29。Linux x86-64 で `tests/scm.c` のアクセス権 10 組をサービス管理オブジェクトとサービスの両方で検証。各組に対する許可外 4 ビットの個別混入、読み取りと実行の照会結果の違いを確認。ARM64 用本体はクロスビルドと ELF 監査に合格。

2026-12-29。Linux x86-64 で `tests/validate-product`。自作の x64・ARM64 用 PE で製品 ID の各 12 ケースについて、既存値、欠落、文字種、長さ、入力長の保持、出力を比較。不明なファイル処理を含む MSI は両 ISA で 50、終了 1、ボリューム不変、診断は `file-sequence`。`tests/install-sequence`、`tests/installer-choice`、`tests/installer-media` に合格。ARM64 本体はクロスビルドと ELF 監査。`tests/msipid/expected.txt` は独自試験の暫定期待値。Windows 上の比較計測を別途行う。

2026-12-29。Linux x86-64 で `tests/network-services` の自作照会 PE と共有サービス PE を x64・ARM64 の全 4 通りで実行。4 サービスに各 4 項目、権限・未対応・解放後・長さ 0/3/8・隣接領域の保持を検査。`tests/scm.c`、`tests/mailbox.c`、`tests/install-dependencies --catalog` および 6 構成のインストーラー分離試験に合格。Linux ARM64 向けはクロスビルドと ELF 監査のみ。

2026-12-29。Linux x86-64 の `tests/cpu.c` で SIB と変位を含む LEA の書換え、直後の X 取り消し、ページ末尾の NOP、次ページにまたがる即値と権限変更、同一アドレスへの別画像割当てを検査。失敗時の命令ポインター、最初の禁止アドレス、書き込み前のレジスターを個別に照合。直接 syscall・svc 拒否、サービス、6 構成のインストーラー分離試験に合格。Linux ARM64 本体はクロスビルドと ELF 監査。

2026-12-29。Linux x86-64 で `tests/service-group` の正常な起動順、制御、停止に加え、停止報告を欠く ServiceMain の終了を個別サービスと共有サービスで検知。x64 と ARM64 それぞれマーカー出力、診断、親終了 255 を確認。通常終了も `tests/control` で 4 通り合格。`cpu localwait systems mailbox scm arena`、命令・メモリ・サービス、インストーラー 6 構成で分離を確認。Linux ARM64 本体はクロスビルドと ELF 監査。

2026-12-29。Linux x86-64、`tests/installer-messages`。従来の本体ではエラーと警告が -1 になり、UI の呼び出しがなかった。修正後は自作の x64・ARM64 両 PE で静音時 0、エラーと警告の外部 UI 応答 1 と 2、フィルター時 0、番号 0 の接頭辞なしを確認。`tests/msialert/expected.txt` は暫定の独自期待値。Windows の出力は別途収集する。Linux ARM64 本体はクロスビルド・ELF 監査。インストーラー隔離 6 構成に合格。

2026-12-29。Linux x86-64 の `tests/install-assignment`。合成した両 ISA のパッケージについて両 PE から識別子、起動条件の識別子と演算子を比較。書式違反、重複指定、2 種のスコープ誤りは 255。不一致は 1625。明示の割り当てがない場合は条件 2 で 1603、保存先 SHA-256 不変、サービス未登録。両方の DLL でプロパティの書換えを拒否。正しい割り当てでは導入後に別 ISA からサービス状態 1 を照会できた。`systems mailbox scm deploy`、サービスと通知の回帰試験を実施。ARM64 本体はクロスビルドと ELF 監査。

2026-12-29。Linux x86-64 で `tests/compound.c` の 512・4096 バイトセクター、列番号と型、パラメーター、参照寿命、不正な列と更新文を確認。`tests/installer-media`、`tests/installer-database`、`tests/installer-choice`、`tests/installer-package`、`tests/installer-pick` に合格。自作 MSI のローカルと私有媒体で 8 表。Linux ARM64 はクロスビルド・ELF 監査。

[0906c63b の Windows Server 2025 測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52498788430/job/162415069758) では自作の `msipid` の mix が空、end が `21-`。従来の 12 ケース中 2 件で差がある。`msimask` で別の 16 件を独立に測定する。日本語版 Windows 11 での検証は未実施。

2026-12-29。Linux x86-64 で `tests/install-cost-phase` を実施。x64 と ARM64 の各自作 MSI で、計算後の保存先と機能・コンポーネントの状態に依存する条件を満たして登録し、反対の ISA からサービス停止状態を確認。不一致の条件、計算後のフォルダー変更は 50、不正なバージョンは 1620。失敗した組み合わせで永続領域の SHA-256 不変。割り当て、起動、製品登録、前提条件、検索、キャッシュ、サービスの回帰試験に合格。ARM64 本体はクロスビルドと ELF 監査。

2026-12-29。Linux x86-64。`tests/installer-messages` の両 ISA で計算前と途中の空値、計算後の 2 ファイルと 1 フォルダー、存在しないキー、数値フィールドとの連結、短いバッファの 234 と必要長、ディレクトリ変更後の無効化を確認。`tests/install-cost-phase` は型 51 の出力が選択済みサービスのフルパスに一致する場合のみ導入。誤った名前では 50、永続領域不変。`compound deploy systems scm mailbox` に合格。ARM64 本体はクロスビルドと静的監査。Windows の比較実行ではテスト用の合成 MSI を開くだけでインストールしない。

2026-12-29。`tests/install-cost-phase` で両 MSI を x64 と ARM64 の読み取り専用 PE で照会。プロパティ参照、ファイル参照、定数を識別。Linux x86-64 本体は d13aa0c4 と同じ。Windows Server 2025 の [ジョブ 162430143142](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52503220748/job/162430143142) では、仮想表の永続性とキー照会、自己作成の入力マスク、エラー時のフィールド 0 の長さに差があった。これらを一致と数えない。追加の `msialertfield` と `msimaskfield` は合成 MSI のみを対象に出力を比較する。

2026-12-29。Linux x86-64 の `tests/install-quiet`。両 ISA の自作 MSI で、物理行順と異なる番号順の適用、変数を受け取る後続条件、非選択シーケンスを確認。遅延操作を有効化、保存先を再指定、表数を保った未知名への変更、必須条件の不一致は各 50。スコープ内の永続領域は変更なし。正常時の登録は反対 ISA から照会。`tests/install-start` では StartServices を壊す既存試験に、名前・番号・型の出力検査を追加。製品、サービス、キャッシュ、前提条件、ディレクトリ検索、媒体、機能選択の回帰に合格。ARM64 本体はクロスビルドと静的監査。

2026-12-29。`tests/msiclientslots` の両 PE を Linux x86-64 の b658c196 相当で実行。16 項目は番号で取得不可。これは追加実装前の検査値で、Windows の結果とは別集計。

2026-12-29。Linux x86-64 の `tests/installer-choice`。合成した両 ISA の MSI を x64 と ARM64 のどちらから照会しても 0/2、1/2、2/2 を正しく判別。媒体の SHA-256 は不変。Windows Server 2025 の [ジョブ 162436674469](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52505126419/job/162436674469) で、`msifilepath` の比較対象 9 項目（計算前・途中、2 ファイル、フォルダー、不明キー、数値参照併用、短いバッファ）がローカル試験と一致。日本語 Windows 11 での一致は未確認。

2026-12-29。Windows Server 2025 x64 の [照会 1](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52508342589/job/162447435681) と [照会 2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52509038561/job/162449800395) で `tests/msiclientslots/observed.txt` の 16 項目が一致。MsiGetComponentPath A/W は 172/173、MsiQueryFeatureState A/W は 110/111。自作の MSI 実装はこれらを含む 79 件で、未実装の番号は解決しない。

Linux x86-64 で `tests/install-clients`、`tests/install-fresh`、`tests/install-selected-client`。両 ISA の自作 MSI を導入し、同一・反対 ISA の新プロセスから部品、機能、原本とサービス PE の SHA-256、選択による 2 番目のファイルの有無を確認。既存ファイルへの削除要求、不明な操作、壊した版、選択されたレジストリ削除では公開状態が変わらなかった。空フォルダーを削除後に再読込し、機能登録を保ったままキーパスの欠落を検出。別スコープからの登録照会には該当なし。`tests/deploy.c` は短い登録、重複、異なる種別、媒体キャッシュへの参照、不正な相対名を拒否。`tests/install-cache` の合算容量不足と復元を再試験した。Linux ARM64 はクロスビルドと静的監査のみ。

2026-12-29。`tools/unit` の `tests/shelllink.c` を Linux x86-64 で実行。長さ 355 バイト、SHA-256 `ccb4a93508e1c0e66012dccbb6cee1263ed2d50c219b853cd1e599d0ba5222d5`。ヘッダー、パスの両表記、境界、不正パス、短い出力先の不変性を検証。ARM64 用単体試験はクロスビルド・静的監査。`tests/reference.ps1` は自作データだけを照合後、Windows Script Host 経由で 6 項目を読み取る。対象の起動は行わない。Windows 側は追加時点で未検証。

2026-12-29。`5d158e81` の [Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52513290584/job/162464134443) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52513290584/job/162464134813) で同じ 355 バイトを Windows Script Host が読んだ。対象パス、説明、引数が不一致、作業フォルダー、アイコン、表示方法が一致。元の 6 項目一致の試験は失敗。比較値としてこの並びも記録し、互換成功に数えない。`tests/linkcheck` はこの入力を含む 5 形式について [IPersistStream::Load](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersiststream-load) と [IShellLinkW](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ishelllinkw) の結果を別に出力する。順に元の形式、[環境変数データブロック](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/2224d03c-f417-44a0-81e3-df169938ba72) を加えたもの、その優先指定、後二者から LinkInfo を外したもの。ビット 0～6 は通常パス、生パス、説明、作業先、引数、アイコン、表示。全項目一致は 127。

2026-12-29。`a9dc78d3` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52513039100/job/162463307660) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52513039100/job/162463307288) の CI が成功。部品登録と機能選択は両ホスト上の両ゲストで確認。物理ベアメタルの証明には含めない。

`tests/install-shortcuts` は Linux x86-64 上で両 ISA の自作 MSI の 4500 で 50 を再現してから実装。両方を導入でき、保存先を各 ISA で開き直してリンク 2 件のパス、引数、作業先、表示方法、サイズ、ボリューム番号、共通アイコン 1 件、元の MSI の SHA-256 を照合した。未定義のプロパティ、不正な名前、範囲外のアイコン、未知の操作で失敗し、各保存先のハッシュは不変。読み取りには自作の検査プログラムを使い、Windows シェルでの一致は別に評価する。ARM64 本体はクロスビルドと静的監査。

2026-12-29。Linux x86-64 で `tests/keywatch.c` が製品用テストキーを使い、Software 配下の列挙順、バージョン領域の保護、同名の利用者キーとの分離、Classes からの読み取りを確認。`tests/key-storage`、同 `keytimes`、`tests/watch-pairs registry` も成功。`tests/machinever` は AMD64 と ARM64 とも `10.0.26300.10253`、終了 0。新しい製品を導入した実績には含めない。

2026-12-29。`86562a1b` [Windows Server 2025 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52514475882/job/162468100918) で `linkcheck` の通常パス、raw パス、説明、作業先、引数、アイコン、表示の一致ビットは順に `124,126,127,126,127`。第 3 形式を採用。WSH は旧 355 バイトで対象が空、説明の日本語が ? に変換され引数も不一致。IShellLinkW とは別に新旧を比較する。Linux x86-64 の `tools/unit shelllink` と同じ単体検査で新形式 1,143 バイトの境界、末尾、ゼロ埋めを検査。`tests/install-shortcuts` で両ゲストが 2 本ずつ読み、両形式の対象が一致。保存後の再読込、失敗時に変更を残さない試験も通過。

2026-12-29。`4c2454ac` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52515701792/job/162472263946) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52515701792/job/162472263999) の CI が成功。両ホストで両ゲストのショートカット生成を確認。

`tests/install-registry` は手元の Linux x86-64 で両 ISA の MSI を導入し、各保存先を AMD64 と ARM64 の検査 PE から開き直して値 8 件、部品 3 件、原本キャッシュを照合した。利用者とマシンの同名値、HKCR、引数付きの値、キーだけの作成、32 ビット側への非公開、直接の書き込み拒否を確認。未割り当て、数値・バイナリ不正、範囲外、未知操作、大小文字違いの重複で保存先の SHA-256 が不変。`tests/deploy.c` は途中切れ、別ハイブへの偽装、識別子の不一致、確定直前の競合を検証。ARM64 本体はクロスビルドと静的監査のみ。

2026-12-29。`5533b937` の [Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52516960986/job/162476463816) が新しい 1,143 バイトのリンクの対象を WSH から取得した。英語版 WSH の日本語の説明と引数は依然不一致。IShellLinkW では第 3 形式の 7 項目が一致。[Linux AMD64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52516960986/job/162476463662) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52516960986/job/162476463131) の検査も成功。

2026-12-29。Linux x86-64 で `tests/archive-input`、`tests/archive-member`、`tests/bundle-record` が成功。自作 MSI の通常・ミニストリーム、不正な範囲、別名、途中まで一致する不正な入力、同一媒体の重複を検査。ARM64 向け読み取りツールはクロスビルドと静的監査のみ。

2026-12-29。Linux x86-64 で `tests/codewindow.c` の不正な RX 範囲、境界をまたぐ断片、最後の 1 バイト、ゼロ領域併用を検査。`tests/inspect-paged` は各 29,363,712 バイトの自作 AMD64 / ARM64 PE を自作 MSI から保存、別の両 ISA の読取用 PE で検査した。大容量向けの旧上限で拒否、新検査でそれぞれ Machine 8664 / aa64 を確認。検査後のボリューム SHA-256 は不変。`tests/install-long --large` の両 ISA のサービスとインストーラーの 4 通りでインストール、改変拒否、起動と停止が成功。`tests/large-image`、文字変換、例外、ボリュームの単体試験も通過。ARM64 本体はクロスビルドと静的監査。新しい 28 MiB のプログラム自体の実行はここには含めない。

2026-12-29。レジストリ書き込みを含む `06e85774` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52518550432/job/162481836362) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52518550432/job/162481836774) の CI が成功。

2026-12-29。`tools/host && tools/unit && tests/run-paged`。本体 SHA-256 `6d1c4703a49e6e90d274263fcf89276552700ecbaf7cfbd04c0b7b42933f3ad2`、試験用 PE は `68aed4b8` の `tests/pagedimage/SHA256SUMS` と同一。`build/measure` の単発実測。ゲスト IP 通信は外部に接続しない。

| Linux 実行環境 | PE | 方式 | 標準出力 | 終了 | 経過 ns | ピーク KiB | CPU µs |
|---|---|---|---|---:|---:|---:|---:|
| x86-64 | AMD64 | 命令解釈 | `paged 144` | 0 | 216184830 | 28652 | 230000 |
| x86-64 | ARM64 | 命令解釈 | `paged 144` | 0 | 296275670 | 28652 | 290000 |
| ARM64 | AMD64 | 未検証 | | | | | |
| ARM64 | ARM64 | 未検証 | | | | | |

両 PE とも前・中 2 か所・後の関数を実行。書き換え可能な入力、複数リンク、シンボリックリンク、範囲外サイズ、書き込み可能なコード、欠落した表、混在 Machine、区間内の syscall / svc を拒否した。`tests/codewindow.c` は読み取り先の所有者違い、重複、ずれ変更、不正な長さ、読み取り専用ページへの書き込み、非連続の境界も検査。`tests/inspect-paged`、`tests/large-image`、`tests/install-long --large`、`tests/install-product` と `tests/character-types` が成功。ARM64 向け本体のクロスビルドと静的監査を実施。

`68aed4b8` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52522898475/job/162496557516) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52522898475/job/162496557679) で両形式の大容量 PE の検査が成功。CI 全体は後段の `tools/nls-usage` が旧宣言を探して失敗。比較用ビルドを更新し、変換と部分列検索の独立バッファーを追加する形にした。`09e9f2db` 本体で `tools/nls-usage` と `tests/nls-records` を実行、40 件を確認。x86-64 の BSS は通常 1,756,916 バイト、比較用 2,215,684 バイト。実行プロセスが別途確保する文字変換用 256 KiB はどちらも BSS に含まれない。

2026-12-29。`tools/host && tests/app-settings` が Linux x86-64 で AMD64 / ARM64 とも成功。`tests/appsettings/SHA256SUMS` の PE は `eb5c859a` と同一。対応 OS、DPI 宣言の優先順、共通コントロール、誤った名前空間・署名識別子・版の拒否を確認。[Windows Server 2025 x64 の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52525270761/job/162504653821) は `major=10 aware=1 context=2 v2=1 v1=0 controls=6.16.10586.2 malformed=2147942487`、終了 0。OS ビルドからの推測をこの観測値に修正し、両 PE を再試験した。対象の日本語版 Windows 11 での照合は未検証。

`09e9f2db` の `tests/run-paged` の追試。ゲストの SHA-256 は `tests/pagedimage/SHA256SUMS`、全件でインタープリターを使い `paged 144`、終了 0。[x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52524141333/job/162500791925) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52524141333/job/162500792087) は GitHub の Linux ランナーで、ベアメタルは未検証。後続の NLS 測定でジョブ全体は失敗した。修正後の [`eb5c859a`](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52525270761) で Linux 両ジョブが成功。

| Linux ランナー | PE | 経過 ns | ピーク KiB | CPU µs |
|---|---|---:|---:|---:|
| x86-64 | AMD64 | 36569366 | 21852 | 37557 |
| x86-64 | ARM64 | 45929386 | 21808 | 41182 |
| ARM64 | AMD64 | 23630290 | 21856 | 27561 |
| ARM64 | ARM64 | 23637602 | 21804 | 27264 |

2026-12-29。`tools/host && tests/install-program`、`tools/unit deploy`。自作 MSI は `tests/msiprogram/PACKAGES.sha256` と `tests/msibare/PACKAGES.sha256`。同じ `tests/pagedimage/SHA256SUMS` の 29,363,712 バイトの PE を使用。Linux x86-64 の本体 `cb05433b8f60f34d03bd8f57f65ef88db321e6c0a91a5e6ce9befe4b41262b6a` でゲスト AMD64 / ARM64 の各 2 種類が `paged 144MsiInstallProduct=0`、終了 0。サービスホストと再照会は反対 ISA。パス、引数、種類、引用、割り当て、長さ、ダイジェスト、重複指定等の 12 異常系ごとに先頭 256 KiB の公開状態が不変。再オープン時にサービスが停止状態であることを確認した。実行環境は Linux コンテナ。ARM64 向け本体は遅延 EXE 許可を追加した時点でクロスビルドと静的監査。ARM64 実機と Windows での当該 MSI の実行は未検証。

2026-12-29。`tools/host && tools/unit arena vectored && tests/guest-stacks && tests/resume-faults`。Linux x86-64 で同一の `tests/gueststack/SHA256SUMS` の AMD64 / ARM64 PE を実行。修正前は両方とも `exception stack` で終了 255、修正後は両方とも `resumed=2` で終了 0。64 KiB と 5 MiB の予約でシステムスタックの照会、例外ハンドラーの引数、継続と解放を確認。`--args private` は別予約への復帰を拒否し、出力なし、終了 255。`arena` で隣接予約、読み取り専用、ガード、未コミット、未使用領域の分割とゼロ初期化も試験した。本体 SHA-256 `39f82b7d9eeb104585fd92bb45485eeb160899b99c587defe90a1de149d09b1b`。ARM64 向け本体はクロスビルド、静的監査まで。

2026-12-29。`tools/host && tests/install-environment` と `tools/unit` 内の `envunit`、`deploy`、`volumeimage`。本体 `af9cc4ddb204c13a6b4697527b7da0718d317652be0f33462b20624857fa41e5`。Linux x86-64 上で自作 MSI `tests/msienvpath/PACKAGES.sha256` の両版をインストールし、それぞれ AMD64 / ARM64 のプロセスで再読込に成功した。Path の照会、ローカル変更、機械レジストリへの書き込み拒否、別スコープの初期値、既存の 8 値と 3 コンポーネントを確認。形式不正・対象外・区切り・未知のディレクトリ・未知のアクションの各試験でボリューム全体のハッシュが不変。ARM64 向け本体はクロスビルドと静的監査まで。ゲストの参照コードは `tests/msienvpath/SHA256SUMS` で固定した。

`c17d5907` の両 Linux CI は `tests/mailbox.c` のローカル試験用フラグとインストーラーの許可情報の名前衝突でコンパイルに失敗した。メールボックス側の名前を変更し、同じ配送条件を再試験した。

2026-12-29。Linux x86-64 上で `tools/host && tests/startup-slices` と `tools/unit` の boundary を実施。本体 SHA-256 `81cbf0e3673cc1d654f0abf5bae5df6b8c6cf4fa8d5fa13884723ac3ec99deeb`。自作の同一 PE（`tests/slicework/SHA256SUMS`）の AMD64 / ARM64 版とも既定と 2 区間では上限停止、3 区間で出力 `loops=1200000`、終了 0。長いループは 8 区間で上限停止。初期値・重複・範囲外の入力、別プロセスによる要求、再送、期限超過も拒否した。

2026-12-29。`tools/unit` の compound でスキーマ領域の不変性、UTF-8 の補助文字、未検証時の拒否、重複、不正な符号化と容量の境界を検証。Linux x86-64 で両 ISA の `tests/install-environment`、`tests/install-program`、`tests/startup-slices`、`tests/installer-slices`、`tests/install-tenants` の 128 MiB の各構成に合格。ARM64 向け本体はクロスビルドと静的監査まで。

2026-12-29。`4581dacb` の両 Linux CI は `tests/large-image` で不正なリソース長の診断前にワーカーがシグナル 11 で停止。Linux x86-64 でスタックを 240 KiB にすると同じ現象を再現した。変更前の LLVM 18.1.3 `-O2 -fstack-usage` で `validate_resources` は 262232 バイト。修正後の本体 `7882408e2b59ae6fbe7792be7ed02850e31e2a81d5ae921e257482f4ae0525d1` は `tools/host && tests/large-image && tests/negative && tests/app-settings` に合格。AMD64 / ARM64 の両 PE でこの低い上限でも理由付きの拒否、リソースの境界と 2 バイトずれた名前の拒否を確認。ARM64 向けは本体のクロスビルドと静的監査まで。

2026-12-29。Linux x86-64、本体 `09c99d1c7c79beb7ecd985aa616df1533148ec612902e7eb312766163f8d5a5e`。`tools/host && tests/startup-memory && tests/guest-stacks && tests/run-paged && tests/large-image`。自作の `tests/startuppages/SHA256SUMS` の両 ISA で 32 MiB を予約・コミットし、既定枠では上限で停止、3 区間の指定で 1024 ページを往復照合。再コミット後はすべてゼロ、出力 `pages=1024`、終了 0。1025 ページは出力なし、終了 255。`tools/unit` の arena で通常領域とイメージの分離、解放後の再使用、両端の境界も検証。ARM64 本体はクロスビルドと静的監査まで。

2026-12-29。Linux x86-64、本体 `c4c746045544834354292979ba747cea57f383e97a6aca7de15073604f8468a0`。`tools/host && tests/install-scheduled && tests/install-assignment && tests/install-program`。両 ISA で不明なエクスポート 127、重複 50 はボリューム全体の一致を確認。ゲスト DLL 内のエラー 1603、キャンセル 1602 は公開スロット 2 個のハッシュと、別 ISA の新規プロセスでサービスが見つからないことを確認した。作業領域には未公開の CAB ページが残り得る。成功時はデータの保存、言語 1041、モード、参照の制限を DLL 内で検査し、別 ISA のプロセスで停止中の新規サービスを確認した。初回に試験用 DLL 同士の優先ベースが衝突したため再配置を必要とするデータ参照を追加し、テストの製品 GUID をサービス用に合わせた。`tests/msischeduled/{SHA256SUMS,PACKAGES.sha256}` で固定。ARM64 本体はクロスビルドと静的監査まで。

2026-12-29。Linux x86-64、本体 `288eb63396d1d78712fbca9f92eb370047568eed16e73cbbc61b030e1e86b1ef`。`tools/host && tests/file-hints && tests/installer-linkage && tests/startup-memory && tests/large-image`、および arena、systems で両 ISA の自作入力を確認した。`tests/filehints/SHA256SUMS` の PE は通常ファイルの 6 通りの読み出し、共有違反、書き込み拒否、不正な組み合わせと機器名を検証。`8263bb52` の両 Linux CI で起きた順序数の比較失敗は修正後に再現せず。ARM64 向けはクロスビルドと静的監査まで。

2026-12-29。`tools/host && tests/install-publication && tests/install-clients && tests/install-scheduled`。Linux x86-64、本体 `f52e565abb40d336c6f951e3472dc9cbec71edfcbf94c6148d734c201273128a`。`tests/msipublish/PACKAGES.sha256` の両 MSI で製品公開と別 ISA での再読込、別スコープでの不在を確認。製品識別子あり、機能の公開漏れ、削除対象あり、実行後の変更、未知の手順、不正な条件は公開前に停止し、ファイル全体のハッシュが一致。ARM64 向け本体はクロスビルドと静的監査まで。

2026-12-29。Linux x86-64、`tools/host && tests/private-transfers && tests/file-hints && tests/startup-memory`。本体 `cfa83113c7c79193814d9a5f28f6a0c314c8462874d7e49a6ff569fe761fa606`。自作 PE の SHA は `tests/{splitpair,openattrs}/SHA256SUMS`。異なる順に確保したページ境界で 16 バイトの読み書き、作成後の属性と保存内容の異種 ISA 再読込、属性解除と削除を両方向で確認。`tests/arena.c`、直接の syscall と SVC の拒否、セッション隔離の回帰試験も成功。物理 ARM64、Windows 11 日本語版での同一試験は未検証。

2026-12-29。Linux x86-64、本体 `5d7319aee01fc79e789e49a08a3c1650b8f6fdbcafbbaa6df4acfddea999d915`。`tools/host && tests/install-option && tests/install-scheduled && tests/install-publication`。両 ISA で二項目の許可と A/W の取消、逆順・重複・値の改変・第三項目の拒否、解決可能な条件、未確定と構文違反での中止、公開ディスク全体の不変性を確認。`tests/deploy.c` では要求境界の上下も検査。Linux ARM64 向けはクロスビルドと静的監査。実機と日本語 Windows 11 は未検証。

2026-12-29、Linux x86-64、`d47354e3d7eb2f99f69a26504dfeff90a658c1ea453530c23efec04b134f1673`。`tools/author-msi --start-scheduled` で作る自作 MSI と `tests/install-start-peers` で x64 と ARM64 のサービス各々を逆 ISA の依存サービス群と起動、停止、別起動での再読込まで確認。遅延処理の中止 1602、別イメージ 1603、許可外のプログラム 1625 で先頭の公開状態が不変。分離後の停止先の誤りと、完了キュー増大による大型 PE のメモリ不足を修正。`tests/run-paged`、`tests/install-start`、`tests/install-scheduled`、`tests/install-program`、`tests/private-transfers` とセッション分離試験を再実行。Linux ARM64 はクロスビルドのみ。

2026-12-29。`ec571c60` の Linux CI 両方が終了値 228。処理枠を子ウィンドウ番号の間隔にも使ったため、末尾で一世代分に満たない余りが生じた。画面の上限を固定し、番号領域が世代単位で割り切れることをコンパイル時にも検証。Linux x86-64 で `classunit`、`compose`、`transient`、`groupdesk`、`drawlist` を再ビルドして全て通過。

2026-12-29。Windows Server 2025 x64 [参照ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52544720820/job/162571317740) で `tests/sspicatalog` を実行。`Negotiate=1/9/48256/8928179 NTLM=1/10/2888/42478391 Kerberos=1/16/48000/42941375 unknown=2148074245` を取得。Linux x86-64、`eaa62344b0f6a43600a521f709583585bb9f4b46af4e3ebabecb4063fcb438dd` で `tests/security-catalog` の両 ISA がこの出力と一致。別試験で A/W 列挙、未知名、内部ポインター、二重解放、資格情報を発行しないことを確認。大型 PE、インストール、分離試験も通過。Linux ARM64 は手元でクロスビルドのみ。

2026-12-29。`744ff09d` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52549829177/job/162588961090)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52549829177/job/162588961325)、[Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52549829177/job/162588960698) は成功。サーバーとクラウド CI の結果で、日本語版 Windows 11 とベアメタルは未検証。

`tests/msi-permission-rows` は Linux x86-64、`eaa62344b0f6a43600a521f709583585bb9f4b46af4e3ebabecb4063fcb438dd` で x64 と ARM64 の自作 MSI を両方の PE から問い合わせ、サービス、フォルダー、ファイル、無効な条件の 4 行を確認。読み取り試験単独ではアクセス制御を合格としない。

2026-12-29。`592e0a6d726f5fac47ce48d24b837811226ac9f002b6a05fd3bc460eba517f2c`、Linux x86-64 コンテナ。`tools/author-msi --start-program` と `tests/install-coupled`。自作の 26,742,784 バイトのサービス、29,363,712 バイトの遅延 EXE、DLL を含む同じ MSI の導入を x64、ARM64 の各ゲストで行い、逆 ISA の通信担当と共に `paged 144VDRLPSX`、終了 0、再読込でサービス停止を確認した。誤った名前、承認したハッシュとの不一致、ホストパスの混入を拒否し、公開済みの状態を維持した。サービス、インストーラー、分割実行、常駐、複数プロセス、カタログの権限拒否試験も通過。Linux ARM64 向けはローカルでクロスビルドと監査のみ。日本語 Windows 11、実機での同時利用、実運用時の隔離は未検証。

2026-12-29。Linux x86-64 コンテナ、`7894c79db5fb378d9fa3aca6376bbb33189be59546a80b8e8ad737c5653c23f5`。`tools/author-msi --permissions` と `tests/install-permissions` で x64 / ARM64 の合成 MSI を導入。双方で壊れた SDDL と重複設定を 1603 で拒否、保存状態のハッシュ不変を確認した。正常時は 0 となり、別のプロセスから両 ISA で `system=1 protected=1 set=5 create=5 status=1 config=5 stop=5` を得た。逆 ISA の PE を `GuestApp\My Tools\probe.exe` に保存し、再読込と起動にも成功。絶対名、親階層、空の階層、デバイス名等 7 種の指定を拒否。`tools/unit` のうち `scm`、`deploy` は継承、監査、境界、既存対象、重複を検査した。

Linux ARM64 の `f0a2dfc8e87e8246d9785c48d3dd02e60ee44d4c86087e8d509dbd86ded3e236` は手元でクロスビルドと監査。ARM64 実機と日本語版 Windows 11 の一致は未検証。

2026-12-29 の回帰確認。`64b98a1b` の大型サービスと遅延 EXE の同時検査は GitHub Actions の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52555778435/job/162609701226) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52555778435/job/162609700134) で成功。クラウド CI の自作 MSI の結果である。別の [Windows 11 ARM64 参照ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52544720820/job/162571317324) でも自作 SSPI 照会 PE の Negotiate、NTLM、Kerberos を確認した。

`6e38baf3` の [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52557779030/job/162616698291) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52557779030/job/162616698740) は既存の `tests/install-tray` で失敗。複数階層対応後も `A\B` を構文違反として検査していた。存在しない相対名は未承認 PE として拒否し、空の階層と親参照を構文違反として拒否する検査に改めた。ローカル x86-64 で同じ実行ファイルを用いて、改ざん拒否と状態不変を含む全組み合わせが再度成功した。

2026-12-29。Linux x86-64 コンテナ、`40914ec73cf50d492ddde13c8cb555f31017c93f7a43d573536e1e6787adceb7`。`tools/author-msi --package-tree`、`tests/install-permissions --package-tree` で同じ配置先の別名、長いディレクトリ、レジストリ、ショートカット、アイコン、アクセス権付きサービスをまとめた自作 MSI の両 ISA を検査。逆 ISA から登録値、元 MSI の SHA-256、権限、サービス状態を再照会し、追加の PE の保存と起動に成功。`tests/deploy.c` は長い名前 22 件を NT の 2 往復で重複なく取得し、ACL 合計、登録記録の境界と別送信者の拒否も確認。Linux ARM64 は `18731786667e849c1413509ba517cb7f52ff5a064f4926810d774adc31d7c655` のクロスビルドと監査のみ。

2026-12-29。Linux x86-64、`85e1e214404b333713f45c0cfa67cd376392bac38df6f509c6da4bbb0bd8b041`。`tools/author-msi --listed-product` と `tests/install-permissions --listed-product` で x64 と ARM64 の自作 MSI を導入し、別起動した両 ISA から全長 64 文字以上のキー、相対オープン、列挙、製品情報、アイコン参照、変更不可と削除コマンド、書込拒否 5 を確認。既存の非表示用 2 パッケージと新規導入前は一覧 0。再読込でハッシュ、権限、ショートカット、登録値も検査した。

Linux ARM64 向け `59e11ce04c2ba4e75512028ad7ce7e7c439dd4af8b1b5e14a96fae7d76adc0d3` はクロスビルドと監査のみ。権限、複数プロセス、サービス起動、日付、キー通知、インストール済みトレイの改ざん拒否を Linux x86-64 で確認した。

### 2026-12-29 自動継承済みの保護 DACL

Linux x86-64 上のコンテナ、インタープリター。本体 `bd1650e67a3a7def2bfde77b25b4249a4c1c9de76c94ca33b751415b8034ff01`。`tests/install-permissions --inherited-product` で AMD64 と ARM64 の自作 MSI を導入、各状態を両 ISA の PE と新しいディレクトリに格納した PE で再検査。保護付きファイルは `0x9404`、既存の `--listed-product` は `0x9004`。ACL 変更、無許可作成、サービス設定・停止は 5。`AR` への置換時は 50、壊れたマスクや重複時は 1603 で全ディスクのハッシュ不変。`tests/deploy.c` で親と子孫の制御語、SACL ビット拒否も検査。`tests/msi-permission-rows` は両方の読取 PE で自己相対記述子の制御語を確認する。
Linux ARM64 向け `185705140622d2b12f7611a7f0166b34f30f08f7378b06d7dc496710ac444fab` はクロスビルドと監査のみ。日本語 Windows 実機との照合は未検証。

2026-12-29。Linux x86-64 の本体 `4aba589b65a4dc0c26ebb22ade6f998286d7628f71b02c6788d61b53e94f7fad`。`tests/install-coupled` はサービス名不一致で `prepare` の 193、`tests/install-scheduled` は遅延 DLL の 1602 と 1603、正常時はエラー行なし。AMD64、ARM64 の自作 PE で確認した。並行ビルド中の `tests/isolation` は最初に実 FD 試験の終了を確認できず、同一バイナリで当該試験を含む一連の試験を再実行し 70 ポリシーと他セッションへのアクセス拒否を確認。原因は未確定。Linux ARM64 へのクロスビルドと監査は `c282b37879e863a0f31bb11def408a28aa195f20467167a0270f46f097e7963e`。

2026-12-29。Linux x86-64 上の自作試験。保存ページ 4096 枚（256 MiB）を読む単独の比較で 4、8、16 バイト単位の順に実装を切り替え、各 4 回の CPU 時間の中央値は 200、145、100 ms。コンテナ上の短い局所測定。全体の短縮率には換算しない。`tests/deploy.c` で異なる 16 通りのアドレス、シリアル、ページ番号をビット単位の実装と比較し、末尾 1 ビットの破損も検出した。

途中版では小さな MSI の報告が 4 行から 6 行になり、`tests/install-dependencies --catalog` と `--peers` で検出した。大容量の場合だけ進捗を出すようにして元の試験を維持した。作業表拡張だけの途中版では `tests/install-coupled` の大きな EXE が ENOMEM で止まった。レジストリの下書きの寿命を短縮した本体 `26f691935636ccd9bb10f9a1088804902c621b859d261c805391d31bf578f7ba` で両 ISA の起動、終了、ピン不一致拒否と再読込に合格した。

### 2026-12-29 大容量 MSI の保存と再読込

Linux x86-64（コンテナ）、本体 `752b6f55145367d07565ae45bc0028df9c41b92c511dd5dbd324196810dd82db`。`tools/host`、`tools/unit`、`tools/author-msi --cache-start`、`tests/install-coupled --cache-start`。外部通信なし。自作の 5 役が全員終了 0、標準出力 `paged 144VDRLPSX`。表の時間は `--install-usage` によるセッション開始基準。保存完了までの経過、仲介終了直前までの経過と同プロセスの累積 CPU。最終的な状態を再読込し、読み取り専用のホスト検査で境界ページも含めて CRC とキャッシュ全 171966464 バイトを元の MSI と照合した。ゲストに許可した読み取り量は変えていない。

| ホスト | インストール対象 | 別の確認 PE | 保存完了 ms | 終了直前 ms | 仲介 CPU ms | 結果 |
|---|---|---|---:|---:|---:|---|
| x86-64 | AMD64 | ARM64 | 4201.13 | 12784.62 | 900 | 一致 |
| x86-64 | ARM64 | AMD64 | 4218.52 | 12913.35 | 920 | 一致 |
| ARM64 | 両 ISA | | | | | 手元ではクロスビルドと ELF 監査のみ |

ARM64 用 ELF `1be6d2954212b89551b6b06f50931408ddda994c4e4e17ee901bcb914e990427`。Windows 参照環境でのこの自作大容量 MSI のインストールは未検証。手元では 17 組のホスト単体試験、実 fd の読み書き制限、誤ったボリューム割当、4 セッション同時試験、既存のサービス / MSI / 権限の回帰試験にも合格。補助プロセスを含むセッション全体のピークメモリや実機の性能は未測定。

### 2026-12-29 大容量 MSI の Linux CI

`c58c1d43`、[実行 52574677405](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52574677405)。`tools/check` 経由で `tests/install-coupled --cache-start` と `tests/isolation` を実行した。両ジョブのログで同じ 2 件の媒体ハッシュの照合、登録・サービスの照会、実行ファイルの SHA-256、元の MSI と 164 MiB のキャッシュの全バイト一致、全ページ CRC と専用 fd 制限の検査を確認した。いずれもホスト型の ELF 内の各 ISA のインタープリターで実行している。

| CI の Linux ホスト | AMD64 自作 MSI | ARM64 自作 MSI |
|---|---|---|
| [x86-64 / 7.0.0-1018-aws](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52574677405/job/162675584949) | 合格 | 合格 |
| [AArch64 / 7.0.0-1020-azure](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52574677405/job/162675584878) | 合格 | 合格 |

CI の VM で確認した。ベアメタル実機での確認、日本語版 Windows 11 の参照結果、実製品のインストール、顧客用の隔離保証は含めない。

手元の x86-64 で同日の `72145a2c9bfa1eb0c7f0925b06ae8fa577f57521e933aaeb0da11355632db52c` を使用。両ゲストで 164 MiB の試験と再読込、実 fd、4 セッション、通常の導入と起動が合格。並列実行時の `tests/installer-linkage` が ARM64 PE の検査中に一度停止した。原因未確定。同一 ELF で当該スクリプトを先頭から再実行し、両 ISA の不正なインポートを含めて合格した。ARM64 用 ELF `384b36edc8187dbab874ff2802b76bb6d0575037df1eaef97aa8bc39c691592a` はクロスビルドと監査のみ。

Linux x86-64、手元の `dc08a72b98899ccbfb15ace069ca900a961da454f66eb1ef440aeeb5fb6bfce7`、自作の `tests/install-coupled --cache-start`。x64 と ARM64 の順に保存準備までの仲介 CPU は 130 ms、100 ms、終了直前は 700 ms、770 ms。登録状態、他方の ISA からのサービスと PE ハッシュ検査、ホストによる全キャッシュ比較に成功した。並列試験時の 1 回の値で性能保証には使わない。ARM64 用 ELF `d76b0c8f8f7d4387a6635fd44871c2d10b42ab7b64bbbebc89f3f8a02ea5a316` はここではクロスビルドと監査のみ。

2026-12-29。`tools/unit` 後に `build/mszip --profile`。各行の値は反復パターン中のリテラル数（0 は非圧縮）、入力ブロック長、合計出力バイト数、ホストプロセス CPU 時間 ns。自作の 32 KiB の入力パターンを各 3200 回展開して結果と辞書も確認する。Linux x86-64 の同じ環境で変更前後の `src/mszip.h` を切り替えた 3 回ずつの局所試験で、非圧縮 100 MiB の中央値は 190 ms から 10 ms になった。粗い CPU 計測で、圧縮ブロックや実製品には外挿しない。通常の `build/mszip` は時間で合否を決めず、0〜19 バイトの非圧縮と固定符号の連続、切り詰め、不正な長さ、余剰バイトも検査する。

2026-12-29。ローカル Linux x86-64 用 ELF `160898620d8e0ab229b7d827689a06067c673caeaf4458449cbdd7d1f3b6f3ca`。自作の `tests/install-coupled --cache-start` は x64 と ARM64 の両方で 164 MiB の元の媒体と全キャッシュ、CRC が一致。仲介の最後の CPU 計測は順に 810 ms、840 ms、インストーラーの最大 RSS は 12388 KiB、13276 KiB。17 単体試験、実 fd と 4 セッションを含む隔離と導入の回帰試験を実施。並列実行中に `tests/installer-linkage` が終了値 137 で中断した。原因未確定。同じ本体で当該試験から再試行し合格した。ARM64 用 `6a4c5b2b3de978dd2d31ea790fabcb5ca17ef3137f78e57bd0ab251ecea71d43` はクロスビルドと監査を確認した。

2026-12-29。Linux x86-64 用 `781bd1297df9cfb6ac9a23b522acec2a47e68bb19a286741b60f0372d1b1f44d`。自作 164 MiB の全バイトと CRC、サービスの照会、隔離とインストールの回帰を確認した。x64、ARM64 ゲストの順で仲介の最終 CPU 計測 590、890 ms、インストーラー最大 RSS 14256、12700 KiB。並列実行で `tests/isolation` が環境の消去検査の次で一度中断し、同じバイナリで実 fd 試験を含む同スクリプトの先頭から再実行して合格した。中断の原因未確定。ARM64 用 `b0bf827b04dc5cfdb7125f0b5d8d4080bb0e03fcbfbed49ed2407da89647ef2f` はクロスビルドと監査のみ。

この変更単独の Linux x86-64 用 `70d3358d23a33253396598a4eab31424b66b57c9866d9078d4ffdace755a02dc` では `build/compound` と 164 MiB の自作 x64 MSI が成功した。自作 ARM64 MSI は 128 KiB の私有マッピングで `ENOMEM` となった。単独の版では製品を実行していない。

2026-12-29。配列移動後の Linux x86-64 用 `8e5ccc48b76140641ce72ac1db373ac36122a0f984d0765ceefe74ed89f526d8` と `build/menuunit`、`build/compound`、ほか 16 単体試験。`tests/install-coupled --cache-start` は両 ISA の元の媒体、全キャッシュ、CRC が一致した。x64、ARM64 の順に仲介の最終 CPU 計測 620、840 ms。インストーラー最大 RSS は 13508、12728 KiB。経過時間 27.27、11.43 秒。並列実行時の単発であり、最初のゲストは 30 秒の期限に近い。ARM64 ホスト向け `6ef3fa6cf902d262249a7fc0eb5325fe4218cf009a9b326f32bb33051bf36be8` はここではクロスビルドと監査のみ。

2026-12-29。`b42f1c2a9edcacc153c02c72824d04a69e43b5833a92482cb799ec2bb00c0ee0`、手元の Linux x86-64。自作 `tests/install-coupled --cache-start` は x64、ARM64 とも元の 164 MiB、全 CRC、サービス照会に合格。保存準備までのメタデータは順に 229 回 20738 バイト、230 回 20742 バイト。仲介の最終 CPU は 840 ms、890 ms。インストーラー最大 RSS は 13376 KiB、14016 KiB。17 単体試験、実 fd、顧客を分けた 4 セッションとインストールの回帰も確認した。ARM64 用 `84f145ae1ffd7e4fc174180a9f2c379e25ba8ab2fbc76c21a2b9b3654444cf3f` はクロスビルドと監査のみ。

2026-12-29。手元の Linux x86-64 用 `39d78b7ad8b2b86a3db15db668a4046353d31f8cf55d9b8d958956a81c30ecef`。自作 `tests/install-coupled --cache-start` では x64、ARM64 両方で 164 MiB の全キャッシュ、各 CRC とファイルの検査を通過。仲介の最終 CPU 計測 920、890 ms、インストーラー最大 RSS 13384、14068 KiB。実 fd の試験で環境の消去を確認した直後に並列試験が一度中断。同じ版の `tests/isolation` とバイナリで先頭からやり直し、ファイルとパイプ、セッションの隔離を含めて合格。原因は未確定。他の単体試験とインストールの回帰も合格。ARM64 用 `3f478436206295b9651fad25080f0de2da1d65bd6b52ab2cc8692eb70659e83f` はクロスビルドと監査のみ。

2026-12-29。手元の Linux x86-64 用 `8b7ca3f106e475285e7a9856a88cd98120f97548016130f7a808a3e72f2a64bd` で `tests/isolation`、`build/boundary --zip-fds`、`build/mszip`、`build/lzx`、導入の回帰と `tests/install-coupled --cache-start`。実 fd の権限、開始前のキャンセル、複数組の正常転送、不正な件数と破損ブロックの拒否、親の切り離し、子の回収、サービスとファイルの検査、164 MiB の原本との全バイト一致と全 CRC を確認。並列試験中の 1 回。ARM64 用 `12546c12339ffb056ec7e34dad01f420027b9d368456b9d37e6315b504cd91ed` はクロスビルドと監査のみ。

| 自作ゲスト | 仲介の最終 CPU ms | インストーラー CPU ms | 同最大 RSS KiB | 展開担当 CPU ms | 同最大 RSS KiB | 終了直前の経過秒 |
|---|---:|---:|---:|---:|---:|---:|
| x64 | 780 | 150 | 12984 | 80 | 4336 | 14.97 |
| ARM64 | 620 | 130 | 14464 | 50 | 4896 | 20.28 |

### 2026-12-30 コンソールの再実行と C ランタイム

`cda87dac` の [手元の全 176 記録](console-cda87dac-local.tsv) は Linux x86-64 で、各ゲスト 88 回。`source tools/workspace-env` と `tools/host && tools/unit` の後、`tools/cell x86_64 aarch64` と `tools/cell x86_64 x86_64`、`tests/negative` を実行できる。各列 4 種の最適化で同じ固定 PE を使用した。ABC は出力 198・終了 198、zzzz は 488・237。手元の CPU 表示は GenuineIntel、family 6、model 85、名称 unknown。物理ホストは未確認。binfmt の表は公開されず、ホストと ELF の ISA の照合を実施した。

次の変更で `tools/host && tests/universal` を追加。変更前の `tests/ucrtdll` は両ゲストでロード確認の終了値 1。自作 PE には [DLL の識別](../tests/ucrtdll/client.c)、[ヒープの再割当とスレッド別のエラー](../tests/ucrtheap/client.c)、[日本語・ゼロを含むバイト列・アクセス可能なページの末尾](../tests/ucrttext/client.c) の試験がある。`expected.txt` は実装の試験用の期待値。Windows での実測値とは分ける。Linux 専用の追加試験は乗算のオーバーフローと異なる CRT での解放を検査する。最初の合計試験は引き続き CRT 不要。

同日の Linux x86-64 で `tools/host` の最適化版に対して 3 組 6 本を実行。各組の x64 と ARM64 は全 96 ワードが一致。Linux 専用の 2 条件も両 ISA で通過した。物理 ARM64、日本語 Windows 11 は未検証。

### C の起動引数と 2 プロセスの環境

2026-12-30。Linux x86-64 で [検査](../tests/universal) を拡張。引数の 30 項目、環境の 44 項目を同一の x64・ARM64 PE の各組で比較した。日英混在の引数、空の文字列、引用符、UTF-16 のサロゲートペア、最初の環境の保持、短い出力バッファ、独立した複製、削除を含む。両方の起動順で名前付きイベントを介して待ち合わせた後、それぞれの Win32 と CRT から同名の変数の異なる値を読み戻し、終了値 0。これは 1 セッション内の 2 プロセスの試験であり、他の顧客からの隔離は別に判定する。

[最初の参照試行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52653533621) の Windows Server 2025 はファイルシステム判定を先頭で実施する前提の検査で停止した。`volnames` を最初に戻し、順序を Linux の検査にも追加。ここでの Windows 比較は未確定。

### UCRT の標準パイプと可変長引数

2026-12-30。[前回の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52653533621) の Linux x86-64 と Linux AArch64 は同じ ucrtdll、ucrtheap、ucrttext の各組で合格。両 Windows ジョブは参照試験の順序検査で停止した。

Linux x86-64 で `tools/host && tests/universal`。新しい [ucrtio](../tests/ucrtio) はパイプへ 19 バイトを送って閉じ、x64 と ARM64 で [出力 57 バイト](../tests/ucrtio/output.hex) と [91 項目](../tests/ucrtio/expected.txt) が一致、終了値は 0。最初の試験案は記録領域を超えて両方とも終了値 97 となり、記述子とハンドルの固定条件を PE 内で直接照合するよう改訂した。さらに毎回生成する 1,025 バイトのバイナリを読み書きし、各バイトの中間値と復元結果を検査。未対応の %n は出力前に両方とも終了値 255。実機、Windows 11 日本語版、顧客隔離の判定は別に行う。

### ファイル共有、別 ISA での再読込と UCRT の比較

2026-12-30。[0a6f2739](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52654873443) と [830bfc4f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52656202527) の両 Linux ジョブと補助 Windows Server 2025 x64 ジョブで同一ハッシュを確認。後者の x64 版は ucrtheap 27 項目、ucrttext 64 項目、ucrtargs 30 項目、ucrtenv 44 項目、ucrtio 91 項目と出力 57 バイトが一致した。ucrtdll の 201 名のうち [Server](../tests/ucrtdll/observed.txt) の UCRT で 184 名、旧 CRT は 152 名。830bfc4f 時点の実装はそれぞれ 92 名と 50 名。名前の有無と動作の一致は別に検査する。

Linux x86-64 で `source tools/workspace-env && tools/host && tests/universal`。新しい [ucrtfile](../tests/ucrtfile) は x64 と ARM64 の 79 項目が一致。4 GiB を超える位置へのシークは書き込まずに行い、ファイル長が変わらないことを確認した。記述子を使い切ると EMFILE、閉じると空き枠を再利用。さらに両方向で以下を分離した。

| 項目 | 手元での確認内容 |
|---|---|
| 同時利用 | 2 プロセスがイベントで同期。読み手が共有違反 32 を受け取り、書き手のクローズ後は 8 バイトが一致 |
| 保存 | 日本語の一時名で作成し、書き込み、フラッシュ、クローズ、改名 |
| 再起動 | 書き手のランタイムを終了し、別 ISA の読み手を起動して内容と EOF を検査 |
| 保存領域の分離 | 別領域の同名ファイルは見つからない。異なるテナント名で元領域を開くと終了値 255、出力なし、領域の SHA-256 不変 |

合格は自作の小さなコンソール PE の範囲。実機 Kubernetes の顧客分離、GUI での文書選択、対象日本語版との比較はこの試験で判定しない。

### DLL の入口の配置

2026-12-30。[systems](../tests/systems.c) で全ユーザーモード DLL を両ゲスト ISA の設定で走査。実装の表を経由せずに期待する入口順を組み立て、名前の全バイト、欠番を含む序数、実際の呼び出し先を照合した。未解決の入口、先頭の 1 バイト後と 8 バイト後、未使用範囲、解放済み DLL は間接呼び出しの対象外となった。手元の Linux x86-64 で `tools/unit` の対象。PE での回帰試験は `tools/host && tests/universal && tests/runtime-libs && tests/runtime-values && tests/negative`。

### 4 組の追加記録と境界値の再現

2026-12-30。コンソール PE について [cda87dac](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52649730564) の [手元](console-cda87dac-local.tsv)、[両 Linux ジョブ](console-cda87dac-linux.tsv)、[Windows 参照](console-cda87dac-windows.tsv) の実測値。`tools/ci-log 52649730564 | tools/compare build/cda87dac` で同じ列のハッシュ、共通入力、標準出力、終了コードの 208 組が一致。物理ホストの証明はない。Linux はインタープリターで実行した。

| 環境 | ゲスト | 合格数 | 経過時間 p50 (ns) | 観測した最大 RSS (KiB) |
|---|---|---:|---:|---:|
| 手元 Linux x86-64 | x64 | 88/88 | 21705846 | 11376 |
| 同上 | ARM64 | 88/88 | 21645704 | 11612 |
| CI Linux x86-64、EPYC 7763 | x64 | 88/88 | 997677 | 1480 |
| 同上 | ARM64 | 88/88 | 974054 | 1456 |
| CI Linux ARM64、0x41 / 0xd84 | x64 | 88/88 | 672585 | 1172 |
| 同上 | ARM64 | 88/88 | 663683 | 1136 |
| 補助 Server 2025 en-US 26100.34034、EPYC 9V45 | x64 | 52/52 | 2728300 | |
| 補助 Windows 11 en-US 26200.10251、Cobalt 100 | ARM64 | 52/52 | 6422900 | |
| 物理 Linux x86-64、Kubernetes | 両方 | 未検証 | | |
| 物理 Linux ARM64、Kubernetes | 両方 | 未検証 | | |
| 対象 Windows 11 ja-JP 26300.10253 | 両方 | 未検証 | | |

経過時間の p50 は昇順に並べた中央 2 値の小さい方。各回の CPU 時間は Linux の TSV に記載した。参照 Windows では終了後の .NET のプロパティからピーク常駐量を取得できず、過去の値は空欄のまま。以後は保持中の同じプロセスハンドルで測定を試みる。これらは短いコンソール実行の結果。デスクトップの操作中、待機中、切断中、同時利用時の負荷と区別する。

[3dba5c76 の Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52659540570/job/162964113550) で ucrtfile の 42 番目だけ不一致。4 GiB + 19 の位置で `_filelength` は観測が −1、旧実装が 10。32 ビットの位置の表現範囲を検査して、同じ PE で両 ISA とも参照の全 79 項目に一致した。別途 [ucrtseek](../tests/ucrtseek) で 5 バイトのファイルの位置を 2³¹−1、2³¹、2³²+19 に移し、長さ、位置、EOF、errno、_doserrno、失敗後の位置を含む 89 項目を記録。`tools/host && tests/universal` で手元の両 ISA が一致。追加項目の参照比較は別途行う。

### ファイル位置とダイアログ（2026-12-30）

[7972c52a の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52661593629/job/162971003031) で、同じ x64 PE の ucrtfile 79 項目と ucrtseek 89 項目が補助参照の Windows Server 2025 に一致した。2 GiB 以上の位置で呼び出し前後のオフセット、32 ビット戻り値、errno、_doserrno を比較した。コンソールの比較 52 件すべてにピークワーキングセットのバイト数も記録できた。Linux の両 CI でも同じ期待値で合格。日本語版 Windows 11 での照合は未検証。

手元の Linux x86-64、独自の解釈実行で `tests/common-dialog` を実施。入力、描画、ファイル操作の成否を次のように分けた。

| 検査 | x64 | ARM64 |
|---|---|---|
| 起動と名前取得 | dlgname の 94 項目一致 | 同左 |
| 操作 | fileselect の 10 操作と 72 項目一致 | 同左 |
| 保存と取り消し | 「日記.txt」を保存し上書きを中止 | 同左 |
| 再起動 | ARM64 で書いた「東京の予定」を表示、本文を照合 | x64 で書いた同じ本文を表示、照合 |
| 同時利用 | 同じ机に両 ISA のダイアログを重ねて手元で確認。入力権と前後関係の単体試験を追加 | 同一の試行 |
| 顧客間の隔離 | 新しいダイアログ経由の別顧客との分離は未検証 | 同左 |

各方向で 7 枚を目視した P6 のハッシュと照合する。表示は独自 UI の回帰検査。実機 Windows の画像との一致は未検証。物理 ARM64 と x86-64 の Kubernetes での確認も残る。

### 2 種の CRT の終了処理とハンドル（2026-12-30）

[0a6f2739 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52654873443) は全ジョブ完走。`tools/ci-log 52654873443 | tools/compare build/compare-0a6f2739` でコンソールの 208 組が一致。[補助 Windows 11 ARM64 25H2 en-US 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52654873443/job/162948798392) で ucrtheap 27 項目、ucrttext 64 項目、ucrtargs 30 項目、ucrtenv 44 項目も一致。対象 201 名の有無と 12 契約の照会結果は Server 2025 x64 と同一。2 環境の [観測値](../tests/ucrtdll/observed.txt) を補助参照用に固定した。

新たに `tools/host && tests/universal` で実施した手元の Linux x86-64 での結果。2 種の PE は独自インタープリターで実行し、使用前に SHA-256 を照合。実装から引ける名前は同じ 201 名のうち UCRT が 123、旧 CRT が 60。

| 検査 | x64 PE | ARM64 PE |
|---|---|---|
| [終了表](../tests/ucrtexit) | 38 項目、追加 8 条件に合格 | 同左 |
| [スレッド](../tests/ucrtworker) | 40 項目、元のハンドルの失効を確認 | 同左 |
| [両方の CRT](../tests/crtlegacy) | 14 項目、追加 6 条件に合格 | 同左 |

通常終了は BA と終了値 76、quick_exit は Q と 75、_exit は出力なしで 77。登録先が異なる場合は M!U と 82。1,024 件目までの登録と実行、上限超過、登録後の不一致の停止も個別に検査した。新規 PE の日本語 Windows 11 実機での比較は未検証。

### 表示名と複数セッションの文書（2026-12-30）

[cc0887b3 の ARM64 Linux](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52665006215/job/162982343503) と [x86-64 Linux](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52665006215/job/162982343875) で共通ダイアログの 7 画面、再起動、逆 ISA からの読み戻しが両方向で合格した。一方、[同じ x64 PE の Server 2025 26100.34034 参照](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52665006215/job/162982343949) を調べると GetFileTitleW の戻り値と表示名に差があった。参照機ではバックスラッシュ区切りの最後の空でない要素を使い、スラッシュ、コロン、角括弧、ワイルドカードは文字として残った。空文字の短整数は -10。[仕様](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-getfiletitlew) は不正な名前に対する値を保証していない。観測した範囲で表示名を修正し、手元の Linux x86-64 で既存の同一 PE を再実行して x64、ARM64 とも 94 項目一致。仮想ディスクに渡す名前の検査はこの変更の対象外。

[2 セッションの操作試験](../tests/fileselect-ui) を手元の Linux x86-64 で実行。2 組を並行起動し、HTTP 表示の切断と再接続を保存後と選択中に実施した。再起動して順番を逆にし、東京は ARM64、京都は x64 で読み直した。別のスコープを指定した起動は両方とも終了値 255、出力なし。拒否前後でディスクの SHA-256 は同じ。独立した顧客の権限や Kubernetes の分離全体は未検証。

[830bfc4f の Windows 11 ARM64 25H2 英語版](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52656202527/job/162953138382) でも ucrtio の 91 項目と標準出力 57 バイトが一致した。

### 所有者付きダイアログと CRT の比較（2026-12-30）

[95e0881b の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52666837995/job/162988351546) で、同じ PE の `ucrtexit` 38 項目、`ucrtworker` 40 項目、`crtlegacy` 14 項目が一致。このコミットの Linux x86-64 と ARM64 のジョブも成功。日本語版 Windows 11 と物理機の判定は保留。

手元の Linux x86-64 コンテナで `tools/host && tests/common-dialog` を実行。新しい [ownerbox の PE 2 本](../tests/ownerbox/SHA256SUMS) の 57 項目が一致。WM_CANCELMODE、無効化、有効化の順、入力欄の同一性と日本語、64 ビットの EndDialog 結果を記録。両方の PE で表示した [確認画面](../tests/ownerbox/frames.sha256) と Enter による「はい」6、無効な入力欄をクリックした後の「いいえ」7 を照合。旧ファイル選択の 7 画面と逆 ISA での再読込も両方向で成功した。所有者付きの文書保存操作、Windows 参照機とのイベント順序、実機 4 セルは別に検証する。

`tests/groupdesk.c` に別のパイプからの要求、描画中の退避、領域上限、前後の画素と再描画領域、所有者の解放を追加して成功。`tests/fileselect-ui`、`tests/negative`、`tests/runtime-libs` も通過。これだけで顧客間の隔離全体や商用運用の可否は判定できない。

### コンソールとファイル位置の再確認（2026-12-30）

[7972c52a](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52661593629) の CI 実行を `tools/ci-log 52661593629 | tools/compare build/compare-7972` で照合。出力先はあらかじめ `mkdir -p build/compare-7972` で作成する。[Linux 352 件](console-7972c52a-linux.tsv) と [Windows 104 件](console-7972c52a-windows.tsv) に SHA-256 と入力、出力、終了コード、経過時間、ピークメモリを収録。Linux の 2 ホストとの 208 対が一致した。Windows のピークワーキングセットはバイトで記録し、この表では KiB に換算した。p50 は上と同じ定義。

| 環境と CPU の報告値 | PE | 成功 | p50 (ns) | ピーク常駐量の最大値 (KiB) |
|---|---|---:|---:|---:|
| CI Linux x86-64 Xeon Platinum 8573C | x64 | 88/88 | 847868 | 1512 |
| 同上 | ARM64 | 88/88 | 850820 | 1512 |
| CI Linux ARM64 0x41 / 0xd49 | x64 | 88/88 | 1081543 | 1264 |
| 同上 | ARM64 | 88/88 | 1111225 | 1264 |
| 補助 Server 2025 en-US 26100.34034 EPYC 9V74 | x64 | 52/52 | 3160900 | 3336 |
| 補助 Windows 11 en-US 26200.10251 Cobalt 100 | ARM64 | 52/52 | 5784200 | 4348 |
| 物理 Kubernetes x86-64 | 両方 | 未検証 | | |
| 物理 Kubernetes ARM64 | 両方 | 未検証 | | |
| Windows 11 日本語版 26300.10253 | 両方 | 未検証 | | |

[同じ実行の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52661593629/job/162971002998) で `ucrtfile` 79 項目、`ucrtseek` 89 項目が修正後の期待値に一致。これで 4 GiB 境界の修正を補助参照機の両 ISA で確認した。参照機の言語と版の差は残る。

### 共有メモと小さな窓の再現（2026-12-30）

[ddd19452 の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52671458444) で、両 Linux ジョブが `nxlimitover0` の窓作成で終了コード 64。枠だけで高さを使い切るクライアントの行数を 0 として扱い、行の幅と上限は引き続き検査する。手元で同じ両 PE の失敗を再現し、修正後に `tests/native-entrypoints` の nxbase から msbar3 まで 222 件が既存の参照記録に一致した。`tests/groupdesk.c` でも高さ 0 の所有者を退避・復帰して 1 行に広げたときの消去を確認した。

[同コミットの Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52671458444/job/163003516257) で [ownerbox の観測](../tests/ownerbox/observed.txt) は手元と 53/57 一致。相違は 0 起算 24・26・50・52。閉じた後の GetFocus が入力欄と等しいか、GetWindow(GW_ENABLEDPOPUP) が所有者と等しいかの 2 点が 2 回とも異なった。戻り先を識別する [ownfocus](../tests/ownfocus/client.c) を追加し、アプリが明示的に子へ戻す場合と既定処理に任せる場合を分けた。

手元の Linux x86-64 コンテナで `tools/host && tests/owned-document`。同じデスクトップに [両 PE](../tests/ownerfile/SHA256SUMS) が同時起動し、左で「東京の予定」を保存して右で同じファイルを開いた。左右を入れ替え、それぞれ入力、保存、ファイル選択、読込、終了を含む [9 画面](../tests/ownerfile/frames.sha256) が一致した。各回とも全プロセス終了後に x64 と ARM64 から同じディスクを再読込し内容が一致した。両方の画面を開いたままの自動同期、同じ文書を同時に更新した場合の競合解決、別顧客からの隔離の全項目は未検証。

### 操作と資源、整数変換の追加試験（2026-12-30）

`1073179e` の Linux x86-64 コンテナで `tools/host && tools/unit` 後に `tools/profile --inkpad` と `tools/profile --folio` を実施。[編集](profile-inkpad-1073.tsv) と [閲覧](profile-folio-1073.tsv) で起動、接続待機、操作、切断待機、再接続を分けた。編集 1 / 2 セッションの起動は 178.69 / 196.01 ms、標本の合計 RSS は 39,292 / 89,120 KiB。PSS は取得できなかった。操作 32 / 64 回の中央値は 82.58 / 90.87 ms、95 パーセンタイルは 101.93 / 134.19 ms。1 回は全選択、8 符号単位の入力、Ctrl+S、保存と一覧への IPC を含む。操作中は 2.691 / 3.124 秒で CPU 243 / 429 tick（100 Hz）。接続・切断の各約 500 ms には CPU tick の増加を観測しなかった。

[7972c52a の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52661593629) について `tools/ci-log 52661593629 | tools/profile-log --inkpad` と `--folio` で [編集](inkpad-7972.tsv) と [閲覧](folio-7972.tsv) の両 Linux ホストの値を保存。物理ホスト上での遅延と外部ネットワーク往復は未測定。

同じ `1073179e` の `tools/oci` で両 ISA 用の OCI index.json の SHA-256 は本体 `525a79305643522e20ad10ad0c29319babf3e154d324bef5069b49200c2f07d2`、検査用 `a56047f70974db413f1199338a399262576be3a9737bbcce83bfadd0c8705acb`。アーカイブのライセンスとゲスト PE 非同梱を検査した。手元で ARM64 はクロスビルドのみ。実クラスタへは配備していない。

[1073179e の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52673551773/job/163010321962) で [ownfocus の記録](../tests/ownfocus/observed.txt) を採取。WM_INITDIALOG 内で即座に閉じる場合、所有者に届く対象通知は WM_CANCELMODE、WM_ENABLE(FALSE)、WM_ENABLE(TRUE) の順で、初期化中も GetFocus は入力欄、GetActiveWindow は所有者だった。子へ明示的に戻す場合も同じ。標準の起動後と終了後に GetWindow(GW_ENABLEDPOPUP) は NULL で LastError の印は変化しなかった。

手元の最適化ビルドで `tests/universal`、`tests/runtime-libs`、`tests/negative` を実施。整数変換の 5 試験 337 項目と `tests/common-dialog` に加えた [システム色とブラシ](../tests/classcolor/client.c) 79 項目で両 PE の記録が一致した。DLL の 201 名のうち参照機の UCRT が公開した 184 名中 157 名、旧 CRT の 152 名中 84 名を解決。個々の関数の動作確認は別に行う。

### 所有者の復帰と共有メモの起動順（2026-12-30）

[95e0881b の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52666837995) は全 4 ジョブ成功。`tools/ci-log 52666837995 | tools/compare build/compare` で Linux 352 実行、Windows 104 実行、比較 208 組が一致。Windows 11 ARM64 の前の別ジョブでは RDP 工程で CLR 内部エラーが発生した。今回の成功だけで原因は判定できない。[1073179e の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52673551773) は両 Linux ジョブで共有メモの 9 画面、両方向の保存と再起動に成功した。

修正後、手元の Linux x86-64 で `tests/common-dialog` を実行。両方の PE で [ownerbox](../tests/ownerbox/expected.txt) の 57 項目と [ownfocus](../tests/ownfocus/expected.txt) の 43 項目が Server 2025 x64 の各観測に一致。操作試験は [ownshown](../tests/ownshown/client.c) が WM_SETFOCUS で明示的に入力欄を選び、無効な窓のクリックを無視することと「はい」「いいえ」の終了値を検査する。以前の手動試験は検査失敗が「いいえ」と同じ 7 になる場合があった。新しい PE の手動検査失敗は 24〜26。タイマー操作では表示中と復帰後について同じ両 PE から 66 項目を取得した。

`tests/owned-document` の再実行で、手前のアプリを切り替えてすぐ左をクリックしたところ、左の編集に進まず右だけが入力中の画面（SHA-256 先頭 29d2d02b8c）に止まった。先に両窓の描画を照合し、左が手前のときだけビューアーで右へ切り替え、左のカーソルが消えた画面を待つよう変更した。以後の 9 画面の判定は維持。手元の通常ビルドとデバッグ用の最適化なしビルドで、左右入れ替え、保存、読込と再起動を再確認した。

### サイズを指定する CRT と描画範囲（2026-12-30）

[ba44e355 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52677342280) は両 Linux ジョブ成功。[Server 2025 x64 の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52677342280/job/163022780302) で ownerbox 57、ownfocus 43、ownshown 66 項目が一致。整数変換とブラシは次の修正後に、手元の Linux x86-64 で実行した両 PE と [同一 PE の別の参照記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52675940046/job/163018139146) も含めて 416 項目すべてが一致した。

* [整数変換](../tests/ucrtnum/convert.h) は数字の続かない 0x の endptr、全角空白、旧 CRT の 32 ビット関数の errno、atoi 型の縮小、負の符号なし数のあふれを分けた。無効な基数での [コールバック](../tests/ucrtbad/client.c) は呼出前の errno を読み、戻った後は EINVAL を観測した。
* [classcolor](../tests/classcolor/client.c) では色番号 25 のブラシが存在し、32×32 の窓から受け取った 52×40 のメモリ DC の座標 (32,32) も消去された。0 起算の差は 64、73。

手元で `tools/host && tests/universal` と `tests/common-dialog` を実行。サイズ制限と分割の 5 組 362 項目、追加の整数変換 2 組 176 項目で両 PE の観測が一致。DLL 探索は同じ 201 名のうち UCRT 177/184、旧 CRT 102/152。追加試験ではバッファ両側の値、エラー処理中と復帰後の状態、別のスレッドでの分割再開も記録した。

### 文字列の照合と比較関数（2026-12-30）

[Windows 11 ARM64 の補助参照](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52671458444/job/163003516275) は成功し ownerbox の 57 項目が修正後の実装と一致。対応するコミットの Linux 側は既述の高さ 0 の問題で失敗した。[d021f685](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52679376625) は両 Linux で成功。[Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52679376625/job/163029494151) の 7 試験 538 項目を照合し、wcstok の第 3 引数、全角 0 と 8 進・16 進の判別、空白と数字、旧 CRT の符号なし負数と 32 ビット atoi のあふれを修正した。元の両 PE で手元の結果が全件一致した。前回の整数変換 337 項目も再照合した。

手元の Linux x86-64、`tools/host && tests/universal && tests/runtime-libs`。比較関数のネスト、1〜513 バイトの要素の並べ替えと二分探索、引数エラー、ヒープ縮小・失敗、終了時の通知を両 ISA で実行。追加した 6 試験 397 項目と文字分類の 2 試験 174 項目で両方の記録が一致。[201 個の照会名](../tests/ucrtdll/client.c) については UCRT の 184/184 と旧 CRT の 113/152 を解決した。全 API の網羅性や動作一致を表す割合ではない。

### 同一 PE の再照合と複数行編集（2026-12-30）

[1073179e の 4 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52673551773) が成功。`tools/ci-log 52673551773 | tools/compare build/report` で 208 組が一致した。[Linux の全 352 実行](console-1073179e-linux.tsv) はホスト 2 種 × PE 2 種とも 88/88、[補助 Windows の全 104 実行](console-1073179e-windows.tsv) は Server 2025 x64 と Windows 11 ARM64 が各 52/52。時間の単位は ns、メモリは Linux の最大 RSS が KiB、Windows の最大ワーキングセットがバイト。実行場所は GitHub ホストランナー。日本語版 26H2 と 2 種の物理ホストの結果は未検証。

手元の Linux x86-64 で `tools/host && tests/multiline-edit` を実行。x64 と ARM64 の PE は multiline 91 項目、editbreak 87 項目、editmove 88 項目、editpage 58 項目、editheight 73 項目の記録が一致した。最後の欄では 1 行の高さを 2 文字の Y 座標から測り、改行や複数行への置換での上限通知、WM_SETTEXT と選択置換の差、Undo を観測。これらは両 PE の整合性を調べる暫定値。実際の Windows の通知順、フォントによる差を含む照合は別に行う。

### 共有日記、編集と CRT の Windows 照合（2026-12-30）

[118f4236](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52683140797) は両 Linux と Server 2025 で成功。補助 Windows の初回試験は記録長を検証しており、別途 [x64 出力](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52683140797/job/163041851958) を手元と照合した。複数行 EDIT の 5 試験で単独 LF、上下移動、通知順序、上限、位置に差が残った。通知中の状態、再置換、LF、スクロール境界を細分化する追加の PE を用意した。

同じ Windows 記録の CRT では ucrtorder、msorder、ucrtsize、mssize、ucrtdtor が手元と一致。wcstoul で消費する数字の範囲と U+180E、新旧の U+0085 の違いを反映し、両 ISA で合計 174 項目を再照合した。ucrtcmp の 16 要素の比較は Windows 71 回、現実装 50 回で呼出順も異なる。観測値を別ファイルに保存し、要素の位置と内容を記録する ucrtpivot と mspivot を追加した。

[e976f86e の補助 Windows](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52681516062/job/163036462578) では scanmask の該当なし、scanbounds の通常ファイルに対する列挙の 2 件で比較が失敗した。同じ PE の 118f4236 と比べ、関数の戻り値はそれぞれ 0xc000000f、0xc000000d で一致。IO_STATUS_BLOCK の状態と情報量は 0x12345678 の初期値が両方残った。全 96 語をそれぞれ再照合し、上記 2 語以外は同一と確認。対象版の判定は保留。

手元の Linux x86-64 で `tools/host && tests/universal && tests/multiline-edit && tests/owned-document && tests/owned-document --journal` が成功。共有日記の x64→ARM64 と ARM64→x64 の各方向で入力から終了まで 9 枚の画面を照合し、両プロセスの再起動後に CRLF と空行を含む日記を検査した。私設ソケット上の自作 RDP 試験クライアントで入力、未保存のまま切断、再接続、Ctrl+S、別プロセスでの読込、2 窓のままでの終了と同一ボリュームでの再起動を確認。`tests/rdp-check` の journal に含めた。2 窓のうち片方だけ閉じてコマンドが時間切れになったケースは、前面切替で別々に終了させて再検証。Windows 標準クライアントや物理 ARM64、別顧客の同時接続はこの検証の対象外。

### 共有日記の配布物、複数行編集の差分（2026-12-30）

[3fbb8e25](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52685549387) の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52685549387/job/163049668526) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52685549387/job/163049668102) で共有日記の両方向、RDP の操作と再起動、10 種類のデスクトップを含む配布物の試験が成功。手元でも同コミットから `tests/rdp-package` を実行。配布物の Linux x64 は実行、ARM64 はクロスビルドと形式・同じ PE の照合、Windows 用はコマンドと設定の同梱確認。RDP は自作の試験クライアントを使用。再現には `docs/rdp.md` を参照。

[同じ版の Server 2025 の自作 PE 記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52685549387/job/163049668567) と今回の修正後の出力を照合。`tools/host && tests/multiline-edit && tests/universal` で以下を確認した。

|対象|手元の Linux x86-64 上の両 PE|補助参照との差|
|---|---|---|
|複数行 9 試験|計 745 項目で一致|Server 2025 x64 の添字、位置、親から観測した置換と Undo の途中経過、通知順が一致|
|追加のタブ、書式、上限、再入|計 272 項目で一致|初回の補助観測待ち|
|比較と配列の 5 試験|計 441 項目で一致|Server 2025 x64 と一致。16 要素で呼出回数 71 回と比較された添字・値を照合|
|比較結果の符号と差の大きさ|計 176 項目で一致|初回の補助観測待ち|

[補助 Windows 11 ARM64 25H2 en-US 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52681516062/job/163036462890) との照合では、wcstoul の両 DLL 174 項目と配列・引数の 3 試験 251 項目が修正後の記録と一致。UCRT の _stricmp の符号、両 DLL での 32,768 バイトのブロックの _expand による縮小の成否に差が残る。後者では失敗時も元の割当とデータが残った。ビルド、ISA、割当状態による差を切り分けていない。別途 [d021f685](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52679376625) のコンソールは `tools/ci-log 52679376625 | tools/compare build/d021` で 208 組一致。

### 改行書式、MSI 読み取りの初期状態（2026-12-30）

[3fbb8e25 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52685549387) は 4 ジョブ成功。`tools/ci-log 52685549387 | tools/compare build/report` で [Linux 352 実行](console-3fbb8e25-linux.tsv) と [補助 Windows 104 実行](console-3fbb8e25-windows.tsv) のうち共通入力 208 組が一致。Linux の各セルは 88 実行。CI のホストは VM で、専有ベアメタルと日本語版 Windows 11 の実測はない。

[a098d221 の Linux 2 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52688588207) は成功し、補助の [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52688588207/job/163059621986) と [Windows 11 25H2 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52688588207/job/163059621883) は失敗した。両方とも `editrange` は終了値 -1073741819、出力 0 バイトで比較不能。後続の `editcascade` は未実行。`editrange` は Linux のみで継続し、補助機には通常の文書上限 8、9、16、64 を使う別 PE `editquota` を用意した。元の失敗は未解決。

両補助機の `edittabs` は 60 項目一致。`editformat` の 65 項目中、幅を縮めた直後の行数と挿入済みの改行数の関係だけに差があった。書式設定時の幅を保持する変更後、手元の x86-64 上で両 PE と補助 2 記録が一致した。再設定、本文の変更と取り消しは `editreflow` で別に調べる。

`tests/installer-inspect` の初回は `msiidentity` で 92 個の名前と公開番号の対応を記録した。`msiverlang`、`msiverify` はいずれも MsiGetFileVersionA のインポートで停止、終了値 255、標準出力なし。参照機でも実行するのは自作試験だけで、第三者製品の導入状況についての証拠にはならない。

### C ロケールのバイト比較（2026-12-30）

[a098d221 の補助 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52688588207/job/163059621986) と [補助 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52688588207/job/163059621883) のうち記録が完了した `ucrtcase` 68、`ucrtfold` と `msfold` 各 88 項目について、同じ PE の参照値と手元の x86-64 上で修正した実装の出力が 244 項目ずつ一致した。両列の値が異なるので `tests/universal` は PE ごとの記録を使う。Windows のジョブ全体は別試験 `editrange` で失敗している。共通接頭辞を 0～94 文字に変えた `ucrtlex` と `mslex` は各 90 項目、補助機での確認待ち。

### 仮想ボリュームの版情報（2026-12-30）

手元の Linux x86-64 で `tests/installer-inspect` の `vervolume` 80 項目が両ゲストで一致。自作の資源だけを含む 1 KiB のデータファイルを作り、排他オープン中はエラー 32、閉じた後は W/A でサイズ 324 と版・言語を取得、削除後はエラー 2。ファイルの機械種別に I386 も使ったが 32 ビット命令は実行していない。新規試験の補助 Windows 結果は未取得。既存の `fileversion`、`versionbounds`、`versionedge`、`versionbytes` は両ゲストとも各 96 項目が保存済み記録と一致。`peinventory` 単体試験で中立・日本語の優先、バッファ長、ファイル末尾、表の範囲、形式不正を確認した。

### MSI 照会と大きなサービスの再試験（2026-12-30）

[補助 Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52693372275/job/163075220147) で `vervolume` の排他オープン中は 1812 だった。前項のローカル値 32 を修正し、80 項目を再照合した。`msiverlang` 92 項目、`msiverify` 72 項目もこの x64 機の記録と一致。`msiidentity` は実装した名前だけ番号を比較する。手元の Linux x86-64 で `tests/installer-inspect` を実行し、上記の期待値と `msivolume` 88、`msireuse` 46、`msireplace` 22 項目を両ゲストで確認した。後者 3 件はローカルの期待値で、Windows 実測はまだない。

[先行版 c5b9f22e](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52693372275) では Linux の両ジョブで `tests/install-long --large` がメモリ確保に失敗した。作業領域の分離後、手元の x86-64 で 26,742,784 バイトの x64 サービスと 26,743,296 バイトの ARM64 サービスのそれぞれに対し、両 ISA の自作インストーラーで、末尾変更時の拒否、未登録と巻き戻し、導入、保存、再起動、照会、停止を確認した。CPU とアドレス空間の上限に変更はない。結果の範囲は自作のパッケージとサービスに限る。

### MSI レコードと編集の追加試験（2026-12-30）

手元の Linux x86-64 で `tests/installer-inspect` 中の `msiclear` 87 項目と `msirules` 95 項目が両ゲストで一致。ローカルの 4 枠を超えてストリームの設定・消去を 6 回繰返し、別レコードの数値文字列が保たれることを確認した。`tests/compound.c` では短い列名バッファの書込み範囲と読取り順を検査する。`tests/multiline-edit` に通知中の再編集 `editscope` 76 項目、折り返し位置 `editmarks` 92 項目、選択と文字位置 `editoffset` 82 項目を追加した。新規の期待値はローカルの観測。Windows 機との一致は未確認。

### 製品の登録と照会、同時利用（2026-12-30）

手元の Linux x86-64 で `tests/install-clients` と `tests/install-selected-client` を実行。x64 と ARM64 の両方から自作パッケージを導入し、両 ISA の別プロセスから選択した機能、親機能、コンポーネント、登録パスを照会できた。保存後の読取り専用照会でボリュームの SHA-256 は維持された。キーを消した後の照会と別のボリュームの空の一覧も確認した。`tests/install-tenants --service` は 4 セッションで起動と停止、`tests/state-scope` は 32 件の誤った割当て拒否、`tests/tenants` は 8 セッションのファイルと IPC 等、`tests/owned-document --journal` は両方向で 9 枚ずつの描画と再起動後の読込みを確認した。実クラスタや第三者製品は検証対象外。

[補助 Windows x64 機の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52698552247/job/163092104752) と照合した。言語の順序を修正した `msivolume` 88 項目、再入時の選択と取り消しを修正した `editcascade` 56 項目が両ゲストで一致。`msiclear` 4 項目、`msirules` 35 項目、`editscope` 5 項目、`editmarks` 4 項目、`editoffset` 20 項目に差が残った。`msilookup` は手元の両 ISA で 90 項目を記録。`msifileparts` は両方とも `MsiGetFileHash` の未実装で停止し、比較用に自作 PE を固定した。登録一覧を照会する `msilinks` は専用ボリュームだけで実行する。日本語版 Windows 11 での結果は未検証。

### 列診断、ファイル比較と文字位置（2026-12-30）

手元の Linux x86-64 で `tools/host` の後に `tests/installer-inspect`、`tests/installer-records`、`tests/installer-database`、`tests/installer-linkage`、`tests/multiline-edit`、`tests/owned-document --journal` を実行。さらに修正後の `tests/universal`、`tests/installer-inspect`、`tests/install-clients`、`tests/install-selected-client` と単体試験を実行した。x64 と ARM64 の自作 PE をそれぞれローカルで解釈した。

[補助 Windows x64 機で実行した PE](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52700996102/job/163100104164) と同じハッシュを確認して、結果を比較した。

| 試験 | 照合した結果 |
| --- | --- |
| `msiclear`、`msirules` | レコード消去 87 項目、列の診断 95 項目が両ゲストで一致 |
| `msilookup`、`msifileparts` | 登録のない製品等の照会 90 項目、ファイル比較 90 項目が両ゲストで一致 |
| `editscope`、`editmarks`、`editoffset` | 通知、区切り、文字位置の 76、92、82 項目が両ゲストで一致 |
| `editreflow` | 88 項目中 87 一致。書式矩形を広げてから追記した場合の表示行数に差が残る |
| `ucrtlex`、`mslex` | x64 は各 90 項目一致。[補助 Windows 11 ARM64 機](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52691686437/job/163069718279) とは ARM64 各 87 項目一致。`strncmp` の 3 件は符号が同じで絶対値が異なる |

`msichunks` は 4,095〜8,192 バイトの自作ファイルで両ゲストが一致し、同じ長さで末尾だけ異なるファイルも区別できた。`msipages` の一連の処理は両ゲストとも IPC 上限に達し、結果を出さずに 255 で停止した。上限値は据え置いた。`msichunks`、`msicolumns`、`msiposition`、`editwrap`、`editmetrics`、`ucrtcnt`、`mscnt` は新たに固定したローカルの観測値。日本語版 Windows 11 の実機検証は残っている。

[1cf9a3b0 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52691068656) は 4 ジョブが成功。`tools/ci-log 52691068656` と `tools/compare` により、Linux の 352 行と Windows の 104 行からコンソールの対応する 208 組の一致を確認した。実行場所は GitHub の仮想環境。

### バイト範囲の相互運用（2026-12-30）

手元の Linux x86-64 上の両インタープリターで `LockFile`、`LockFileEx`、`NtLockFile` の未解決インポートによる停止を確認してから対応を追加した。最初の仲介試験ではファイル操作が描画要求として停止したため、オブジェクト管理へ振り分けた。`tools/host && tests/file-ranges` で再現できる。次は開発用ビルドで NT 呼出し追加後に行った測定。先行する最適化ビルドでも Win32 とプロセス間試験、`tests/install-long --large` が通った。

| 扱った操作 | 結果 |
| --- | --- |
| 同一プロセス | `bytelock` 64 項目と `sharedlock` 92 項目が両 ISA で一致。別オープン、複製、4 GiB 境界、隣接区間、共有と排他の重なりを含む |
| NT と Win32 の交互利用 | `ntbyte` 80 項目が一致。ロック取得、競合時の読書き、別 API からの解除、状態値の変換を記録 |
| 4 セッション同時 | 各セッションに 2 プロセス。所有者と相手の 4 組すべてで競合、開いたままの改名、共有側のクローズ、解除後の再読込みと固有入力の照合に成功 |
| 仲介側の単体試験 | 継承先からの競合、書込み失敗時の位置・内容・版番号、最大オフセット、上限到達と再利用、所有者終了時の解放を確認 |

上記はセッション内の一時的なファイル操作の検査。Kubernetes の顧客間隔離、物理ホスト、Windows 参照機でのロック結果は未検証。

[597c01be の Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52703665505/job/163108853197) で `msicolumns` 95、`msichunks` 30、`ucrtcnt` と `mscnt` 各 90 項目が一致。`msiposition` は空欄と範囲外で 13、型違いで 1804 となるよう修正した後に 80 項目が両ゲストで一致した。`tests/installer-records`、`tests/installer-database` と `tests/installer-cabinet` も通った。`editmetrics` と `editwrap` は余白、タブ、単独の改行文字の扱いに差が残る。

### 複数行の配置と共有日記（2026-12-30）

[597c01be の補助 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52703665505/job/163108853197) の `editmetrics` と、枠と余白を分けた後の手元の Linux x86-64 上の両ゲストで、94 項目が一致した。既定の 228 × 126 の枠付き欄は左上 (2, 2)、右下 (226, 114)。明示した矩形に左右 5、9 の余白を設定すると左端は 6 から 11、右端は 117 から 108 に変わる。次行の開始は 13 のままだった。補助機で一致を継続検査する。

| 手元の Linux x86-64 での試験 | 確認範囲 |
|---|---|
| `tools/host` 後の `tests/multiline-edit` | 23 本 × 2 ISA、384 バイトの記録が全て各基準値と一致。`editsplits`、`editdelim`、`editinset` は比較用の新規観測。`editrange` は Linux 限定 |
| `tests/owned-document --journal` と引数なし | 両方向の保存、選択、再読込、両 PE の再起動後の内容検査に成功。共有日記の全 28 画面を旧版と画素単位で照合。差は入力欄内の文字とカーソルの左上 1 画素の移動に限定 |
| `tests/rdp/launch.cjs --src journal` | 自作クライアントで操作、再起動、証明書と接続コードの更新、旧コードの拒否を確認 |
| `editwrap`、`editreflow` | 上記 Windows x64 と 31、1 項目に差が残る。単独 CR、LF、タブ、ハイフンの境界と追記時の行数を調査中 |

この段階の日本語版 Windows 11 26H2、物理 ARM64、標準リモートデスクトップクライアントは未検証。

### ロック待機と取消し（2026-12-30）

[9a36f22c の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52705666132/job/163115374853) の同一 PE と照合した。初版は `bytelock` が 64 項目一致、`sharedlock` は 4 項目、`ntbyte` は 10 項目に差。競合と未取得範囲の解除での出力欄を修正後、手元の Linux x86-64 の x64 と ARM64 で各 236 項目一致。既存 PE は再生成していない。

`tools/host && tests/file-ranges` の追加確認。ローカルの x86-64 上での自作試験で、Windows 11 26H2 日本語版と物理 ARM64 での実行は未検証。

| 自作試験 | 実測した範囲 |
|---|---|
| `rangeevents`、`rangeasync`、`rangethread` | 76、74、25 項目が両ゲストで一致。競合保留は 997、未完了照会は 996、キャンセル完了は 995。同期ロックで待つスレッドを別スレッドからの解除で再開 |
| `rangeport` と `rangent` | 65、72 項目が両ゲストで一致。完了キー、取消し、イベント下位ビット、NT の状態欄と警告可能な待機での APC 引数を記録 |
| `rangezero` | 90 項目が両ゲストで一致。ゼロ長はエラー 87。参照比較前の観測 |
| `rangewriter` と `rangereader` | 4 セッション同時に待機中の名前変更、取得後の別オープンによる読書き拒否、最終クローズ、再取得、4 バイトの再読込みに成功。待機あり・なしを合わせて入力を変えた 6 回の再試験でも成功 |
| `tools/unit` 内の `objects` | 別チャネルからの取消しや完了回収の拒否、無効な要求とイベント権限、複製、発行スレッド終了、他プロセスへの継承を検査。対象の単体試験に合格 |

### 折り返す境界の再検査（2026-12-30）

[c241ae3e の補助 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52707866514/job/163122573000) の記録と修正後の手元の x86-64 Linux の両ゲストを比較。`editmetrics`、`editsplits`、`editinset` の 282 項目が一致。`editwrap` は単独 CR の周囲で 14 項目、`editdelim` はスラッシュ、ピリオド、コンマ、コロンの周囲で 20 項目、`editreflow` は追記直後の行数で 1 項目に差が残った。

`tests/multiline-edit` の 27 本 × 2 ISA は手元の最適化ビルドで各基準値に一致。新規の 4 本で CR と LF の前後、記号が連続するときの境界、ASCII の文字送り、英数字の段落の行開始と長さを記録する。`tests/owned-document --journal` の保存と再読込み、再起動も両方向で合格。編集欄の単体試験は 32,767 個の LF、明示改行とタブ、連続ハイフンを含めて合格。

### インストール済み製品の拡張列挙（2026-12-30）

[補助 Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52707866514/job/163122573000) と [補助 Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52698552247/job/163092105197) の `msiidentity` で製品、部品、利用製品の A/W の番号がそれぞれ 245/246、289/290、291/292 と一致した。手元の両ゲストの記録で変わったのは未解決だったこの 6 項目だけ。`systems` は公開名 112、最終番号 294、各番号からの逆引きを検査する。

| 手元の Linux x86-64 での試験 | 結果 |
|---|---|
| `tests/installer-inspect` | `msienumex` 92 項目を両ゲストで記録。自作製品・部品の識別子で範囲指定、出力を省略した場合、未登録での出力欄を確認 |
| `tests/install-clients` | x64 と ARM64 の各パッケージを両ゲストから検査。失敗時と隣の非公開ボリュームは 0 件。導入後は登録部品 1 件。再起動、読取り後の保存先のハッシュも確認 |
| `tests/install-selected-client` | 選択に応じて部品 2 件または 3 件。登録先のフォルダーを削除しても部品登録が残り、対象パスの有無は変化した |
| `tests/installer-linkage` | 既存の名前と番号、実装済みの範囲、壊れた表の拒否を両ゲストで再検査し合格 |

登録済みの全製品を列挙する `msipublished` は自作ボリューム内に限定。Windows 側の既存製品を列挙しない。日本語版 Windows 11 26H2 との直接比較は未検証。前の範囲ロック変更後の `tests/native-entrypoints` は 4,154 件の記録を出して正常終了した。

### 長さ 0 のロックと即時通知（2026-12-30）

- [`63ba53eb` の補助 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52709637923/job/163128413159) で `rangezero` が 60 項目、`rangeevents` が 14 項目異なった。前記の「ゼロ長はエラー 87」を訂正する。位置 1 から 6 に長さ 0 の排他ロックを置き、別オープンで位置 2 から 4 バイトの範囲を取得すると、3、4、5 のときに競合した。二重解除は 158。即時取得が競合しても指定イベントとファイルハンドルがシグナル状態になった。
- 手元の Linux x86-64 で `tools/host && tests/file-ranges`。修正後、同一ハッシュの 9 本に対する x64 補助機の 638 項目と x64 ゲストが一致。ARM64 版でも同一内容を記録した。以後、補助機のこの 9 本はレコード全体を CI で検査する。
- `rangepoint` の 88 項目と `rangeflags` の 84 項目は両ゲストで一致し、参照照合はこれから。自作 PE 11 本と 4 セッション同時の 2 系統の別プロセス試験を、入力を変えて計 4 回通過した。`objects`、`contents`、`systems`、`peinventory` の単体試験も通過。実機と対象 Windows 11 日本語版は未検証。

### 複数行の送りと共有文書（2026-12-30）

| 検査 | 手元の Linux x86-64 で確認できたこと |
|---|---|
| `tools/host && tests/multiline-edit` | x64 と ARM64 の各 31 本を実行。うち 26 本の計 2,199 項目は [`871792ad` の Server 2025 x64 の出力](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52710784867/job/163132201046) と一致。`editrange` は Linux のみ。新しい 4 本は各 94 項目を両ゲストで照合し、Windows の結果は未反映 |
| `tools/unit` の `drawlist`、`editunit` | 幅 4～14 の描画、両画面の境界、既存の固定幅描画、32,767 個の連続する LF、サロゲートペア、書式変更を挟んだ取り消しとやり直しを検査 |
| `tests/owned-document --journal` と `tests/owned-document` | 2 種類の文書を両 ISA のプロセスで共同利用。保存と再読込を双方向で検査し、各回とも 9 枚の画面と両プロセスの再起動を確認 |
| `tests/rdp/launch.cjs --src journal` | ローカル試験クライアントから操作、再起動、新しい接続コードでの接続と以前のコードの拒否を確認。実際の Windows クライアントは未検証 |

[`597c01be` の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52703665505) では `tools/ci-log 52703665505 | tools/compare` による入力合計 PE の比較 208 組が一致。ホストの実機確認、対象の日本語版、実顧客間の隔離や一般アプリの互換性は判定していない。

### マシン登録がないときの戻り値と出力（2026-12-30）

[`09eb3726` の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52712507435/job/163137976795) と `msienumex` の 24 項目に差があった。利用元列挙での SID の先頭、対象範囲 0、出力の省略、該当しない製品の索引の扱いを修正した。手元の Linux x86-64 で `tools/host && tests/installer-inspect` を実行し、両 ISA で 92 項目とも補助機の値に一致した。同じ x64 PE は以後 CI で検査する。追加した `msiexargs` と `msiindexes` は各 88 項目を両ゲストで比較、参照照合は未反映。

`tests/install-clients`、`tests/install-selected-client` と `tests/installer-records` も合格。自作パッケージの登録、機能選択、異なる ISA からの読込み、再起動、別のボリュームの未登録状態も再確認した。

### strncmp の順序と返却値（2026-12-30）

[`597c01be` の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52703665505/job/163108853215) では `ucrtcnt` と `mscnt` の各 90 項目中 81 項目、`ucrtlex` と `mslex` の各 90 項目中 3 項目に差が残った。例として 57 に対して 228、30 に対して 120 だった。符号は全件一致。手元の Linux x86-64 で `tools/host && tests/universal` を実行。新しい 6 本の各 90 比較について、x64・ARM64 の符号と、それぞれのゲストでの両 CRT の値が一致した。追加分の Windows の返却値は未照合。

### 即時のファイルロック失敗と完了パケット（2026-12-30）

[`4ace306b` の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52713441470/job/163141072508) と `rangepoint` は 88 項目一致。`rangeflags` は 84 項目中 8 項目に差があった。関連付け後の待機結果と、競合を伝えるパケットの有無と内容を修正した。

手元の Linux x86-64 で `tools/host && tests/file-ranges && tests/file-identity && tests/file-positions` を実行した。既存のロック試験 11 本の計 810 項目が両ゲストで比較用 Windows x64 と一致。新しい `rangeattach` の 87 項目と `rangedrain` の 88 項目は両ゲストで一致し、参照比較はこれから。2 系統の各 4 セッション同時実行、ファイル ID の両方向の引継ぎとファイル位置も通過した。`tools/unit` の `objects` では満杯時の拒否、空き 1 件での通知、先行パケットの順序、通知の抑制、古い関連付けの排除を確認した。

### 製品の再読込と列挙の出力（2026-12-30）

[`dbbd51f1` の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52716089416/job/163149958753) と `msiexargs`、`msiindexes` は各 8 項目に差があった。利用元の出力を一つだけ渡した場合と、マシンを含まない条件で製品コードとゼロ以外の索引を指定した場合を修正。手元の Linux x86-64 の両ゲストで `msienumex` と合わせて 268 項目が一致した。`msiidentity` が記録した関数番号 71、72、95、96 も照合した。

`tools/host` の後に `tests/installer-inspect`、`tests/installer-package`、`tests/installer-database`、`tests/installer-records`、`tests/installer-linkage` を実行。未登録製品と無効ハンドルに対する `msiabsent` の 84 項目を両 ISA で記録した。参照機との比較は未反映。`tests/install-product`、`tests/install-clients`、`tests/install-selected-client`、`tests/install-tenants` も実行。自作のマシン登録と機能選択の試験で導入媒体を外し、`msiopenid` が再起動後に製品名、言語、製造元、バージョン、読取専用 SQL ビュー、ハンドルの寿命を確認した。導入取り消し後と別の空の領域で製品は見つからなかった。第三者製品の導入結果には含めない。

### 複数行の編集と貼り付けの比較（2026-12-30）

[`f2589189` の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52714893308/job/163145933467) と照合した。`editdigit`、`editbracket`、`edithitthreshold` の折り返しと奇数幅のクリックを修正し、`editundoformat` も含む 30 本、2,575 項目が手元の Linux x86-64 の両ゲストで一致した。`tools/host && tests/multiline-edit` は参照比較外の `editrange` を含めて各 31 本。`tests/owned-document --journal` と `tests/owned-document` はそれぞれ x64 から ARM64、ARM64 から x64 の保存・再読込と両プロセスの再起動に合格。自作 RDP クライアントの journal は操作、再起動、接続コードの更新を確認した。

[`e4782763` の補助機](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52715581059/job/163148241696) の `editpaste` は 4 回目の貼り付けで直前と同じ 6 項目を記録し、3 項目が期待と異なった。同じハッシュの前後の実行では一致。原因は未確定。使い捨ての補助機でこの 96 語すべてが一致した場合だけ既存の再試行対象に追加した。値が違うままなら失敗する。

### 初回の待機と完了通知の抑止（2026-12-30）

[`6e0ac8ed` の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52717752696/job/163155551369) と `rangedrain` は 88 項目一致。`rangeattach` は 87 項目中 13 項目に差があった。初回待機とモード変更を修正し、手元の Linux x86-64 の両ゲストで 13 本の計 985 項目が一致。`rangeinitial` は 14 通りの作成・再オープン・複製、各 6 項目を追加。参照比較は未反映。

`tools/host` の後に `tests/file-ranges`、`tests/file-identity`、`tests/file-positions`、`tests/native-dequeue`、`tests/dirwalk`、`tests/stream-io`、`tests/file-hints` が通過。`tests/native-entrypoints` の完了関数、入出力、ポート、名前付きパイプ関連の 109 本は開発ビルドで両 ISA の 218 レコードが一致。4 セッションでのロック解放と改名、同時待機も通過した。別途 [`c241ae3e` の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52707866514) を `tools/ci-log 52707866514 | tools/compare` で照合し、合計の試験で Linux と補助 Windows の全 208 組が一致した。

### 大容量キャッシュからの製品照会（2026-12-30）

[`07cc7889` の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52719398940/job/163161070498) で、`msiabsent` は非 16 進の識別子に対する A/W 版のエラー 2 項目に差があった。修正後は両ゲストで全 84 項目が一致。追加の `msicodelen` は異なる位置の文字と長さの 90 項目で、参照照合は未反映。`tests/installer-inspect`、パッケージ、データベース、レコード、媒体、CAB、製品、機能選択、領域分離と自作サービスの試験も通過した。

手元の Linux x86-64 で `tools/host && tests/install-cache && tests/install-cache --limit` を実行。旧実装では約 2 MiB の自作製品を開く時点で `msicachedopen` が 2 で終了した。修正後は全 5 媒体で元の媒体を外し、両 ISA から二重に開き、日本語、ファイル名、サービス名、ハンドルを閉じる順序、解放後の再取得を確認した。下表は再読込 PE 起動から終了までの各 1 回の実測。自作インタープリター、正常終了 0、標準出力は製品コードに応じて X または A。ハッシュは [PE](../tests/msicachedopen/SHA256SUMS) と [媒体](../tests/msicache/extents.txt) で固定した。導入に費やした時間とピークは別計測である。

| 媒体 ISA | バイト | 照会 PE | 出力 | 経過 ns | CPU µs | ピーク KiB |
| --- | ---: | --- | --- | ---: | ---: | ---: |
| x86_64 | 2261504 | x86_64 | X | 93515337 | 110000 | 9380 |
| x86_64 | 2261504 | aarch64 | X | 106684480 | 150000 | 9772 |
| aarch64 | 2262016 | aarch64 | A | 85865707 | 100000 | 9120 |
| aarch64 | 2262016 | x86_64 | A | 93683188 | 140000 | 9880 |
| x86_64 | 171610112 | x86_64 | X | 131031393 | 160000 | 10268 |
| x86_64 | 171610112 | aarch64 | X | 166596234 | 220000 | 10304 |
| aarch64 | 178188288 | aarch64 | A | 129688292 | 140000 | 10572 |
| aarch64 | 178188288 | x86_64 | A | 135695968 | 140000 | 10408 |
| x86_64 | 268435456 | x86_64 | X | 185384749 | 260000 | 11076 |
| x86_64 | 268435456 | aarch64 | X | 188939257 | 220000 | 9260 |

[`f2589189` の Windows 11 ARM64 25H2 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52714893308/job/163145933002) の編集 30 本も 2,575 項目が一致。[再実行後の `e4782763`](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52715581059) は補助 Windows と Linux の合計試験が 208 組一致。編集、製品照会、範囲ロックなど両比較機の記録を再照合した 45 本、3,670 項目の判定を補助 ARM64 でも有効にした。`ntbyte` は書込競合時の状態欄 4 項目に両比較機間の差が残る。

### 同期オープンと即時完了（2026-12-30）

[`4e6b869e` の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52722016092/job/163169880016) の `rangeinitial` は初回待機、即時取得、通知モード変更と解除の 27 項目に差があった。修正後は手元の Linux x86-64 の両ゲストで 14 本、1,069 項目が一致。`tools/host` に続けて `tests/file-ranges`、`tests/file-identity`、`tests/file-positions`、`tests/native-dequeue`、`tests/dirwalk`、`tests/stream-io`、`tests/file-hints` を実行した。`tests/native-entrypoints` の入出力関連 109 本の 218 レコードも最適化ビルドで一致。

両補助機とも NTFS。`ntbyte` の書き込み競合は比較した [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52714893308/job/163145933002) の 7 記録で状態欄が `0xc0000054` と転送数 0 に変わり、[Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52717752696/job/163155551369) の 12 記録では初期値を保持した。戻り値は同じ。追加の `ntconflict` と `rangefast` は計 184 項目を両ゲストで比較し、副作用を含めて記録。Windows 照合は未反映。

### 未定義命令の通知と再開（2026-12-30）

変更前の `ed294d8f` は自作 `udfault` の最初の UD2 と UDF #0 で各 255、出力なし。手元の Linux x86-64 で `tools/host && tests/illegal-opcodes` を実行し、変更後は両 ISA で各 56 項目が一致。各 5 回の発生位置、ベクターハンドラーの優先順位、登録解除、PC と戻り値を書き換えた後の再開を検査した。ハンドラー未登録の場合は両方で 255 と出力なしを維持し、例外コード 0xc000001d と PC（AMD64 は 0x140001004、ARM64 は 0x14000100c）を確認した。`tests/bits.c` はフラグとレジスターが保たれることと、UDF の即値 0、中間値、65535 を検査する。

`tests/handlers`、`tests/fail-fast`、`tests/lookup-faults`、`tests/resume-faults`、`tests/denied-access`、`tests/guard-reload`、`tests/page-permissions` に合格。補助 Windows ではハンドラーを登録する経路だけを比較し、結果は現時点では未反映。

### MsiOpenProduct の波括弧と製品コード（2026-12-30）

[Server 2025 x64 1 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52723740504/job/163175704106) と [2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52724978936/job/163179899154) で `msicodelen` の全 90 項目が一致した。参照側は 38 文字でも外側の波括弧が壊れた場合に 87、内側の不正文字には 1605。出力のハンドルは保たれる。以前の実装と異なった 8 項目を修正し、サーバーの参照試験でも検査する。

`tools/host && tests/installer-inspect && tests/install-clients && tests/install-product` で再試験できる。手元の Linux x86-64 で自作 x64・ARM64 PE の `msicodelen` 90 項目と `msiabsent` 84 項目を両方とも上記参照値と照合した。サービスと製品の作成・照会は自作の MSI を使った独立した試験。日本語版 Windows 11 の実測は未検証。

### 正規化データ、Win32 と例外の比較（2026-12-30）

手元の Linux x86-64 で `tests/unicode-conformance /path/to/ucd17` を実行。UCD 17.0.0 の 20,034 行について 5 列 × 4 形式の計 400,680 件が一致。Part 1 の対象外でサロゲートを除いた全スカラーにも 4 形式を適用し、4,379,912 件で元の値を保持した。`tools/unit` の短い試験では正規順序、合成を妨げる同じ結合クラス、半角カナとハングル、作業領域の上限、領域末尾のサロゲート、別アドレスへの出力を確認。生成入力 5 ファイルを作業用に複製して 1 件ずつ変更した場合、すべてハッシュ検査で拒否した。

`tools/host && tests/normalization`。自作 9 種各 2 ISA の PE で 818 項目ずつを確認。`normforms` 88、`normlimits` 94、`normerrors` 90、`normexports` 89 の計 361 項目は [Server 2025 x64 の 1 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52726945719/job/163186513601) と [2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52727425274/job/163188120193) とも一致した。残る 5 種 457 項目はこの時点ではゲスト間の一致のみ。参照機と同じ ISA の PE だけを Windows 上で実行した。日本語版 Windows 11 の NLS バージョンと結果の一致は未検証。

[Server 2025 x64 の例外試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52725783775/job/163182608366) でも `udfault` の 56 項目が一致した。直近で 4 ジョブの全記録を集計した [dbbd51f1](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52716089416) は `tools/ci-log 52716089416 | tools/compare` で合計 PE の Linux 記録 352、Windows 記録 104、比較 208 組が一致。いずれもホステッドランナーを使用。

### CRT の文字比較の整数値（2026-12-30）

`dbbd51f1` の [Windows 11 ARM64 25H2 26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52716089416/job/163149958356) と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52716089416/job/163149958753) で、自作の UCRT と MSVCRT 用の各 5 種（`lex`、`cnt`、`bytes`、`limits`、`ends`）を採取した。手元の Linux x86-64 で対応する同一 PE の SHA-256 を確認し、両ゲストでそれぞれ 900 項目が参照値とビット単位で一致した。これらの比較を参照 CI にも追加した。

`tools/host && tests/universal` で再現する。追加の `ucrtshift` と `msshift` は左右の開始位置、整列の前後、比較数 15・16・17 を変え、1 種 90 項目の符号を両 ISA で比較する。`tools/unit` の `arena` では等しくない 65,280 組のバイトと 2 通りの後続値について大小関係と範囲を検査し、ガードページへ状態を残さないことを確認した。日本語版 Windows 11 26H2 は未検証。

### 同期ファイルの競合時点と成功時点（2026-12-30）

`tools/host && tests/file-ranges` で検査する。手元の Linux x86-64 で x64・ARM64 PE が出力した値を [Server 2025 x64 1 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52724978936/job/163179899154) と [2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52725783775/job/163182608366) と照合。`rangefast` は修正前の差 3 件を解消し 92 項目一致。`ntconflict` は修正前の差 17 件のうち 15 件を解消し 90/92 項目一致。後者の 2 件は成功時に状態ブロックのオフセット 4 の値が 0 になる場合。先行する 14 種 1,069 項目の一致も維持した。`rangeattach` と `rangedrain` の 175 項目は [Windows 11 ARM64 25H2 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52717752696/job/163155550759) とも合った。`ntbyte` は同環境で競合書き込み時の状態とバイト数に 4 件の差が残る。OS ビルドと CPU の効果は切り分けていない。

自作の `ntcompletion` と `ntoffset` は成功・EOF・競合の順に位置、状態ブロック、ファイルとイベントの待機を記録する。既存の NT 直接呼出しに加えて同期ハンドルと Win32 OVERLAPPED の組み合わせを比較できる。試験対象は各プロセスの作業ディレクトリに作る 1 ファイルと無名イベントだけ。

`63b1790c` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52732046487/job/163203742166) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52732046487/job/163203742300) は `tools/unit` 中の終了コード 62 で停止した。`cfbf01a9` にも同じ失敗が残った。手元で `objects` の `tests/byteranges.h` 旧 61 行目に再現した。明示位置 0 からの読み取りが拒否された後も現在位置 4 のままという古い期待値を、参照機の観測に合わせて修正した。初期位置、重複したハンドル双方から見える位置、シグナル、書き込み競合でのファイル内容とリビジョン保持、モード 0 も検査する。単体試験は起動する名前をログに残す。手元の再試験で `cpu`、`objects`、`scm`、`peinventory` を確認した。

### クリップボードの複数形式（2026-12-30）

[Server 2025 x64 の参照記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52732529779/job/163205375529) の PE ハッシュを照合した。手元の Linux x86-64 で `tests/clipboard-formats` を実行し、x64・ARM64 それぞれ形式名 88、所有権と列挙 90、文字形式 90、バイナリ 80、更新形式一覧 90 の計 438 項目が一致した。短い形式名バッファを上書きしないこと、閉じた際の列挙順と更新回数、変換した文字データを 2 回読んだ際のハンドルの差を修正した。

`clipwrite` と `clipview` は別プロセスで日本語の原稿と 257 バイトの文書を渡し、CP932、UTF-16、ロケール、元のバイト列を確認する。受信側が 5 バイトの返答に置き換え、元の所有者は同期通知を処理してから読み戻す。両 PE の組合せ 4 通りを双方の起動順で確認した。長いデータの再要求、同名形式の大文字小文字、置換後の旧形式の消去を含む。`tests/shared` も通過。`cliprepeat`、`cliplisten`、`clipmix` は占有の重複、通知、異なる文字データの合成元を比較する追加の観測用。日本語版 Windows 11、実機 ARM64、顧客間の隔離はこの記録では未検証。

[別の Server 参照試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52732046487/job/163203742457) で `editclimit` の最初の貼り付けが選択部分の削除で終わり、後続の貼り付けで挿入された。観測した [全レコード](../tests/editclimit/first-deleted.txt) と完全一致した補助 Server x64 の使い捨て環境に限り再試験する。初回のログを残し、通常の期待値に一致しないままなら失敗とする。

### 正規化の再試行と非文字（2026-12-30）

`tests/normalization` の 9 試験 818 項目は、手元の Linux x86-64 で実行した両 PE と [Server 2025 x64 の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52730660983/job/163199085361)・[その再測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52733000639/job/163206994677) が一致。各比較は SHA-256 と 96 DWORD 全体を含む。旧版で残っていた容量不足時の書き込み内容、再試行の見積もりと不正入力のエラーの差を修正した。`tests/unicode-conformance` を再実行し、Unicode 17.0.0 の 20,034 行、400,680 変換と残りの 4,379,912 ケースを確認した。Unicode の適合試験は Windows のバッファ契約とは別に評価する。

`tools/abi-probe normreserved normshort normtail normmixed` は前回と同じ LLVM 18.1.3 と自作の宣言・DEF を用いる。いずれも Normaliz と Kernel32 に計 7 関数だけをインポートする。手元の双方の PE で追加の 90、90、90、92 項目が一致した。これは Windows 11 の結果に含めない。

`87f9a852` の手元の最適化ビルドで `tests/clipboard-formats`、`tests/shared`、`tests/file-ranges`、`tests/normalization`、`tests/system-services` と `tools/unit` の 68 種を確認した。`a177e194` では以前失敗した [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52733000639/job/163206994184) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52733000639/job/163206994725) の CI も成功した。

### 読み取り競合時の完了状態（2026-12-30）

[1 回目の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52732046487/job/163203742457) と [2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52733000639/job/163206994677) で `ntoffset` の 94 項目は一致した。初回のジョブは別試験 `editclimit` で失敗した。以前の実装は競合した読み取りでも 259 と直前の値 66 を返していた。修正後、手元の Linux x86-64 で x64・ARM64 ともに全 94 項目が両記録に一致した。`tests/file-ranges` で再現する。

同じ参照機の `ntconflict` と `ntcompletion` には、状態欄の上位 32 ビットや末尾位置に関する差が残る。上位が 0 になる場合と書き込み前の値が残る場合があり、一律に上書きする変更は見送った。追加の観測用 PE 5 種、計 464 項目は手元の両形式で一致。`tools/abi-probe ntcursor ntwarm ntblocks ntresult nteofwin` は審査済み LLVM 18.1.3、手書きの宣言と DEF、テスト専用のファイルのみを使用した。Microsoft 製のコード・素材や外部ライブラリの追加はない。

### 自作サービスの日本語名を別プロセスで照会（2026-12-30）

`tools/host && tests/service-names`。手元の Linux x86-64 で x64 登録・ARM64 再読込と ARM64 登録・x64 再読込、サービス本体もそれぞれ 2 通りの計 4 組が通過。自作の `job.exe` に限り、CP932 の作成要求、表示名「日本語 Demo」、説明「東京 Test」、必要な長さ、短いバッファの保持、保存ファイルの読み取り前後の SHA-256、再起動、起動・照会・停止順 `CDRIPSX` を確認した。別の空セッションでの未登録と共用プロセスの照会も検査した。

単体試験 `scm` は別プロセスのハンドル・異なる種類のハンドル・閉じたハンドルの拒否、長さ・要求種別の検査、アクセス拒否も確認した。実 Windows の SCM に登録する試験は実施していない。実アプリの導入状況や顧客間の隔離の合否はこの結果から判断しない。

サービス名照会の実装中に、後から追加したクリップボード要求が描画分岐に入り停止する事象を `tests/clipboard-formats` で再現した。描画用の番号を Rectangle から Present に限定し、追加のクリップボード要求をセッションの処理に渡すよう修正した。経路のない番号は診断で停止する。手元の再試験で `tests/clipboard-formats` と `tests/service-names` が通過した。

### コンソール 4 組の再試験（2026-12-30）

[0bdc7275 の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52730660983) の [Linux 生データ](console-0bdc7275-linux.tsv) と [Windows 生データ](console-0bdc7275-windows.tsv)。`tools/ci-log 52730660983 | tools/compare` で照合する。各列は 4 設定で作った同一ハッシュの PE。全 4 組で自作インタープリターを使い、`ABC` は出力 198、終了 198、`zzzz` は出力 488、終了 237。時間と CPU は各 88 件の中央値、RSS は最大値。単発コンソールの値である。

| ホステッド Linux で見える CPU | PE | 合格 | 経過 ns | CPU µs | RSS KiB |
|---|---|---:|---:|---:|---:|
| AMD EPYC 9V74 | x64 | 88/88 | 860872 | 952 | 1660 |
| AMD EPYC 9V74 | ARM64 | 88/88 | 865770 | 955.5 | 1660 |
| Arm 0x41 / 0xd49 | x64 | 88/88 | 1284604 | 1365 | 1208 |
| Arm 0x41 / 0xd49 | ARM64 | 88/88 | 1250471 | 1330.5 | 1208 |

参照機は Server 2025 x64 26100.34034 en-US と Windows 11 ARM64 25H2 26200.10251 en-US。各 52 件と Linux 2 ホストの対応する 208 組で出力・終了コードが一致。物理ホスト、対象の日本語版 Windows 11、Kubernetes、常駐デスクトップの性能はこの測定に含まない。

### 正規化とクリップボードの追試（2026-12-30）

[Server 2025 x64 での記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52737260615/job/163221367466) と [別実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52736421583/job/163218574385) の 13 試験 1,180 項目に、修正後の手元の x86-64 Linux 上の両 PE の記録が一致した。`tests/normalization` のうち先行 9 試験 818 項目は [Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52730660983/job/163199085196) とも一致した。

`tests/clipboard-formats` に再オープンと複数形式を追加。64 + 91 項目で Server 2025 x64 と一致した。`cliplisten` は同じ形式を 2 度書いた後の通知の検査に相違があり、追加の `clipnotice` でメッセージの各欄を分離して観測する。`normastral`、`normreorder` も観測用。これら 3 本の結果は一致件数に含めていない。

### ハンドルの複製と同期完了（2026-12-30）

`tools/host && tests/file-ranges`。手元の Linux x86-64 の両 PE で単独試験 23 本の 1,903 項目が [Server 2025 x64 の初回](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52737260615/job/163221367466) と [再測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52738944188/job/163227003176) に一致した。`ntconflict` と `ntcompletion` の既知の差を修正。ファイル全体で履歴を共用すると `rangefast` で 9 項目ずれたため、同じオープンを参照するハンドルの間だけで共有した。`tests/handletable.c` で拒否後の状態、応答用フラグ、複製と 4,096 回のスロット再利用を確認した。

`tools/abi-probe ntcoldclose ntzerofast ntgrow ntmode ntduppos` は再オープン、ゼロ長、伸長、通知モードの拒否、複製の追加観測。各 92 項目で手元の x64 と ARM64 が一致した。参照機との一致件数には加えていない。

同じ最適化ビルドで `tests/file-identity`、`tests/file-positions`、`tests/native-dequeue`、`tests/dirwalk`、`tests/stream-io`、`tests/file-hints` が通った。`tests/native-entrypoints` の exwrite ～ anapcevent の 109 本、2 形式の計 218 記録でも回帰を認めなかった。

### 編集欄と親ウィンドウが開いたクリップボード（2026-12-30）

[8ceb9294 の Linux 2 ホスト](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52740380185) で `editclock` が失敗した。親が開いた状態で子の EDIT に `WM_COPY` を送った場合に、同じウィンドウの再オープンとして扱ってしまった。内部のコピー・切り取り・貼り付けに子のスロット番号を付け、親の再オープンと区別した。公開するウィンドウ ID は引き続き仲介側で決める。子に対する外部からの直接の `OpenClipboard` は未対応。

修正後、手元の Linux x86-64 で既存 `tests/native-entrypoints` の editmeta ～ editsaturate の 38 本、両 PE 計 76 件と `tests/clipboard-formats`、`tests/shared`、`objects` の単体試験が通った。`editclock` は [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52730660983/job/163199085196) と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52738944188/job/163227003176) が記録した 25 項目と一致。期待値は変更していない。

### 仮想サービスの一覧と再開（2026-12-30）

手元の Linux x86-64 の最適化ビルドで `tests/service-enumeration` を実行。x64 と ARM64 のクライアントと共用サービスホストの計 4 組が通った。空の状態、停止中のみ、起動中 5 件、両方の計 6 件を比較した。自作サービスを登録した PE と別 ISA のクライアントから日本語の表示名を照合し、読み取り前後で保存領域の SHA-256 が変わらないこと、別の新規セッションに登録が現れないことを確認した。

- A/W の通常・拡張形式で 1 件単位に分割した列挙と一括取得を比較した。種別、状態、必要量、終了後の再開値、バッファ境界、アクセス拒否、クローズ後のエラーを検査。個別の状態照会と PID も突き合わせた。
- `tests/scm.c` で別プロセスのハンドル、列挙権だけでの作成拒否、照会不可のサービスを含む一覧、範囲外の再開値、入力ペイロードを検査した。`scm`、`objects`、`peinventory`、`boundary` の単体試験が通った。
- `tests/service-names`、`service-description`、`service-persistence`、`service-group`、`service-query`、`network-services`、`system-services`、`driver-service`、`clipboard-formats`、`installer-inspect` が通った。Windows の SCM に登録・照会は行っていない。対象 Windows 上での列挙比較は未検証。

追加観測は `clipcount`、`normreplace`、`normblock` 各 90 項目。両形式で手元の記録が一致。先の [Server 2025 x64 の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52740380185/job/163231826826) で判明した通知や結合文字を含む短い出力の差を切り分ける。この実行の Linux 2 ジョブは前節の編集欄の問題で失敗している。

### ANSI サービスと 4 種の制御ハンドラー（2026-12-30）

手元の Linux x86-64。`tools/host && tests/service-dispatch` は制御 PE とサービス PE の 4 組で通った。単独サービスは従来型で `CDRIPSX`、UTF-16 で作成した登録名「日本語」を CP932 で受け取り拡張型で制御した場合は `CDJIPSX`。登録前、異なる名前、二重登録をエラーにした。共用プロセスでは 4 つの登録（A、W、ExA、ExW）を同時に使い、指定順 2 通りで `dacbABCD2013X`。最初と最後のスレッド、サービスごとの開始と状態照会、停止、重複名の拒否を確認した。参照機の SCM は操作していない。

同じ最適化ビルドで `tests/control`、`tests/service-enumeration`、`tests/service-names`、`tests/service-description`、`tests/service-persistence`、`tests/service-group`、`tests/service-query`、`tests/network-services`、`tests/system-services`、`tests/driver-service`、`tests/clipboard-formats`、`tests/installer-inspect` も実行した。

### 追加引数を渡すサービス（2026-12-30）

`tools/host && tests/service-arguments`。手元の Linux x86-64 で、制御側と受信側が x64・ARM64 の 4 組を実行。各組で Unicode 単独、ANSI から Unicode、共用プロセスの登録順 2 通りを検査した。順に `CWwX`、`CAaX`、`CABbaX` が得られた。空文字、空白入り、東京、補助面、16 個かつ 2,048 バイト、2 バイト超過、NULL の混入、開始後の引数の寿命、同居するサービスごとの区別を検査した。実 Windows の SCM では未比較。

単体試験 `scm` で終端・個数・容量の検査、別の起動経路から受け取れないこと、配列の消去とドライバーへの引数抑止を確認した。`objects`、`peinventory`、`boundary` に加え、前節の最適化ビルドで実行した 13 系統を再実行して通過した。

### コンソールの再比較（2026-12-30）

[dcd2b779 のホステッド 4 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52737260615)。`tools/ci-log 52737260615 | tools/compare` で [Linux](console-dcd2b779-linux.tsv) と [Windows](console-dcd2b779-windows.tsv) の 208 組の一致を確認した。Windows は Server 2025 x64 26100.34034 en-US と Windows 11 ARM64 26200.10251 en-US。Linux は全組で自作インタープリター。各行の時間と CPU は中央値、RSS は最大値。物理ホスト、日本語版 Windows 11 26H2、デスクトップ常駐時の値は未測定。

| Linux の表示 CPU | Windows PE | 合格 | 経過 ns | CPU µs | RSS KiB |
|---|---|---:|---:|---:|---:|
| AMD EPYC 9V74 | x64 | 88/88 | 848035 | 937.5 | 1660 |
| AMD EPYC 9V74 | ARM64 | 88/88 | 839287 | 925.5 | 1660 |
| Arm 0x41 / 0xd84 | x64 | 88/88 | 710442.5 | 764 | 1268 |
| Arm 0x41 / 0xd84 | ARM64 | 88/88 | 698319 | 749.5 | 1268 |

### Windows 11 と補助参照機のファイル完了の差（2026-12-30）

`tools/host && tests/file-ranges` を手元の Linux x86-64 で実行した。両 PE で各 28 本、2,363 項目を照合し、所有者と別プロセスの組を入れ替える並行試験も通過した。

- 23 本、1,903 項目が [Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52737260615/job/163221367457) と一致した。このうち `ntbyte`、`ntconflict`、`ntoffset`、`ntblocks`、`ntresult` で同期書き込みの競合後の 66 項目、`rangeinitial` で非同期用ファイル作成直後の 6 項目は [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52742984069/job/163240605996) と異なる。後者を各ディレクトリの `expected-server.txt` に保存し、CI では参照機別に全欄を検査する。
- 残る `ntcoldclose`、`ntzerofast`、`ntgrow`、`ntmode`、`ntduppos` の 460 項目は同じ Server と [その前の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52741826303/job/163236679288) に一致した。Windows 11 の照合は別途必要。
- 同じビルドで `tests/file-identity`、`tests/file-positions`、`tests/native-dequeue`、`tests/dirwalk`、`tests/stream-io`、`tests/file-hints`、`tests/native-entrypoints` の exwrite から anapcevent までの 218 記録を確認した。物理 ARM64 と Windows 11 日本語版は未検証。

### 結合記号とクリップボード通知の再測定（2026-12-30）

`tools/host && tests/normalization && tests/clipboard-formats`。手元の Linux x86-64 上の x64 と ARM64 の両形式で、正規化 17 本 1,540 項目、クリップボード 10 本 829 項目が [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52742984069/job/163240605996) と [再実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52744099764/job/163244370417) に一致した。[Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52737260615/job/163221367457) の同じ PE がある 21 本 1,829 項目も一致。残る 6 本は `normastral`、`normreorder`、`normblock`、`normreplace`、`clipnotice`、`clipcount`。日本語版での実測はない。

`normblock` の `o`、U+0302、U+0300、U+0315、U+0323、`Z` に出力 2 単位を指定すると、途中結果の先頭は U+1ECD。全体の正規化を先に行うと U+1ED9 になり差が出た。`clipcount` では、空の状態、独自形式 1～3 個、テキストと自動追加形式を組み合わせたときの通知を照合した。`tests/mailbox.c` ではキュー満杯、再オープン、空の通知を検査する。

`tools/abi-probe normstack normshift cliplate` で追加観測用の PE を再生成できる。各 90、90、88 項目は両形式で一致した。Windows 比較件数には含めていない。

同じ最適化ビルドで `tests/shared`、`tests/service-names`、`tests/file-ranges` と書き手・読み手の 4 組を両方の起動順で確認した。`tests/unicode-conformance` は UCD 17.0.0 の 20,034 行、400,680 変換と残りの 4,379,912 項目が通った。

### 制御ハンドルと一時停止（2026-12-30）

`tools/host && tests/service-pause`。手元の Linux x86-64 で制御側・サービス側の x64 と ARM64 を全 4 組で実行した。単独ホストと、登録順を入れ替えた共用ホスト 2 通りの計 12 セッションが通った。

- 自作サービスが一時停止への移行中（6）、再開への移行中（5）を報告した後、制御側が名前付きイベントで次の報告を許可するまで待機させた。PID、チェックポイント、待ち時間の目安、受け付ける操作と列挙結果を確認した。最後は一時停止中（7）に停止し、共用ホストでは同じ PID の相手も独立して照会・停止した。
- 権限不足（5）では出力の番兵が残り、受け付けない制御（1052）と停止済み（1062）では最新の状態を取得した。仲介側 `tests/scm.c` で不正な状態報告、未登録時の 1061、ドライバーの権限拒否も検査した。
- 最適化ビルドで `tests/service-{arguments,dispatch,enumeration,names,description,persistence,group,query}`、`tests/control`、`tests/{network-services,system-services,driver-service,clipboard-formats,installer-inspect}` が通った。新規 PE は互換環境専用。実 Windows でのサービス登録と物理 ARM64 は未検証。

### サービスから仮想レジストリを再読込（2026-12-30）

`tools/host && tests/service-pause` の改訂版を手元の Linux x86-64 で実行し、全 4 組、各 3 通りが通った。制御側が仮想 HKCU の値「都市」を「東京」に設定した直後は、プロセス内の設定は未読。制御 6 を受けた自作サービスが `RegGetValueW` を使い「東京」を取得した。一時停止中に「大阪」に書き換えると、通知までは「東京」、通知後は「大阪」を返した。独自制御 128 と 255 を配送し、129 のハンドラーが返した 120 では呼び出し元の出力を維持した。グループの別サービスが受け付けない制御も拒否した。

`tests/scm.c` では 0～511 と上位ビットを含むコード、権限の取り違え、設定通知の受付の切り替えを検査した。上記 15 組の最適化ビルドの再試験も通った。ホストのレジストリとサービスにはアクセスしていない。

### イベントログの読み書き（2026-12-30）

手元の Linux x86-64 で `tools/host && tests/event-logs` を実行した。x64 と ARM64 の書き手と読み手を全 4 組、4 セッション同時に動かした。SHA-256 の照合後に生成した各 17 バイトが同じセッションの相手を経由して戻った。日本語の CP932・UTF-16、空の挿入文字列、時刻、仮想マシン名、順方向・逆方向の読み取り、シーク、短いバッファーからの再試行も確認した。

単独の両形式では 20 件の書き込み後に最新 16 件が残った。読み取り末尾からの追加、用途違い・解放済みのハンドル、SID の長さと変換後の配置を検査した。`tests/eventlog.c` では別の所有者からの操作、不正なレコード 12 種、上限ちょうどの 4,096 バイト、ハンドル枯渇と再利用を検査した。同じビルドで先のサービス関連の 15 組も通った。物理ホスト、実 Windows のイベントログ、顧客間の隔離は未検証。

### 連続した通知と結合記号の追加観測（2026-12-30）

`tests/clipboard-formats` の `cliplate` は 2 回連続で異なる形式数を公開し、読み出しの時点で先の通知が書き換わらないことを検査する。手元の両 PE の 88 項目が [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52747235238/job/163254924534) と [再実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52748291064/job/163258494986) に一致した。

同じ参照機の `normstack` と `normshift` では 8 項目が異なった。最終的な合成結果が収まる場合でも出力の先頭と再試行時の長さが変わる。対象の文字で終了、後続文字あり、分解済みの入力を `normtight`、`normspare`、`normchain` に分けた。各 90 項目は手元の 2 形式で一致。Windows との照合は未了。

### 2026-12-30 停止理由を渡す制御

手元の Linux x86-64 で `tools/host && tests/service-reasons`。制御側とサービス側の 2 ISA 全 4 組で、単独 4 条件と共有 2 順序、計 24 回成功した。共有時は同一 PID の 2 サービスを順に止め、各キーと理由を System ログから読み戻した。CP932 の東京、UTF-16 の絵文字、コメント省略、独自理由と 126 文字に対応。127 文字や無効な区分、権限不足、停止済み、非対応の制御では新規記録なし。停止中と停止済みの状態、出力域の前後も確認した。

`tools/unit` の `scm` では仲介側の長さ超過、余分な終端、不正な UTF-16、理由の範囲と記録位置を検査した。自作 PE と独自のイベント形式に限る。物理 ARM64 と Windows 11 日本語版は未検証。

### 2026-12-30 ログの変更通知

手元の Linux x86-64 で `tools/host && tests/event-logs`。両 ISA の `pulse` で、待機者がいない場合のリセット、手動の 2 人同時解放、自動の 1 人ずつの解放、権限と無効ハンドルを確認した。`logsource` と `lognotify` は書き手と読み手の全 4 組を同時に起動し、各組でランダムな 17 バイトを 17 件の通知と記録から復元した。容量 16 件の循環後も一致。最適化なしでも同じ試験を 5 回繰り返した。

`tools/unit` の `objects`、`eventlog` で、全条件待ちが未成立の時、セマフォの残数、待機結果の回収、別ログや不正な記録で起床しないこと、購読解除と切断時の参照解放を確認。ホストのイベントログに書き込む試験はしない。Windows 11 日本語版と物理 ARM64 は未検証。

### 2026-12-30 Windows 11 ARM64 の追加照合

[20f18660 の Windows 11 ARM64 25H2 英語版 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52745153816/job/163247938202) の記録を各 PE の SHA-256 と照合した。`ntcoldclose ntzerofast ntgrow ntmode ntduppos` の 460 項目、`msiabsent msicodelen` の 174 項目、`normastral normreorder normblock normreplace` の 360 項目、`clipnotice clipcount` の 180 項目、計 13 本 1,174 項目が現行の期待記録と一致した。[別の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52751238142/job/163268450156) でもこの範囲は同じ。`tests/record-reference.ps1` の両参照環境で比較する。対象日本語版との一致は未確認。

### 2026-12-30 正規化の途中経過と正確な容量

手元の Linux x86-64 で `tools/host && tests/normalization` と同じ設定の最適化ビルドと最適化なしで両形式を実行した。`normstack normshift normtight normspare normchain` の既知の差は修正前の 39 項目から 0 になった。戻り値、最終エラー、残った文字と書き込み先の番兵を比較している。

|比較先|照合できた正規化 PE|一致した項目|
|---|---:|---:|
|[Windows 11 ARM64 25H2 英語版 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52747235238/job/163254925263)|19|1,720|
|[Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52751238142/job/163268450156)|22|1,990|

この Windows 11 のジョブは `normtight normspare normchain` の追加前。別に `cliplate` の 88 項目は両参照環境で一致した。追加した `normspill normlate` は先行して手元の両 PE で 180 項目が一致。Windows 11 日本語版は未検証。`tests/unicode-conformance` で Unicode 17.0.0 の 20,034 行、400,680 変換、残る恒等変換 4,379,912 件に合格。`tools/host aarch64` と静的 ELF 監査にも合格し、手元での ARM64 ホスト実行は未検証。

### 2026-12-30 コンソールの再照合

[20f18660 の検証](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52745153816) を `tools/ci-log 52745153816 | tools/compare build/check-20f18660` で再現できる。今回、再取得時に通信が切れたため、成功した同一ジョブの取得済みログとジョブ情報を使って照合した。Linux の各ホスト × 各 PE で 88 回ずつ計 352 回、Windows 参照 104 回、共通入力の 208 組が一致した。クラウド CI の CPU 別結果であり、顧客の物理ホストや日本語版との比較は残る。

### 2026-12-30 サービス設定の変更と再起動

手元の Linux x86-64 で `tools/host && tests/service-settings` と同じ最適化設定および最適化なしで、登録側とサービス側の全 4 組を実行した。再読込側は登録側と異なる ISA。無効で登録、起動拒否 1058、A 版で手動化して東京に改名、実際のサービス起動、実行中に W 版で大阪 記録に改名して無効化、停止、保存と読み戻し、自動化と再起動、削除後の 1060 が通った。権限不足、設定の一部が無効、未対応の変更、無効状態の自動起動拒否を経ても保存領域の SHA-256 は変わらない。別のスコープでは同じ登録を参照できなかった。

単体試験 `scm` で別の保存名と競合する場合、共有プロセス、権限、壊れた表示名、保存イメージの起動条件を検査した。いずれも仮想 SCM と自作の PE の試験。外部アプリの導入、物理 ARM64 と Windows 11 日本語版での一致は未検証。

[61b526e5 の Windows 11 ARM64 25H2 英語版 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52751238142/job/163268450768) が完了した。正規化の残り 3 本も含め、22 本の PE のハッシュと 1,990 項目が一致した。両参照環境の判定に `normtight normspare normchain` を含めた。

### 2026-12-30 サービスの依存元を照会

手元の Linux x86-64 で `tools/host && tests/install-requirements`。サービスとインストーラーの ISA を入れ替えた全 4 組で自作 MSI の導入前に 0 件、保存後は停止中の 1 件、再起動後は実行中の 1 件を、4 つの依存先から A/W 両版で確認した。保存後と再起動時の読み手は両 ISA。逆向きの関連と無関係なサービスは 0 件。短いバッファの保護、必要量、状態の絞り込み、誤ったハンドル、権限、保存領域の不変性を確認した。`tools/unit` の `scm` では状態へのアクセスを拒否したジョブを非表示にし、他プロセスの番号や不正な長さの指定を検査した。Windows の実サービスは操作していない。

手元で `d1d8a5c8` の `tests/native-entrypoints` が完走し、各 ISA 2,074 本が 96 語などの記録を返した。既存の比較条件には TMP、ファイル通知のアラインメント、ハンドル、折り返し、画像の色、仮想時計などの差がある。折り返しの追加観測 3 本は `build/inchiki --font fonts/IB16.ibf tests/txsqueeze/x86_64.exe | od -An -v -tu4` の要領で実行し、両形式の計 270 項目が一致。`txtailwrap` の CR/LF を含む文字幅取得では欠字の診断が出る。Windows との照合はこれから。

[918842da の ARM64 参照ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52746270526/job/163251674016) はノート試験の途中で 90 分の上限に達した。このジョブは未完了とし、後続の [7d02365f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52747235238) と [61b526e5](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52751238142) で 4 ジョブの成功を確認。今後の ARM64 参照ジョブに限り全体を 120 分にした。個別プロセスの制限、実行前のファイアウォール検査、照合項目を維持する。

### 作業記録を異なる ISA の 2 窓で使う

2026-12-30、手元の Linux x86-64 コンテナで `tools/host`、`tools/unit` で用意したバイナリと独自の両インタープリターを使用。`tests/worklog-ui` で [固定 PE 2 本](../tests/worklog/SHA256SUMS) の起動順と入力役を独立に変更。4 配置それぞれで再起動時に役を交換し、[18 種の画面](../tests/worklog/frames.sha256) と保存した 6 行の全バイトが一致した。`tests/rdp-check` も 11 構成を完走した。自作クライアントとローカルソケットによる試験。Windows 標準クライアント、物理機、Kubernetes への接続は未検証。

| 操作 | 確認した範囲 |
|---|---|
| 起動 | 入力と履歴を別の PE で開き、入力側にフォーカス |
| 操作 | 空文を拒否。日本語の記録、種類変更、3 件の連続送信、行選択、コピーと貼り付け、絞り込み |
| 保存と再読込 | 情報 4 件に絞って保存し、注意と異常を含む全 6 件を確認。保存分を開いたまま新しい記録を受けても表示を維持 |
| 切断と再接続 | 選択行とスクロール位置を維持 |
| 再起動 | 今回の履歴は 0 件。保存した 6 件を開き、F5 で今回の 1 件に切り替え、再度保存分を読込 |
| 同時利用 | 同一デスクトップの x64 と ARM64 の 2 プロセス |
| 顧客間の隔離 | この試験で別の顧客との隔離や運用適合性は判定しない |

### 空白の折り返しとファイル終端の再測定

`3662ccdd` の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52761834087/job/163304270612) は 3 件のファイル終端の差で失敗。出力された個々の記録を PE の SHA-256 と突き合わせた。`txsqueeze`、`txblankwrap`、`txtailwrap` の計 270 項目のうち 16 項目に差があった。行頭の区切りの処理を直した後は、手元の Linux x86-64 で x64 と ARM64 の両 PE が 270 項目一致。`normspill`、`normlate` の計 180 項目も [前回の補助参照機](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52759456281/job/163296183550) の値を含めて一致。

この Server 上で `ioeof` は終了状態 0xc0000011 で、IO_STATUS_BLOCK の初期値が残り、イベント待機は 258、コールバックは 0 回。`ioend` と `iosend` はエラー 38 でバッファの先頭は 0x55、イベント待機は 258、OVERLAPPED.Internal は 259。3 本とも、手元に保管した同一 PE の従来の x64 64 回、ARM64 58 回では通知を伴う記録だった。新しい記録は `immediate.txt` にそれぞれ 96 語すべてを残す。補助 Server x64 の NTFS に限ってその記録が完全一致した場合だけ別の新規ファイルで 1 回再試行する。再試行で本来の `observed.txt` に一致しなければ失敗する。Windows 11 と Linux の判定は変えていない。

`tools/host` 後の `tests/native-entrypoints` に新しい折り返し 6 本と `ioeofstate`、`tests/normalization` に正規化 2 本を追加。手元では描画・ファイル・完了キューの抜粋 71 本 × 2 ISA を無最適化と最適化の双方で照合した。`txleadwrap`、`txpadwrap`、`txmaxwrap`、`ioeofstate` の期待値は現時点で Linux 内の回帰試験用。最初の 3 本の Windows 測定と、開始時に保留を経たかの Windows 測定は別途比較する。従来の `txwrap` と `txwords` は幅に差が残る。

### 通知と折り返しの追試

[4ee7cb3e の Windows Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52767556954/job/163323705171) は `ioeofstate` が終了値 0xc0000005、出力 0 バイトで失敗した。新設のビルド経路に既存の [NT ファイル通知試験](#nt-のファイル通知) と同じ整列指定が抜けていた。完了関数を 16 バイト境界に配置し、ツール側で位置を確認。x64 PE は RVA 0x13fd から 0x1400 に変わり、ARM64 PE の SHA-256 は同じ。Linux の両 PE で 90 項目は変化なし。Windows 上の原因はこの時点では確定していない。

停止前に採取済みの `txleadwrap`、`txpadwrap` 計 180 項目は手元の両 PE と一致。`txmaxwrap` はすべての入力で計測幅がその環境の最長単語の幅と一致した。9 例中 X、Y、Z の幅の一致関係と指定矩形に収まるかを示す 11 項目に環境差があり、Server 用の全記録を別に保持。たとえば `XX YY ZZ` では Server の計測幅は YY だけと等しく、IB16 では 3 語すべてと等しい。行数は両方とも 3。フォントの採用や字幅の個別補正は行っていない。

### サービス状態通知（2026-12-30）

手元の Linux x86-64 で `tools/host` 後の `tests/service-notices` に相当する無最適化と最適化の実行を確認。制御側とサービス側にそれぞれ x64 と ARM64 を割り当てる 4 組、各組で単独と 2 種類の共有サービス登録順の計 12 通りが通った。最適化版はさらに 3 回の反復を完走。制御側の PE は [同じ 2 本](../tests/scnotice/SHA256SUMS) を使用した。

- 停止済みでの即時通知、状態が変わる前の再登録、待機中の別スレッドへの通知、停止前のハンドル閉鎖、発行スレッドの終了、重複登録と照会権のないハンドルの拒否を検査した。
- 一時停止と続行の保留状態、チェックポイント、実行中の PID、共有サービスの個別停止を確認。`tests/scm.c` では登録順と逆に生じた 2 件を順番どおりに受け取り、次の遷移後に最初の状態を照合した。削除保留、権限の異なる呼び出し、キャンセル後の再受信も検査した。
- 関連する 17 組の試験、仲介・スケジューラ等の単体試験 6 組と、整列修正後のファイル・完了キュー・描画 142 件が通った。自作のゲストサービスに限定した試験で、実 Windows のサービス操作は行っていない。

### サービス一覧の作成と削除の通知

`tools/host` の後に `tests/service-catalog` と `tests/install-requirements` を実行する。手元の Linux x86-64 での自作 PE による結果。Windows のサービスマネージャーには登録しない。

- 制御側と登録対象を x64 と ARM64 の 4 通りにした。各回とも「東京」の作成、削除保留、最後のハンドルを閉じてからの削除を W、A の順で受け取り、出力は `CPDCPD`。権限不足、無効なマスク、取消、二重終端、解放を検査。ここでは登録対象の PE を起動しない。
- 自作 MSI の対象 CPU とインストーラーサービスの CPU の 4 通りで、成功時は作成通知 1 回と稼働中の PID を確認。制御側の出力を含めた順序は `DRCPSX`。別の起動で反対の ISA から設定を読めた。呼出元の CPU 不一致、依存先の欠落、重複、不正な書式の合計 16 件は、通知 0 件、登録なし、保存領域の SHA-256 は前後で一致。
- `tests/scm.c` は照会権限を持たない名前の除外、変更種別の限定、上限長での通知内容の保持、管理ハンドルを閉じた時の取消を検査。実機と Windows 11 日本語版でのこの組の比較は未検証。

[3662ccdd の Windows 11 ARM64 25H2 英語版 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52761834087/job/163304270633) では、同じ PE による `normspill normlate` の 180 項目、`txsqueeze txblankwrap txtailwrap` の 270 項目を手元で修正後の結果と照合して一致した。これは文字列処理だけの比較。

上記の通知変更を含む最適化ビルドで、サービス 13 組、システムサービス 1 組、導入 7 組と `tools/unit` の 69 組が完走した。

### ファイル終端の整列修正後の観測

[a0db78e5 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52769852656/job/163331555791) は完走。`ioeofstate` の SHA-256 は `87369f38dce4fd99b764d9498adc917a530b862f80f83f7e16190f8217f5f29f`。記録 90 項目のうち手元と異なった 8 項目は次の 4 回の読出しの初回値と、そこから求めた保留フラグだった。

|空ファイルを 1 バイト読む条件|位置|手元の初回|Server 初回|両者の最終値|
|---|---|---|---|---|
|非同期 NtReadFile|0, 3|0xc0000011|259|0xc0000011|
|非同期 ReadFile|0, 7|38|997|38|
|同期 ReadFile|0, 7|38|38|38|

イベント、転送量、バッファ先頭、コールバック回数の記録はこの回では一致。初回の保留を常に再現できたとは判定しない。折り返し 5 件 450 項目と正規化 2 件 180 項目は一致、`txmaxwrap` は先述の 11 項目に差が残った。

### 待機可能タイマーと APC

手元の Linux x86-64 で同じ自作 PE を実行した。`tools/host` の後に `tests/native-entrypoints --timers`、`tests/runtime-values`、`tests/wait-packets` で再現できる。

- `timerdispatch` で x64 と ARM64 とも 46 項目が期待値と一致。手動と自動のリセット、周期通知の集約、未実行の通知の取消、発行したスレッドと引数、時刻の範囲、別の待機対象による復帰、スレッド終了を検査。Windows での比較用に同じ PE を登録した。結果は未検証。
- `timerhost` の制御側と `alarmedit` のサービス側を 4 通りに組み合わせ、別のハンドルからの再設定・取消と、リング状のキューの途中の 1 件を除いた残りの順序を確認。すべて `RCL`。終了時のサービスによる権限確認まで制御側は名前付きオブジェクトを保持する。
- `timerquota` は最後のハンドルを閉じた後も予約が残る不具合を両 PE で再現した。修正前は終了 32。修正後は上限までの 64 件、別ハンドル経由の同一タイマーの予約再利用、無関係なタイマーの拒否、再度 64 件の実行ができ、両方で `CRF`、終了 0。
- `tests/watch.c` は異なる期限の順序、既に渡した通知の再確認、別の発行者による予約の再利用拒否を人工時計で検査。単体試験 5 組と、無最適化・最適化双方の APC、非同期 I/O、完了キュー計 100 件、最適化の 12 組が完走。最後の確認と同時に別プロセスが取り消す場合の実 Windows の競合順序は未検証。

[e9c12c86 のコンソール試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52760541458) も `tools/compare` で再照合。Linux 352 行、Windows 104 行から作る同一 PE の 208 組は一致。GitHub Actions の Linux 2 CPU、Windows 11 ARM64 英語版と補助の Windows Server x64 での結果であり、今回のタイマー変更より前の実行。

### 既定のスレッドプール

`tools/host && tests/native-entrypoints --pool && tests/runtime-values`。Linux x86-64 のゲストプロセスで、両 CPU 向けの同一 PE を無最適化、最適化の各ホストビルドに渡した。

|自作 PE|検査内容|x64 と ARM64 の手元の結果|
|---|---|---|
|`poolwork`|旧式、単発、反復の各コールバック引数、作業 25 回、同期オブジェクト 4 種、待機の切離しと実行中の閉鎖|各 18 項目一致|
|`poolqueue`|2 本を同時に待機、64 件から指定した作業の 62 件を取消、他の項目の順序、実行中の終了待ち、16 個の枠の再利用|`PCQF`、終了 0|

2 本 × 両 ISA × ホスト 2 設定 × 12 回の 96 回すべて同じ出力。最適化ビルドで追加の APC・入出力等の抜粋 102 記録と 8 組の試験を確認し、`tests/worklog-ui` の 4 通りの再開も成功。単体試験は `systems localwait mailbox scm watch objects` が通った。`poolwork` だけを Windows の比較用に追加した。日本語版 Windows 11 と物理ホストでの結果は未検証。

### スレッドプールのタイマー

`tools/host && tests/native-entrypoints --pool && tests/runtime-values` で再現する。Linux x86-64 で同一 PE を渡し、最適化ありとなし、両 ISA、自作 2 本を各 8 回、計 64 回実行して出力が一致した。

- `pooltimer` は設定前、置換、停止の Ex 版戻り値、単発後の設定照会、相対、即時、UTC 絶対、待機の切離しと閉鎖の 28 項目を確認。Windows 比較にも加えたが日本語版の照合結果は未検証。
- `pooltiming` は前面スレッドが明示的に待機しない時の初回実行、既定の 2 本を別の処理に使ったまま投入と取消、3 回目での周期停止、イベントの全条件待ちを確認。全回 `BCP`、終了 0。
- 関連単体試験 5 組と最適化ビルドの 8 組、APC・入出力等の抜粋 104 記録を確認した。

先行の [a53b8696 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52775038570/job/163349283741) で `timerdispatch` の SHA-256 が `03cbcb406f068655b0b85530a9d7a1fa9d59accd15f27c7c084d83b3a6fbe693` と一致。46 項目を含む全 96 DWORD が手元と一致した。これは待機可能タイマーの比較。

### スレッドプールの待機とタイマー設定の取消

[Windows Server 2025 x64 の前回採取](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52779337276/job/163363930475) で `pooltimer` は 28 項目中 2 項目に差があり、比較ジョブが失敗した。周期タイマーを将来に設定し、`WaitForThreadpoolTimerCallbacks(timer, TRUE)` を呼ぶと、その直後の `IsThreadpoolTimerSet` と `SetThreadpoolTimerEx(timer, NULL, 0, 0)` は共に 0。手元の 1、1 を修正し、PE を再生成せず両 ISA とも採取した 96 DWORD 全体に一致した。`poolwork` 18 項目と `timerdispatch` 46 項目は [005f1776 の同環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52777030930/job/163356047809) でも一致した。

[Windows 11 ARM64 25H2、26200.10251、en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52769852656/job/163331555425) の `ioeofstate` は上記 Server x64 と全 96 DWORD が一致。Linux との差は同じ 8 項目だった。`txmaxwrap` は 11 項目に差、`txpadwrap` は 90 項目一致。同じ実行に含まれるコンソールの 208 組も照合した。いずれも日本語版 26H2 の測定には含めない。

`tools/host && tests/native-entrypoints --pool && tests/runtime-values` で再現。Linux x86-64 上で両 PE を実行した。

|自作試験|確認内容|結果|
|---|---|---|
|`poolwait`|置換と解除、再登録、自動・手動リセット、セマフォ、タイマー、相対・即時の時間切れ|各 26 項目一致|
|`poolcancel`|取消指定の有無で単発と周期、無期限と有限の登録状態を比較|各 20 項目一致。参照側は未検証|
|`poolpeer` と `alarmedit`|別プロセスが共有タイマーを変更、信号受信、登録解除、時間切れ|4 通りとも `SCT`、終了 0|
|`tools/unit` の `watch`、`mailbox`|同じ枠番号の所有者、権限、不正な要求、通知の保持、期限後の信号、全 8 枠使用中の配送|手元で成功|

修正後の最適化ビルドで上記に加えて `thread-stacks thread-copies many-waiters wait-packets event-logs service-notices system-services install-requirements` と APC・入出力等の抜粋 108 記録を確認。`pooltimer`、`pooltiming` は両 PE 各 8 回の再試験も通った。単体試験は全 69 組が成功した。

### 作業記録の対話と再接続

`tools/host && tools/unit && tools/profile --worklog` で起動、接続待機、操作、切断待機、再接続を測定する。ログの 2 行目以降はコミット、ホスト、セッション数、区間、経過 ns、合算 CPU tick、毎秒 tick 数、終了時合算 RSS と PSS（KiB）、入力件数、中央値・95 パーセンタイル・最大遅延（ns）。取得できない値は空欄。CPU とメモリには中継、仲介と各 PE の実行プロセスを含む。RSS には共有ページの重複がある。複数セッションの起動と再接続の値は全組の完了まで。CPU tick が 0 の区間は測定分解能を考慮する。

手元の x86-64 Linux で実装時に 4 回、毎回 1 組 32 件と 2 組計 64 件の画面変化を確認した。全 12 セッションで再接続時の最終表示と、その後に保存した直近 16 件の全バイトが一致した。`tests/worklog-ui` の再起動 4 通りと既存の 5 種類の `tools/profile` の動作も確認。物理ホスト、外部ネットワーク越し、顧客間の隔離全体は未検証。

[15aeaea3 の手元の 1 回分](profile-worklog-15aeaea3.tsv) は x86-64 Linux 上で測定。操作遅延は 1 組で中央値 27.36 ms、95 パーセンタイル 38.69 ms、2 組で 34.12 ms と 70.55 ms。操作区間の合計 CPU 時間はそれぞれ 1.99 秒、3.33 秒、終了時 RSS の合計は 44,272 KiB、87,960 KiB。PSS は取得できなかった。再接続は 2.68 ms、4.97 ms。PE は [共通の 2 本](../tests/worklog/SHA256SUMS)。

### 従来の待機登録

[修正後の Windows Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52782011239/job/163373028364) は成功した。`poolwork`、`pooltimer`、`poolwait`、`poolcancel` がそれぞれ 18、28、26、20 項目、`timerdispatch` が 46 項目、各記録の残りを含めて手元と一致した。

Linux x86-64 で `tools/host && tests/native-entrypoints --pool && tests/runtime-values`。`regwait` は追加前の両 ISA とも `RegisterWaitForSingleObject` の解決で停止した。同じ 2 本を使い、単発、即時と有限の期限、3 回の連続受信、実行中の登録解除、完了通知まで 30 項目が一致した。`regwaitlife` は同一のセマフォからの同時投入、2 件の完了を待つ同期解除、自己解除、未対応フラグ、16 枠の再利用で `JSR`、終了 0。両 PE × 2 本 × 実行系の最適化有無 × 12 回、計 96 回確認した。単体試験 5 組、最適化ビルドで関連 10 組と 110 記録も成功した。`regwait` の Windows 比較は未検証。

[15aeaea3 の両 Linux ジョブの記録](worklog-ci.tsv) は [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52783085176/job/163376752311) と [x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52783085176/job/163376752455) のログから `tools/profile-log --worklog` で抽出。両方とも仮想環境。各組で x64 と ARM64 の PE が同時に動く。時間は ms、CPU は同じ区間の合計 tick（100 Hz）、RSS は操作終了時の KiB。

|Linux|組|起動|接続待機 CPU|操作 CPU|操作中央値|操作 p95|切断待機 CPU|再接続|RSS|
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|x86-64|1|11.00|0|16|3.48|3.74|0|0.37|13300|
|x86-64|2|13.01|0|32|4.30|5.60|1|0.60|26380|
|ARM64|1|7.42|0|7|2.40|2.57|0|0.40|12836|
|ARM64|2|8.63|0|13|2.35|3.08|0|0.68|25684|

### Windows Installer の選択を変更する

Linux x86-64 の試験。`tools/host && tests/native-entrypoints --installer && tests/installer-choice && tests/install-selected-client` で再現。既存の両 PE は [msilevel](../tests/msilevel/SHA256SUMS) と [msirank](../tests/msirank/SHA256SUMS)、後者の [媒体](../tests/msirank/PACKAGES.sha256) も ISA ごとに共通。クリーンな作業ツリーでの生成は `tools/msilevel-probe`、`tools/msirank-probe`、`tools/author-msi --shared-choices`。

- `msilevel` は 2、0、負数でのレベル設定、明示的な除外、再選択、未知の機能、状態と条件式の 62 項目。下記の Windows Server 2025 x64 との比較で部品の要求状態を修正した。
- `msirank` は共有部品、親子、条件により無効な部品、しきい値、無効な引数の後の状態を検査。両媒体を両 PE から開いた 4 通りとも `rank`、終了 0。照会起動の通常ハンドルでは導入が 1601、制限付きハンドルでは 5、対象ディレクトリは作られず、媒体は全バイト一致した。
- 別の自作サービス用 MSI では、既定の 1 ファイルと `EXTRAS=1` を明示して許可した 2 ファイルの導入に同じ媒体を使用。指定と異なる値を拒否した時はディスク全体のハッシュが不変。再起動後に両 PE で保存したファイルとキャッシュ、機能、部品の状態を確認した。

最適化ビルドで関連 13 組と `deploy mszip compound lzx` 単体試験を実行。`tests/install-cache` は 171,610,112 バイトと 178,188,288 バイトの自作媒体を両 PE から再照会。`tests/install-large` では 125,829,152 バイトの保存をクライアントとサービスの 4 通りについて再起動後に照合した。これらは自作パッケージの結果。

### 自作 DLL から追加機能を切り替える

2026-12-30。`0c7fd661` の [CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52788613378) では両 Linux の `systems` が未割り当ての公開番号で停止した。[測定済みの番号](../tests/msiplanslots/observed.txt) 138、139、140 を登録し、`tools/unit` 内の単体試験と `tests/installer-linkage` の両 PE で照合した。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52788613378/job/163395718072) の `msilevel` は 62 項目中 22 番目が -1、当初の Linux は 2。機能を外した後も未導入の部品の要求状態を -1 とし、比較用 PE を変更せず Linux x86-64 上で x64 と ARM64 の 62 項目が一致した。

`tools/host && tests/install-choice-dll`。同じ [媒体](../tests/msiselectdll/PACKAGES.sha256) と [DLL](../tests/msiselectdll/SHA256SUMS) を ISA ごとに固定し、サービスと同じ ISA の DLL に `PICK=0`、`PICK=1` を渡した。手元の Linux x86-64 上のインタープリターで 4 通りとも新規導入が成功した。

- 再起動後に両 PE で機能、部品、フォルダー、サービス実行ファイル、キャッシュ全体の SHA-256 と、選択時にだけ存在する 11 バイトのファイルを確認。登録製品を開いてから媒体のストリーム照会が拒否され、通常の表を引き続き読めた。反対側の ISA から自作サービスを起動、稼働と停止を確認した。
- 両媒体で DLL による取消は 1602、削除要求を含む 3 条件は該当アクションで 50。保存ディスク全体の SHA-256 はすべて不変。第三者パッケージの試験は含まない。

[別の待機試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52786148609/job/163387281076) では Server 2025 x64 の `regwait` 30 項目が一致。[Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52775038570/job/163349283683) の `timerdispatch` は 46 項目一致。どちらも CI の参考値。

### 機能情報のタイトル、説明、属性

2026-12-30。手元の Linux x86-64。`tools/host && tests/native-entrypoints --installer && tests/install-labels`。両 PE はヘッダーで選んだインタープリターで実行。

- [msifeaturetext](../tests/msifeaturetext/SHA256SUMS) は計算前後、ANSI、未登録の機能、閉じたハンドル等の 85 項目。[msiattrinfo](../tests/msiattrinfo/SHA256SUMS) は属性の異なる 2 機能、出力領域の組み合わせ、境界の後ろの値等の 86 項目。手元の両 ISA で一致。Windows 比較は未検証。
- [日本語の試験 PE](../tests/msilabels/SHA256SUMS) では、[同一の各媒体](../tests/msilabels/PACKAGES.sha256) を x64 と ARM64 の両方で読み取り、さらに導入後に媒体を外して登録情報から照会。計 8 回で「メモ」が 2 単位と 4 バイト、「日本語メモ」が 5 単位と 10 バイト。CP932 の 2 バイト文字を分断せず、短い出力先、未選択の追加機能、欠けたサイズ引数を検査。保存領域のハッシュは照会前後で一致した。

[Windows 11 ARM64 のスレッドプール試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52777030930/job/163356047941) では `poolwork` の 18 項目が一致。[タイマー試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52779337276/job/163363930521) は旧期待値で失敗し、取得した 28 項目は Server 2025 x64 の測定に基づいて修正した期待値と一致した。

### タイマーキューの期限変更と削除

2026-12-30。Linux x86-64 上で `tools/host && tests/native-entrypoints --pool && tests/runtime-values`。x64 と ARM64 の自作 PE を実行した。

- [timerqueue](../tests/timerqueue/SHA256SUMS) の 40 項目は既定と明示作成したキュー、引数、期限変更、実行中の個別・一括削除、通知前後と別キューの継続を記録。[timercadence](../tests/timercadence/SHA256SUMS) の 15 項目は各 3 回以上の周期通知、完了待ちと通知消費後の無通知、既定キューの独立性を検査した。Windows との比較は未検証。
- [timerqueuelife](../tests/timerqueuelife/SHA256SUMS) は両 PE で `JCR`、終了 0。異なるキューや不正な完了イベントを拒否し、2 本のコールバックの終了待ち、コールバック内での変更と自己待ち拒否、全 16 枠の 3 周分の再利用を確認。
- `-O0` で timerqueue、timerqueuelife、regwait、pooltimer、poolwait、poolcancel を各 PE 16 回ずつ計 192 回、`-O2` で timerqueue、timerqueuelife、timercadence を各 PE 12 回ずつ計 72 回照合した。

[自作の導入試験 f5c427cf](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52791535650) は [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52791535650/job/163405762124) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52791535650/job/163405761342) の両 CI で通過。各ホストで DLL の機能選択 4 通りを確認。[Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52791535650/job/163405761800) でも msilevel の修正後の 62 項目が一致した。

### 起動直後の保存領域と機能情報の追跡

- e40a219c の [Linux ARM64 再試行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52793783233/job/163421754766) は `tests/state-scope` の旧形式の保存領域 `legacy` が不一致。ログから原因は確定できない。既存の最終照合に加えて、PE 2 種 × 保存形式 2 種 × 標準入出力 3 種の各直後に初期 SHA-256 と照合するよう変更した。手元の Linux x86-64 の `-O0` で同試験と `tests/isolation` は通過。
- 同版の [Server x64 再試行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52793783233/job/163421753061) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52793783233/job/163421851029) は `msifeaturetext` の終了 12、出力 0 バイト。旧版では複数の処理が同じ終了値を使っていた。返された属性や文字列の一致はこの結果から判定できない。

### 自作アイコンの画素と寿命

Linux x86-64 の手元の環境で `tests/native-entrypoints --icons` 相当を実施。Windows 参照値とは別の期待値として、4 通りの論理演算、行の並び、クリップ位置、色成分ごとの合成、ビットマップ寸法を照合した。

| 自作 PE | x64 | ARM64 |
|---|---|---|
| [iconmono](../tests/iconmono/SHA256SUMS) 白黒・複製・標準寸法・背景ブラシ | 91 項目 | 91 項目 |
| [iconcolor](../tests/iconcolor/SHA256SUMS) 24 ビット行末・32 ビット半透明・再作成 | 95 項目 | 95 項目 |
| [iconlife](../tests/iconlife/SHA256SUMS) 16 枠 4 周と確保途中の失敗 | ICN、終了 0 | ICN、終了 0 |

最初の 2 本はどちらの PE も終了 0。同じ図柄を使い、画面の読み取りは行わず自前のメモリー DC だけを比較した。3 本目の上限と拒否時の値は実装固有の Linux 試験。

4aa9b0f3 の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52796220284/job/163421894992) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52796220284/job/163421895702) の CI は両方通過した。後者では起動順の処理を変える前に `legacy` が一致した回もあり、先の不一致の原因は未確定。

81825e4a の [AMD64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52799170436/job/163431911563) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52799170436/job/163431912049) の CI は `tests/scaled.c` のコンパイルで停止した。画面寸法の問い合わせ処理を含まない単体試験でも同じ標準寸法を使えるよう、96 DPI での一辺 32 画素を `src/geometry.h` に集約した。`scaled` に負の原点、穴のある描画領域、隣の画面、破棄後の拒否を追加。手元では `scaled`、`restore`、`surfaces` と両 PE の `--icons` が通過。試験 PE の再生成はない。

### MSI 参照試験の段階別記録

[1d2d41fc の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52798057081/job/163428133334) は失敗。`msifeaturetext` は照会 85 項目が一致したが、その後の `DeleteFileW` が 32 で失敗。`msiattrinfo` はパス解決と媒体を開く処理の段階で終了 2、出力なし。同ジョブでは `timerqueue` 40、`timercadence` 15、`regwait` 30、`msilevel` 62 項目が一致した。対象の日本語 Windows 11 での測定ではない。

手元では描画修正後の `tools/unit` 69 本が通過。`tests/native-entrypoints --installer` に [msiattrbase](../tests/msiattrbase/SHA256SUMS) を追加し、`msilevel` 62、`msifeaturetext` 85、`msiattrbase` と `msiattrinfo` 各 86 項目を Linux x86-64 の `-O0` と `-O2` で両 PE とも照合した。

### 大きなサービスと画像領域の同居（2026-12-30）

[82012031 の Linux ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52800856646) は両 CPU で `tests/install-coupled` が失敗。自作アイコンの最大画素分を起動時から持っていた実装を廃止し、プロセスごとに使わない作業領域も解放した。手元の Linux x86-64 で `llvm-size build/inchiki` の BSS は `81825e4a` の 1,939,456 から 1,668,648 バイトに減少。これは ELF 上のサイズで、常駐量の差ではない。

- `tools/host && tools/unit` 69 本が成功。`tests/install-coupled` と `tests/install-coupled --cache-start` はどちらも x64 と ARM64 の各 PE で 5 役が正常終了。反対側の ISA からの照会、164 MiB の MSI 保存時の全バイト、CRC、サービスの SHA-256 が一致。メモリと CPU の上限は維持した。初回の保存試験は 2 本目で空き容量不足になり、比較済みの作業用ファイルを各回で片付けて両方を再実行した。
- `tests/runtime-values`、`tests/tenants`、`tests/state-scope`、`tests/isolation`、`tests/worklog-ui`、`tests/install-labels`、`tests/install-choice-dll`、`tests/native-entrypoints --icons` はローカルの期待値を通過。8 セッションへの 32 件の誤割当を拒否した。顧客向けの隔離、Windows との描画一致、第三者アプリの導入は未認定。
- `tools/host aarch64` はクロスビルド。`llvm-readelf -S build/inchiki-{x86_64,aarch64}` で各 ELF に 2 個の NOBITS 区間を確認した。16 / 64 KiB のページ境界は計算の単体試験のみ。物理ホストでの確認は別途必要。

### Windows での機能情報比較と改訂した媒体（2026-12-30）

- [f5c427cf の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52791535650/job/163405761824) で `msilevel` 62、`timerdispatch` 46、`poolwait` 26、`regwait` 30 項目が一致。Enterprise 10.0.26200 の CI。日本語版の対象ビルドの結果には数えない。
- [82012031 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52800856646/job/163437673703) では `msifeaturetext` 85 項目と終了後の媒体照合・削除が成功。旧 `msiattrbase` は 86 項目中 8 件が異なった。`Main` は 1606 で出力が初期値のまま、`Extras` は属性が 6 回とも 17。旧 `msiattrinfo` は `MsiOpenPackageExW` が 1620 で失敗。インストール処理は実行していない。
- 改訂した [小さい媒体](../tests/msiattrbase/PACKAGES.sha256) と [サービスを含む媒体](../tests/msilabels/PACKAGES.sha256) で `tests/native-entrypoints --installer` を実行。手元の Linux x86-64 で両 ISA とも各 95 項目がローカルの期待値と一致した。`tests/install-labels` では旧 ID を指定すると 1625 で状態は不変。現行 ID の導入後に元の媒体を外し、両 ISA の読み手から機能名を照合できた。Windows 参照結果は媒体と PE の版ごとに分ける。

### アイコンの半透明描画と分離後の計測（2026-12-30）

- 手元の Linux x86-64 で `tests/native-entrypoints --icons` を実施。両 ISA の `iconmono`、`iconcolor`、[iconplanes](../tests/iconplanes/SHA256SUMS)、[iconcoverage](../tests/iconcoverage/SHA256SUMS) がそれぞれ 91、95、88、92 項目のローカル期待値に一致。`iconcolor` の同一 x64 PE は [82012031 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52800856646/job/163437673703) と比較し、半透明の 6 項目を解消。24 ビット入力の 17 項目はまだ異なる。新しい 2 本の Windows での観測は別途記録する。
- [0f9f620d の Linux 両 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52806115123) は `tests/install-coupled` の両モードが成功した後、旧計測が `.bss` だけを参照して停止した。改訂後は `tools/nls-usage >build/nls-usage.tsv && tests/nls-records` で手元の 40 回を照合。3 区間の合計は通常版 1,665,704 バイト、比較版 2,124,456 バイト。差は 448 KiB。入力時の欠落・重複、異なる属性・種別、サイズの破損も拒否できた。

### シェルの通知領域と二つの窓（2026-12-30）

- [abad750a の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52809537735) は x64、ARM64 の両方で通常試験、計測、配布物の検査を完走。これは通知領域を追加する前の版。仮想環境の結果で、ベアメタル実機は未検証。
- 手元の Linux x86-64 では `tools/host && tools/unit` の 69 本が成功。`groupdesk` で別の所有者の HWND、短い転送、重複、上限超過、不正な版・イベント番号を拒否した。クリック途中の窓の消滅、ポインターの捕捉中、キャンセル、移動のまとめ方も検査。
- `tests/notification-ui` は [同じ 2 本の PE](../tests/iconarea/SHA256SUMS) を同時に起動。役割と順序を変えた 4 回で、各 [17 画面](../tests/iconarea/frames.sha256) が一致した。同じ ID で別々の窓を更新し、画像ハンドルを破棄した後の表示、非表示による詰め直し、削除後の再登録を確認。`tests/install-coupled` も両 ISA で通過。
- `tools/rdp-audit && tests/rdp-check` は 12 画面構成の操作が成功。通知領域では TLS 接続、ボタン押下中の切断、再接続、終了後の再起動を確認した。回数の保存は対象外。自作の RDP 試験クライアントとローカルの Unix ソケットを使用。物理 Windows 端末、顧客間の本番隔離、ホスト間移動は未検証。

### 描画の差と日本語の長さの差（2026-12-30）

[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52809537735/job/163467420625) と [Windows 11 Enterprise ARM64 10.0.26200](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52807379025/job/163460039071) の過去の比較ジョブは不一致で失敗。各 PE の SHA-256 を確認してから修正後の出力と記録を再照合した。いずれも日本語版の指定ビルドでの実機試験には含めない。

- アイコンは x64 で `iconmono`、`iconcolor`、`iconplanes`、`iconcoverage` の計 366 項目、ARM64 で当時の前 2 本の計 186 項目が一致。
- 両環境で `msilevel` と `msifeaturetext` の計 147 項目が一致。`msiattrbase` と `msiattrinfo` は表の 24 に対し API が返す 17 を修正し、各 95 項目中 94 が一致。残りは `MsiRecordGetStringW` で「メモ」を取得した際の長さ。参照値は 4、手元は 2。文字そのものは一致。参照比較でこの差も引き続き検出する。
- 手元の Linux x86-64 で `tools/host` の後、`tests/native-entrypoints --icons`、`tests/native-entrypoints --installer`、`tests/install-labels` が成功。追加分は [icontransfer](../tests/icontransfer/SHA256SUMS) 84 項目と [msipooltext](../tests/msipooltext/SHA256SUMS) 91 項目で、それぞれ両 ISA の結果を照合した。参照環境の結果は未取得。ラベルは両方の媒体と両方の PE の 4 通りで、登録前の媒体と登録後のキャッシュを検査した。

### 通知領域のキーボード操作（2026-12-30）

- [da9d8067 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52812983255) は Linux x64、ARM64 ともマウス操作を含む試験に成功。Windows Server 側には既記の描画と MSI の不一致が残っていた。新しいキーボード操作は含まない。
- 手元の Linux x86-64 で `tools/host` 後の `tests/notification-ui` は両 ISA の担当と順序を入れ替えた 4 通りで各 [26 画面](../tests/iconarea/frames.sha256) が一致。`groupdesk` で入力中の窓への文字の混入、別所有者や返却の再利用、旧形式で残り 1 件のキュー、窓破棄、座標、切断を検査。`tests/install-coupled` も両 ISA で通過した。
- `tools/rdp-audit` と RDP の `iconarea` 操作・再起動を通過。ブラウザーは `tests/browser`、`web` の HTTP 解析と JavaScript 構文まで。実ブラウザーからのキー操作、Windows 11 のシェルとの比較、物理ホストは未検証。
- `tools/rdp-audit && tests/rdp-check` で 12 プロファイルの操作が完走。これは自作 RDP クライアントとサーバーの試験で、手元の Windows 端末からの確認は含めない。

[0953922b の Windows Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52816586733/job/163491440751) では `msipooltext` の表からの取得だけが「メモ」で 4、「日本語メモ」で 10 を報告し、同じ行への UTF-16 再代入では 2 と 5 に変わった。`MsiGetFeatureInfoW` も 4 と 10。属性 4 の照会は 9。`icontransfer` は `SelectObject` の検査（手順 23）で停止した。次に色深度ごとの選択結果を分ける。

### CP932 の再代入と 24 ビット画像の選択（2026-12-30）

- [0953922b の Linux 両 CPU と Windows 参照](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52816586733) のうち Linux は成功。参照の Windows 11 ARM64 と Windows Server 2025 x64 は両方とも旧 `icontransfer` の手順 23 で停止した。停止前の同一ハッシュの記録を修正後の手元と照合し、MSI は 5 本 428 項目、アイコンは 4 本 366 項目がそれぞれ一致した。改訂後の `icontransfer` は別の PE で、Windows 比較はまだ含めない。
- `tools/host`、`tests/native-entrypoints --icons` と `--installer`、`tests/install-labels` が通過。改訂した [転送試験](../tests/icontransfer/SHA256SUMS) は手元で両 ISA とも 83 項目を記録。`surfaces` は 24 ビット DDB の拒否後も選択が変わらず、24 ビット DIB を選択できることを確認。`nls` は CP932 の 65,536 通りについて有効な入力の幅を、`compound` は半角と全角を混ぜた列の容量 0～8、末端、前後の境界を検査した。
- `tests/installer-{records,database,package,messages,media,choice}` の各スクリプトと `tests/install-choice-dll`、`tests/install-coupled` は Linux x86-64 で成功。全て自作の試験用媒体。外部の製品の導入状況は更新していない。

### 同期デバイスのイベント（2026-12-30）

- 手元の Linux x86-64 で `tools/host && tests/devices && tests/driver-service`。自作 [client.exe と volume.sys](../tests/buffered/SHA256SUMS) は x64 同士、ARM64 同士、両方向の組み合わせで無出力・終了 0。複製した装置ハンドル、手動と自動リセット、閉じたイベント、待機専用、未対応の要求、ドライバー固有のエラーを検査した。初回は追加した書き込みを残して既存の再オープン試験が手順 70 で停止。イベント付きの復元書き込みを追加し、元の再読込検査も通過した。サーバーでの起動停止とハンドル再利用も各組で通過。
- 単体試験 `irp`、`handletable` は別チャネルのイベント番号を渡した場合、先にシグナル状態であったイベントの再設定、64 ビット位置、イベントなしの次の要求を検査。`tests/wait-packets`、`tests/packet-rights`、`tests/native-dequeue`、`tests/file-ranges`、`tests/private-transfers`、`tests/install-coupled` も通過した。物理 ARM64 ホスト、Windows の実機ドライバーとの比較、顧客間隔離全体は未検証。

### 複製したアイコンの描画（2026-12-30）

[49f5e7ff の Windows Server 2025 x64 記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52820755327/job/163505599400) では日本語 MSI の差は解消。残った `icontransfer` の 6 項目は、直接生成した 24 ビットアイコンを複製後に描いた画素だった。修正後に手元の両 ISA で `tests/native-entrypoints --icons` の 5 本 449 項目が同じ x64 記録と一致。`scaled` は元を破棄した後の複製の色を個別に照合する。Windows 11 ARM64 の改訂版の記録は未照合。

### システム DLL の索引に必要な容量（2026-12-30）

`64602976` と今回の変更を Ubuntu clang/LLD 18.1.3、`tools/host` と同じ設定でビルドし、`llvm-readelf -W -S build/inchiki-$arch | tools/nls-bss` の値を比較した。ゼロ初期化領域の合計には `ib_station` と `ib_guest` を含む。

| Linux 用 ELF | 変更前 B | 変更後 B | 減少 B | 手元での確認 |
|---|---:|---:|---:|---|
| x86_64 | 1,680,520 | 1,596,168 | 84,352 | 実行 |
| aarch64 | 1,679,765 | 1,595,413 | 84,352 | クロスビルドのみ |

手元の Linux x86_64 隔離環境で同じ自作 PE を両版で 10 回ずつ、奇数回は旧版から、偶数回は新版から実行した。各行の中央値を示す。計 120 回すべてで 384 バイトの出力を 32 ビット整数列として各試験の期待値と照合した。ビルドと他の試験も並行しており、ピーク RSS や時間が一貫して改善したとは言えない。CPU 時間は手元では 10 ms 単位で出た。個々の指標の中央値を別々に算出した。

| PE | Machine | 旧経過 ms | 旧 CPU ms | 旧ピーク KiB | 新経過 ms | 新 CPU ms | 新ピーク KiB |
|---|---|---:|---:|---:|---:|---:|---:|
| msipooltext | x86_64 | 41.96 | 45 | 9412 | 38.26 | 35 | 9312 |
| msipooltext | aarch64 | 28.76 | 35 | 9826 | 30.16 | 40 | 10018 |
| icontransfer | x86_64 | 29.22 | 30 | 9120 | 27.63 | 30 | 10020 |
| icontransfer | aarch64 | 30.14 | 25 | 8950 | 32.46 | 35 | 9118 |
| nlsload | x86_64 | 77.82 | 80 | 11018 | 81.10 | 80 | 11192 |
| nlsload | aarch64 | 62.13 | 60 | 10138 | 79.79 | 65 | 10540 |

再測定するにはこの変更と上記旧版を別の作業ディレクトリでビルドする。各ディレクトリで `tools/host`、`tools/unit`、`tools/preflight build/measure build/inchiki`、`(cd tests/$probe && sha256sum -c SHA256SUMS)` を通し、上表の各 `probe` と `guest` について `timeout 8 build/measure build/inchiki tests/$probe/$guest.exe >raw 2>stat` を実行する。`stat` の 3 列は経過 ns、ピーク KiB、CPU µs の順。`od -An -v -tu4 raw | awk '{$1=$1; printf "%s%s", sep, $0; sep=" "}'` を `tests/$probe/expected.txt`（nlsload のみ `observed.txt`）と照合する。

### 未対応の処理がある自作 MSI の試験診断

[55b26df2 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52824926709) で Linux x64、ARM64 ともに `tests/validate-product` の x64 PE で出力 0 バイトを観測。手元の Linux x64 隔離環境で同じソースと自作 PE を使うと両 PE とも `MsiInstallProduct=50`、終了 1、`file-sequence`、保存先のハッシュ不変を確認した。当時の CI ログに終了コードと診断がないため、原因と保存先の状態はこの段階では未確定。テストの失敗時に標準出力の長さ、終了コード、保存前後のハッシュ一致の有無、診断の先頭 4 KiB を出すようにした。ランタイム、入力、合格条件は維持した。手元では検査側だけで期待値を一時的に 51 に変えると、詳細を残して失敗することも確認した。

### 同じデスクトップに届いた 2 件の通知（2026-12-30）

- 手元の Linux x86_64 隔離環境で `tools/host && tools/unit && tests/notification-ui`。2 枚の自作 PE の ISA と起動順を変えて 4 通り。`tests/iconarea/frames.sha256` のうち 32 画面を 4 通り、さらに swap で待機前後を 2 回、計 130 回照合。実時間を使った試験では、通知が消えて送り主が表示を更新するまで 10 秒（シェルの秒単位）。表示時間は試作の設定値であり、Windows の測定値ではない。
- 受信箱は UTF-16、作業メモは CP932。両方から送っても先に押した方だけが表示され、枠外へドラッグして離しても次に進まない。通知を順に押すと、確認回数は 0 / 0、1 / 0、1 / 1 と変化。明示取消、時間切れでは回数が増えない。自作 PE の SHA-256 は [一覧](../tests/iconarea/SHA256SUMS) に記録した。
- `tests/groupdesk.c` では不正長、未終端、不正な文字、255 文字の折り返し、即時表示できない要求、先頭の押下中に期限切れ、待機取消、非表示、同じ所有者の一括終了を確認。`tools/rdp-audit && tests/rdp-check` は 12 構成すべてで操作試験が通り、通知領域では再接続と再起動も通った。履歴の保存、物理ホスト、Windows 実機との画素・通知時刻の一致、顧客間隔離はこの結果では未検証。

### 未対応の MSI アクションを拒否するときのスタック（2026-12-30）

診断だけを追加した `cb7f2fbd` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52827879740/job/163529784293)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52827879740/job/163529784742) は、最初の x64 PE でインストーラーのシグナル 11、ランタイム終了 255、出力 0 バイト、保存先のハッシュ不変を記録。手元では同じ異常終了は再現していない。

| Linux 用 ELF | 変更前の 7 関数の合計 B | 変更後 B | 手元の実行 |
|---|---:|---:|---|
| x86_64 | 161,624 | 49,320 | 両 PE |
| aarch64 | 162,832 | 50,208 | クロスビルドのみ |

再測定は `tools/host x86_64` と `tools/host aarch64`。前の値は `55b26df2` の `src/main.c` を同じフラグでコンパイルし、両方の `.su` を `awk -f tools/msi-stack.awk` に渡した。新しい検査で前の値は 2 件とも不合格、修正後は 2 件とも合格。静的な割り当ての合計で、常駐メモリの実測値とは区別する。

`tests/validate-product` は同じ自作 MSI について元の実行条件と、スタック上限 1 MiB、アドレス空間上限 32764、32704、32640、32512、32256、31744 KiB の 6 条件を比較する。既存の制限が小さい場合はそのまま使う。Linux x64 の手元では全 14 件が `MsiInstallProduct=50`、終了 1、`file-sequence`、ハッシュ不変を満たした。Windows 版の第三者製品の結果には含めない。

### 2026-12-30　符号拡張、飽和変換、整数積の両方向試験

修正前の x64 は RVA 1145 の PMOVSXBW、ARM64 は RVA 1188 の SQXTUN で停止した。どちらも標準入力は 256 バイトのゼロ、終了 255。修正後に同じ [PE](../tests/lanewidth/SHA256SUMS) で両方とも終了 0、2,944 バイトの出力が一致した。

手元の Linux x86-64 で `tools/host && tests/pixels`。自作インタープリターで動かし、`lanewidth` の固定境界値 1 件とビルド後に作った乱数 16 件の全 50,048 バイトが各 PE でスカラー計算と一致。既存の `pixelmix` と `lanes` も合格。`tools/unit` の `packed` ではページ末尾、1 バイト不足時の出力不変、同一レジスター、PTEST、同値の最小位置、QC の保持、予約形式を確認した。固定入力は `tests/reference.ps1` でも検査する。ここには物理機と Windows の結果を含めていない。

### 2026-12-30　ベクトル要素の転送

[lanemove の固定 PE](../tests/lanemove/SHA256SUMS) は追加前の `a24eb734` で x64 の PEXTRB（RVA 1145）と ARM64 の SMOV（RVA 1138）で終了 255。手元の Linux x86-64 で修正後に同じ PE を実行し、`tools/host && tests/pixels` の固定 1 件、乱数 16 件（各 2,944 バイト、終了 0）が両 PE とも [独立したスカラー計算](../tests/lanemove/expected.awk) に一致した。[命令単位の試験](../tests/lanemove/unit.h) では即値 256 通り、RIP 相対、ページ末尾、メモリの一部だけ書ける場合の拒否、予約形式、W/X への符号拡張を含めた。手元の ARM64 ホストは未検証。

同日、`5dace9b6` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52830480667/job/163538663649) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52830480667/job/163538663921) の CI が完走した。両ホスト上で x64、ARM64 各 PE による自作 MSI の未対応操作の拒否と公開データ不変を 7 条件ずつ確認。以前のワーカーのシグナル終了はこの 28 件では再発しなかった。物理機、第三者の MSI はこの件数に含めない。

### 2026-12-30　SIMD の未対応命令を区別する試験の修正

`a24eb734` と `ebc68ec2` の Linux CI では `tests/negative` が失敗した。既存の PTEST にはアドレス 0 の読み出し指定があり、命令対応後はアドレスの診断で終了 255 となった。このバイト列を残して診断内容を確認し、未対応の `66 0F 38 FF` と不正な PEXTRW、SMOV、SQXTN を別々に拒否する検査を追加した。再試験は `tests/negative && tests/illegal-opcodes && tests/pixels`。

- [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52832762461/job/163546374161) で `lanewidth` の SHA-256 が同じ PE の固定 2,944 バイト、終了 0 を確認した。
- [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52824926709/job/163519753126) では `iconmono`、`iconcolor`、`iconplanes`、`iconcoverage`、`icontransfer` の計 449 項目と `msipooltext` の 91 項目が一致した。いずれも CI のゲスト環境であり、日本語版 26H2 実機の結果には含めない。

### 2026-12-30　インストール中だけ渡すサービス引数

`tools/host && tests/install-start --arguments`。手元の Linux x86-64 で [同じハッシュのサービス](../tests/msiargs/SHA256SUMS) と [対応する自作 MSI](../tests/msiargs/PACKAGES.sha256) を使い、制御 PE とサービスは同じ形式、インストーラーのサービスホストは両形式で試した。修正前の `ebc68ec2` ではいずれも `MsiInstallProduct=50`、試験ディスク全体の SHA-256 不変。

| サービス PE | インストーラー PE | 引数の照合、起動、停止 | 保存後の再起動 |
|---|---|---|---|
| x64 | x64 | DARLPSX | 登録名のみ、状態 4 |
| x64 | ARM64 | DARLPSX | 登録名のみ、状態 4 |
| ARM64 | x64 | DARLPSX | 登録名のみ、状態 4 |
| ARM64 | ARM64 | DARLPSX | 登録名のみ、状態 4 |

`A` は `日本 Offline`、`two words`、`v1.2.3` をサービス自身が順に検査した印。`L` はクライアントが実行中のサービスとインストーラーの別々の PID を確認した印。4 通りで書式不備、先頭・連続・末尾の区切り、空の展開結果を拒否し、各回ともディスク全体が不変。第 2 引数を一文字変えた場合は自作サービスが起動完了前に終了し、公開ヘッダー不変、登録なし。その後の正しい入力で導入できた。仲介側の [単体試験](../tests/msiargs/unit.h) は個数、バイト数、終端、受領前後の寿命を検査する。

対象はリポジトリの自作 MSI と自作 PE だけ。第三者のサービス、Windows 参照機への実インストール、物理 ARM64 での実行は含めない。

### 2026-12-30　日本語のサービス表示名、依存先と起動通知

`tools/host && tests/install-requirements --localized`。手元の Linux x86-64 で [自作 MSI](../tests/msilocalized/PACKAGES.sha256) と [自作サービス](../tests/msiargs/SHA256SUMS) を使った。`f23bc375` では 4 通りとも読み取り可能、導入は `MsiInstallProduct=50`、ディスク全体の SHA-256 不変だった。

- 変更後、サービス x64・ARM64 とインストーラー x64・ARM64 の 4 通りで `DARCPSX`。起動引数の確認、実行中の報告、作成通知 1 回、停止を順に観測した。登録時の大文字と小文字の組み合わせは保たれ、起動先の名前は英字の大小が違っても一致した。
- 導入後に [照会 PE](../tests/msilocalized/SHA256SUMS) を両形式で起動し、`日本 Offline` と `日本 v1.2.3 (Offline)` を UTF-16 と CP932 の双方で比較した。バッファー長と表示名から登録名への逆引きも検査。従来の英語名固定の列挙試験は必要長が合わず終了 4 になったため、[日本語の列挙試験](../tests/scjpdepend/SHA256SUMS) を別に作った。`EnumDependentServicesA/W` の返すバイト列を 4 つの依存先から検査した。
- MSI を付けずに再起動した際にも両形式で設定と列挙が一致し、一時引数なしでの起動を確認。作業終了後のボリュームは導入直後の SHA-256 と一致した。起動先が異なるケース、説明・依存先の書式不備、依存先の重複・欠落の計 5 ケースは 4 通りとも作成通知なし、ディスク不変だった。
- この試験は自作サービスホストとセッション内の仮想サービスで行った。参照 Windows への登録、外部接続、物理 ARM64 での実測は含まない。

### 2026-12-30　同じコンソール PE の比較と再現

[`5dace9b6` の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52830480667) で [Linux の 352 件](console-5dace9b6-linux.tsv) と [Windows の 104 件](console-5dace9b6-windows.tsv) を取得した。x64 と ARM64 ごとに同じ O0、Oz、O2、O3 の 4 ファイルを使用した。共通 13 入力 × 8 ファイル × 2 ホストの 208 組すべてで標準出力と終了値が一致した。Linux では各ファイルにビルド後の追加 9 入力を使い、全件の期待値をランタイム外で計算した。`ABC` は `198` と終了 198、`zzzz` は `488` と終了 237 で、出力に改行はない。

| 実行場所と表示 CPU | Windows PE | 合格件数 | 経過時間中央値 ns | CPU 中央値 µs | 最大 RSS KiB |
|---|---|---:|---:|---:|---:|
| Linux CI Intel Xeon 6973P-C | x64 | 88/88 | 823077 | 817.5 | 1500 |
| Linux CI Intel Xeon 6973P-C | ARM64 | 88/88 | 816445.5 | 806.5 | 1464 |
| Linux CI Arm 0x41 / 0xd49 | x64 | 88/88 | 1282695 | 1388 | 1128 |
| Linux CI Arm 0x41 / 0xd49 | ARM64 | 88/88 | 1285983 | 1387 | 1080 |
| 手元の Linux x86-64、型番不明、`3bbef01b` | x64 | 88/88 | 22787401 | 30000 | 11176 |
| 手元の Linux x86-64、型番不明、`3bbef01b` | ARM64 | 88/88 | 21964055 | 30000 | 11012 |

Linux はすべて自作インタープリター。最後の 2 行は [手元の別コミット](console-3bbef01b-local.tsv) で `tools/host` と `tools/cell x86_64 x86_64`、`tools/cell x86_64 aarch64` を実行した。測定は CLI の起動から終了まで。デスクトップの操作時間、物理機間の性能差、版間の改善量はこの表から判定しない。

| Windows の補助参照環境、英語版 | Windows PE | 合格件数 | 経過時間中央値 ns | ピークワーキングセット最大 B |
|---|---|---:|---:|---:|
| Server 2025 26100.34034、AMD EPYC 9V45 | x64 | 52/52 | 2825600 | 3444736 |
| Windows 11 25H2 26200.10251、Cobalt 200 | ARM64 | 52/52 | 4123500 | 4444160 |

GitHub ホステッドランナーは物理機の試験として数えない。ベアメタルの 4 セル、日本語版 Windows 11 26H2 の参照機 2 台は未検証。ログが利用できる間の再取得は `tools/ci-log 52830480667 | tools/compare`。保存結果の再検査と集計は次のコマンドで行える。

```bash
tests/console-records
tools/console-summary 5dace9b624673ebf0ec52f79c1904d21c987c65f docs/console-5dace9b6-{linux,windows}.tsv
tools/console-summary 3bbef01b1b8e0201cb3a3871c0fa21e754c876b6 docs/console-3bbef01b-local.tsv
```

### 自動開始サービスのコマンドラインと一度だけ渡す引数

2026-12-30、手元の Linux x86-64 で `tools/host && tests/install-requirements --service-command` を実行した。[サービス PE](../tests/msicommand/SHA256SUMS)、[MSI](../tests/msicommand/PACKAGES.sha256)、[設定照会 PE](../tests/msiline/SHA256SUMS) はいずれも自作。インストーラーとサービスは同一ホスト上の独立した Windows プロセス。

| サービス | インストーラー | 導入と通知 | 再起動と設定照会 | 再起動と依存先照会 |
|---|---|---|---|---|
| x64 | x64 | DLARCPSX | DLBRRPSX | DLBRYPSX |
| x64 | ARM64 | DLARCPSX | DLBRRPSX | DLBRYPSX |
| ARM64 | x64 | DLARCPSX | DLBRRPSX | DLBRYPSX |
| ARM64 | ARM64 | DLARCPSX | DLBRRPSX | DLBRYPSX |

`L` はサービス自身が `"C:\Inchiki\GuestApp\job.exe" --label "日本 Offline"` の UTF-16 と CP932 表現を末尾のゼロまで照合した印。`A` は開始時の 3 引数の照合、`B` は再起動時に登録名だけを受信した印。各行で x64、ARM64 の両方から停止中と再起動後に照会した。承認なしと `offline` への変更はいずれも導入・再起動を拒否し、保存領域のハッシュは変化しなかった。

`tools/unit` の `deploy` と `scm` で、長さ、終端、途中切れ、制御文字、63 単位と 64 単位の境界、権限設定との併用を検査する。対象日本語版 Windows 11 でのサービス登録と物理ホストでの試験は未検証。外部製品の導入試験は含まない。

同じ x86-64 環境の回帰試験では `tests/install-requirements --localized`、`tests/install-start --arguments`、`tests/state-scope`、`tests/install-permissions`、`tests/install-coupled`、`tests/install-coupled --cache-start` など 18 通りが通った。後者は x64 と ARM64 の両サービスで 164 MiB の自作パッケージ全体を照合した。`tools/host aarch64` はクロスビルドのみ。

### シェルのメモリストリーム

2026-12-30 手元の Linux x86-64 で `tools/host && tests/native-entrypoints --streams`。同一ソースから生成した各形式の自作 PE で、[複製と入出力](../tests/memstream) の 83 項目、[位置と転送](../tests/memseek) の 86 項目がそれぞれ x64 と ARM64 で一致した。末尾でバッファの未使用部分が変わらないことも記録した。`expected.txt` はこの実装の回帰用で、Windows の観測値は別に照合する。

`tests/runtime-values` の [memcaps](../tests/memcaps) は両形式で `MEM`。上限に達した後、最後の複製を解放するまで空きができない。別スレッドによる 4 KiB 境界をまたぐ書き込みを元のストリームから確認し、再拡張分がゼロで、上限を超えた書き込みが現在位置に影響しないことを検査した。`tools/unit` の `scaled` では、私有のページを画像用に重複確保せず、解放後に再利用した DIB ではページ全体がゼロになることを確認した。

### シェルリンクをメモリで開く

2026-12-30 手元の Linux x86-64 で `tools/host && tests/runtime-values && tests/native-entrypoints --streams`。[同じ SHA-256 の linkcheck](../tests/linkcheck/SHA256SUMS) による照合は次のとおり。各数は通常パス 1、保存パス 2、説明 4、作業先 8、引数 16、アイコン 32、表示方法 64 が期待と一致したときの合計。

| 環境 | PE | LinkInfo のみ | 両方 | 両方、保存パス優先 | 追加ブロックのみ | 追加ブロックのみ、保存パス優先 | 終了 |
|---|---|---:|---:|---:|---:|---:|---:|
| Linux x86-64 | x64 | 124 | 126 | 127 | 126 | 127 | 0 |
| Linux x86-64 | ARM64 | 124 | 126 | 127 | 126 | 127 | 0 |
| [Windows Server 2025 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52838115022/job/163564510012) | x64 | 124 | 126 | 127 | 126 | 127 | 0 |
| [Windows 11 ARM64 比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52824926709/job/163519753126) | ARM64 | 124 | 126 | 127 | 126 | 127 | 0 |

[linkedit](../tests/linkedit) は日本語の説明、引数、作業先、アイコン番号、キー、表示方法を別オブジェクトで読み戻し、両 PE の 52 項目が一致。[linklimit](../tests/linklimit) は `LNK`。同じストリームの 3 バイト目の直後から 2 件を連続保存し、保存容量不足と読み取り途中の切断で編集内容・変更状態・現在位置が維持された。`tools/unit` の `shelllink` は最終バイトを含め途中で切れる全長と、2 か所の対象パスが異なる場合を拒否した。これらの編集試験と対象日本語版 Windows 11 の比較は未検証。

### MSI のリンクを別プロセスの COM から読み取る

2026-12-30、手元の Linux x86-64 で `tools/host && tests/install-shortcuts` を実行した。x64 と ARM64 の自作サービスを収めた 2 種類の MSI に対し、[同じ 2 本の読込用 PE](../tests/linkfile/SHA256SUMS) がそれぞれ `AW2`、終了 0。各実行で `Programs\Launch utility.lnk` と `StartUp\Startup.lnk` の対象、説明、作業先、引数、アイコン、表示方法を検査した。通常パスと保存パス、共有拒否と解除、ファイル名の独立した割り当て、CP932 と UTF-16 の両方向、現在の編集を残したまま別ファイルの読込に失敗する場合も含む。いずれもディスクの SHA-256 は不変。リンク先の実行と正規 Windows での同一ボリュームの比較は含まない。

### 短い読取とシークの再現試験

2026-12-30。`71bba2ad` の [Windows Server 2025 x64 参照](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52842659215/job/163579969884) で `memstream` は 83 項目一致、`memseek` は 86 項目中 3 項目が異なった。ゼロ始まりで 20 と 30 が部分転送時の戻り値、77 が無効なシーク原点のエラー。同一ハッシュの 2 本の x64 PE を手元の Linux x86-64 で再実行し、修正後は 169 項目すべてが一致した。ARM64 PE の手元での結果もこの x64 の記録と一致。Windows 11 の各ビルドでの実測とは区別する。

`tools/host && tests/native-entrypoints --streams && tests/runtime-values` で再現。`memcaps` では 3 バイトから 4 バイトを読み、次に末尾から読む。無効な原点と負の位置に対する失敗後も位置が変わらず、最後の 1 バイトを別のストリームへ転送できることを確認する。

### 別の ISA のプロセスで保存済みのリンクを再読込

2026-12-30、手元の Linux x86-64 で `tools/host && tests/install-shortcuts` を実行。自作 [linksave](../tests/linksave/SHA256SUMS) の書き手と読み手を x64、ARM64 で入れ替えた 4 通りで、保存が `SAV`、起動し直した両形式の読込が `GET`、いずれも終了 0。日本語のファイル名、コピー後の説明と短くした説明の区別、CP932 引数、表示方法、各読込前後のボリューム SHA-256 を照合した。排他中と読取専用の失敗でも元の内容と編集状態を維持した。自作 MSI からの既存の 4 通りの読込も通過。`tools/unit` の `objects` では容量不足時の新規作成と上書きの拒否、名前長とフラグの不正、1 バイトと上限の内容での置換を検査する。Linux ARM64 用ホストはクロスビルド。実機と対象の日本語 Windows 11 での比較は未検証。

別途 [Windows Server 2025 x64 のログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52843923169/job/163584289358) で、同一 SHA-256 の `linkedit` 52 項目、`memstream` 83 項目、`memseek` 86 項目を `9c54be41` での期待値と再照合し、差は 0。修正前の期待値を使った当時のジョブ自体は失敗。ファイルへの保存はこの比較に含まない。

### ショートカットからの起動と終了待ち

2026-12-30、`tools/host && tests/launch-shortcut` を手元の Linux x86-64 で実行した。[同一の 2 本の PE](../tests/linklaunch/SHA256SUMS) から書き手・親・子を独立に選択。ボリューム再読込後、ShellExecuteExW と A の計 16 通りが通った。子は日本語の作業先、実行ファイル名、空引数を含む引数 4 個、初期表示 7 を照合して 73 で終了。親は待機とハンドル回収後に `W73` または `A73` を出して終了 0。各回の前後で保存内容の SHA-256 は不変。別の場所の同名ファイルを指すリンク、別のリンクを指すもの、作業先の欠落、空ファイル、追加の引数、排他中の読込の 6 件は、子を起動せずハンドル数も変えずに拒否した。Linux ARM64 版はクロスビルド。対象実機と日本語版での比較は未検証。

前の SIMD の確認分を追記。[a486a26f の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52835577975) は Linux の両ホストと Windows の両ジョブが成功。[Windows 11 ARM64、26200](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52835577975/job/163555958143) と [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52835577975/job/163555958085) で `lanewidth` と `lanemove` の各固定入力はそれぞれ 2,944 バイト一致、終了 0。これはショートカット起動の比較には含めない。

### 一覧の表示名と 4 プロセスの再起動

2026-12-30。手元の Linux x86-64 で `tools/host && tools/unit` の後、`tests/appdesk-ui`、`tests/appdesk-ui --tall`、`tests/appdesk-ui --links` を実行した。ホストの ARM64 版はクロスビルド。[一覧の 2 本の PE](../tests/appdesk/SHA256SUMS) と従来の 3 種類の道具を使用した。

| 評価 | 確認結果 |
|---|---|
| 起動と操作 | 一覧からメモ帳、電卓、カレンダーを起動。自作 RDP クライアントでも両サイズで F2、マウス、表示名の復元、操作と再起動を確認 |
| 保存・再読込 | 3 本の .lnk の中身とメモを終了後に別の検査プログラムで照合。空の名前を拒否し、取消時は元の表示に復帰 |
| 切断・再接続 | 文字列「予定メモ」を編集中に表示クライアントを切断し、再接続時に同じ画面を取得 |
| 再起動 | x64 版一覧で名前を保存し、ARM64 版一覧で読み戻して x64 版メモ帳を起動。取消操作の前後でボリュームの SHA-256 は同じ |
| 同時利用・顧客間の隔離 | 1 セッション内の 4 プロセスを検査。顧客間の隔離と実機での並行運用は未検証 |

### 保存領域の再利用と互換性

`9622d5de` の手元の最適化ビルドでは 1 MiB のボリュームを使う 1024 × 720 の起動時に 1,114,112 バイトの確保が失敗した。変更後は同じ 32 MiB 上限で起動、13 行の保存、再読込、最大化、再起動に成功。ボリューム用の確保を 1,048,576 バイト減らした。これは仮想アドレス空間の差で、RSS の実測差は未確認。

`tests/capacity` では 128、256、512、1024 KiB の各容量について、割当順とディレクトリ順の異なるファイル群とレジストリキーを保存した。使用率約 75% の世代と満杯の世代を含む両スロットが従来の連続書込と全バイト一致した。最新世代番号を消した後も直前の世代を検査できた。別途 `tests/capvol` の A、B、C の実行に `9622d5de` と変更後のランタイムを交互に使い、先行する版と PE の組を入れ替え、スコープあり・なしを含む計 16 通りに成功した。物理障害からの復旧は未検証。

### 空ファイルの完了ポート試験の分岐

補助の Windows Server 2025 x64 / NTFS で同一の自作 `qceof` （SHA-256 `b5767fb375d23e244517fb3af02a1607885e2928be0aba8a4c060b683491f31e`）を実行した。[163594661358](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52846962741/job/163594661358) は保留後に失敗した完了パケットを取得し、[163598165612](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52847988475/job/163598165612) は `ReadFile` が 38 で即時終了、待ち時間 0 で 258、OVERLAPPED ポインターは NULL だった。後者のジョブは失敗したまま。[非同期読み取りの EOF](https://learn.microsoft.com/en-us/windows/win32/fileio/testing-for-the-end-of-a-file) はどちらの時点でも発生し得る。[完了ポートの取得](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus) の戻り値とポインターを分けて記録する（Win32、2026-12-30 参照）。

補助 Server x64 / NTFS で後者の全 96 語と一致したときだけ、同じ PE と新しい空ファイルでもう 1 回測る。2 回目も即時なら `qceof` の完了通知を確認できず失敗とする。Windows 11 参照、Linux の合格条件は変更していない。手元の x86-64 Linux で `qceof qdeofbatch ioeof ioend iosend` を各 PE で実行し、全 10 件が従来の `observed.txt` と一致した。

### CP932 のリンク先とプロセス起動

[linkkanji](../tests/linkkanji/SHA256SUMS) の PE を各 CPU 用に 1 回生成した。変更前の `e000f974` の手元の x86-64 Linux では両方とも `--args prepare` の SetPath / SetArguments 段階で終了 16。修正後は同じ PE で `tests/launch-shortcut --japanese` が通った。次の値は手元の最適化版の結果。ホストは gVisor 下の x86-64、両ゲストはインタープリター。

| 起動先 | リンクの作成者 | 親と子の ISA | ShellExecuteEx | 結果 |
|---|---|---|---|---|
| 表 ソ.exe | x64、ARM64 | 各 4 組 | A、W | 16/16 |
| Note Pad.exe | x64、ARM64 | 各 4 組 | A、W | 16/16 |

各起動で子の作業先、引数、表示指定、終了 73、親のハンドル数と 6 種の拒否を検査し、起動の前後で永続領域の SHA-256 を照合した。表とソの 2 バイト目はいずれも 0x5c。SetPath の A/W 相互読込、未対応のパスで既存値を失わないこと、別プロセスでの再読込も確認した。

`tools/unit` 内の `shelllink` で CP932 の 259 バイト、260 バイト、未完の文字、シェル内の 4 表現の矛盾、終端とオフセット、全長未満の入力を検査した。ASCII の既存出力は `tests/shelltarget.hex` とバイト一致。`nls uninorm locales dirunit`、`tests/native-entrypoints --streams` と `--shell`、`tests/appdesk-ui --links`、`tests/install-shortcuts`、`tests/shell-state`、`tests/startup-info --execute` も通った。AArch64 Linux の実行ファイルはクロスビルド済み。物理 2 ホストと日本語 Windows 11 での実測は未検証。

### シェルのストリームとリンクの参照比較（追試）

[9c54be41 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52845514440) は Linux x86-64 と ARM64、英語版 Windows 11 ARM64、補助 Server x64 の 4 ジョブが成功した。ARM64 のジョブ 163589703009 から自作 PE の SHA-256 と全 96 語を再照合し、`memstream`（使用 83 語）、`memseek`（86 語）、`linkedit`（52 語）が一致した。以前のジョブ 163587533717 は修正前の `memseek` 期待値で失敗しており、当時の結果は変更していない。[103c3e73 の NTFS](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52851562765/job/163610213814) では `qceof` が初回に保留後の完了通知まで進み従来の全 96 語に一致。即時 EOF の再試行はこの回では発生しなかった。

[e000f974](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52850544507) と [0639985e](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52852501818) は Linux の両ジョブが成功。アプリ一覧の名前変更、および後者で追加した CP932 の起動試験が対象。いずれも仮想環境で、目標の日本語版 Windows 11 と実機 2 台の確認は残る。

### サービスなしの MSI と保管されたアプリの再起動

手元の gVisor 上の Linux x86-64 で `tests/install-application --measure` を実行した。両 ISA の自作 [試験プログラム](../tests/msilinkapp/SHA256SUMS) は 3,584 バイトずつ。[媒体](../tests/msilinkapp/PACKAGES.sha256) は 13,312 バイトずつ。初回は従来のサービス用経路がエラー 50、普通のボリュームから起動する経路はエラー 193 となった。この 2 種類の拒否を維持したまま、アプリ用の経路を別途実装した。

| 確認項目 | 観測した結果 |
|---|---|
| 導入 | 各 MSI に対し独立した 2 ボリュームで終了 0、製品状態 5。キャッシュと配置した PE の全長・SHA-256 が元ファイルと一致 |
| 起動・操作 | アプリ × 親の 2 × 2 組でメニューのリンクから作業先を指定して起動。表示指定 1、引数なしを子の中で確認 |
| 保存 | 子が `GuestApp\予定.txt` を新規作成。BOM 付き UTF-16LE と CRLF の計 22 バイト。SHA-256 `b3f65e2519caa092e7c206aeb30d866a571bdc4cc95488d3c1939087566e25db` |
| 終了・再読込 | 別のランタイムから StartUp のリンクを明示的に開き、表示指定 7、`--instance` と保存内容が一致。再読込の前後でボリュームの SHA-256 は同じ |
| 誤指定 | サービスを含むパッケージ、PackageCode 不一致、未指定、別の実行パス、同じ長さの別の PE と通常の `--volume-child` を拒否し、未変更をハッシュで確認 |
| サービス | 試験サービス IBoxTest-F64A19D5 の照会が 1060。サービス付きの別の自作パッケージは `tests/install-shortcuts` で別途検証 |
| 同時操作・顧客間隔離 | この試験は順次実行。いずれも未検証 |

`application-record` の各行はホスト、アプリ ISA、親 ISA、操作、アプリと MSI の SHA-256、標準出力、終了コード、経過 ns、最大 RSS KiB、CPU µs をタブで区切ったもの。`build/measure` はコマンド開始から終了までを計測する。子孫全体の RSS 合算や常駐デスクトップのメモリ測定は含まない。手元の初回の 4 件の読込は 36.46〜42.38 ms。別試験も同じ環境で稼働していた。性能保証や物理ホストの値には使わない。

### 自作 MSI から導入したメモ帳の画面と保存

2026-12-30、手元の Linux x86-64（gVisor）で `tools/host && tools/unit && tests/install-application-ui` 相当の各段階を実行。[パッケージ](../tests/msipaper/PACKAGES.sha256) は x64 が 18,432 バイト、ARM64 が 18,944 バイト。[中の PE](../tests/notedesk/SHA256SUMS) は既存の自作エディターと同一。各行の前半は異種、再起動後は同じ ISA の親で試した。Web ビューアが受け取った [画面全体の SHA-256](../tests/msipaper/frames.sha256) で照合した。

| アプリ | 初回の親 → 再起動時の親 | 起動・操作 | 保存と再読込 | 切断・再接続 | 画面一致 |
|---|---|---|---|---|---|
| ARM64 | x64 → ARM64 | Enter で開き 2 行入力 | Ctrl+S、閉じて再表示、再起動後に再読込 | 保存済みの画面に復帰 | 9/9 |
| x64 | ARM64 → x64 | 同上 | 同上 | 同上 | 9/9 |

終了後と再起動後の各回、別プロセスで 1 件の登録、試験サービスなし（1060）、`GuestApp\机のメモ.txt` の 42 バイトを検査した。「一日の予定」「九時に集合」と空行を含む UTF-16LE の期待値は SHA-256 `752a8b846ec3ef63b2a83b239ee111923e0d016f81901b11a02fd9f68c47df20`。再読込だけの起動で保存領域のハッシュは不変。2 プロセスは同一セッション。複数顧客の同時操作と隔離、別の MSI、両物理ホスト、対象 Windows の結果は未検証。

直前の `fd6fb11e` で [コンソール試験を再測定](console-fd6fb11e-local.tsv)。同じ手元のホストで `tools/cell x86_64 x86_64` と `tools/cell x86_64 aarch64` を各 88 件実行し、`tests/console-records` で照合。コマンド経過中央値は順に 22.57 / 22.24 ms、CPU 中央値はともに 30,000 µs、最大 RSS は 11,352 / 11,304 KiB。デスクトップの値は含まない。

### サービスのない自作アプリの所要時間と RDP 操作

[`fd6fb11e` の計測 36 件](applications-fd6fb11e.tsv) は `tests/install-application --measure` の各操作を 4 通りの ISA ペアで 1 回ずつ実行したもの。Linux の [ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52856054208) と手元の試験を別にした。`tests/application-records` が媒体と PE の SHA-256、標準出力、終了コード、全ペアを照合する。表は経過時間の中央値（ms）とコマンド単位の最大 RSS（KiB）。手元の値は前節の初回とは別の測定。

| 実行環境 | 導入 | 保存 | 再読込 | 最大 RSS |
|---|---:|---:|---:|---:|
| GitHub Actions Linux x64 | 9.767 | 2.486 | 2.177 | 2,440 |
| GitHub Actions Linux ARM64 | 6.233 | 1.906 | 1.484 | 2,316 |
| 手元 Linux x64、gVisor | 156.660 | 79.728 | 35.875 | 16,472 |

2026-12-30 に手元の Linux x64 で [RDP 試験](../tests/rdp/launch.cjs) の `paper` を実行。自作クライアントが専用の Unix ソケット上で TLS と RDP を通し、起動元の x64 PE と自作 MSI の ARM64 PE を操作した。Enter で起動、日本語 2 行、保存、接続を切って復帰、Ctrl+W、ボタンで再表示、終了、同じ保存先で再起動後の再読込が一致。終了後と再起動後のファイル内容を別の PE で確認し、再表示後は保存領域全体も同じ SHA-256 だった。接続情報は再起動時に更新された。`tools/rdp-hostname` による両 ISA からの照会でもデータは変化しなかった。

この操作で外部に RDP ポートは開かない。標準 Windows クライアント、SSH で転送した場合の描画、ネットワーク遅延、物理機の性能、複数の顧客間の隔離は未検証。

### MSI とメモ帳を 2 セッションで同時に動かす

2026-12-30、[`81d59548` の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52858124184) で Linux x64 と ARM64 の両ジョブが成功。両方で `tests/install-application-ui` の両方向各 9 画面と 42 バイトの照合を確認した。`ebcca8c4` の手元の `tests/rdp-package` は Linux の両配布物の中身と Windows 接続設定を確認し、同じ CPU の x64 配布物で `paper` を含む 13 種類の操作試験を完了した。

次の表は手元の Linux x64（gVisor）上で、[Pod 定義](deploy.md#msi-から導入したメモ帳を-2-セッションで開く) から取り出したコマンドを実行した結果。`tests/prepare-media`、`tests/pod-paper` と `tests/pod-paper --rdp` を実行した。両セッションは起動元とアプリの 2 プロセスを各 1 組、合計 4 プロセスで操作した。両 Linux ホスト用にビルド。ここで述べる Pod 試験は手元でのオフライン試験で、実クラスタは未検証。

| 項目 | east | west |
|---|---|---|
| 起動 | x64 から ARM64 のメモ帳 | ARM64 から x64 のメモ帳 |
| 操作 | 一日の予定、九時に集合 | 十時の予定、西口に集合 |
| 保存・再読込 | 42 バイト、SHA-256 `752a8b84…8c47df20` | 42 バイト、SHA-256 `b50a4264…53f645e3` |
| 再接続 | 保存直後の画面一致 | 保存直後の画面一致 |
| 再起動 | 初期化・導入用マウントなしで読込 | 同左 |
| 同時操作 | コピー後に上書きし、貼り付けて保存 | 同時に異なる文を貼り付けて保存 |
| セッションの区別 | 相手のスコープでの再開を拒否 | 同左 |

[全画面の照合値](../tests/msipaper/pod.sha256) と [終了時の内容検査](../tests/pod-paper) を分けた。両方で再起動と再読込の前後の保存領域全体のハッシュが一致。別セッションの接続情報で画面を取得できないことも検査した。これは自作クライアントと専用ソケットでの試験。セッションを分ける仕組みの一部の確認に限る。カーネル、ボリュームとネットワークを含めた顧客間隔離の判定は保留。

私有媒体の準備では、最初の版でリンクを経由した配置先の試験が失敗した。配置先と開いたディレクトリの種類・デバイス・inode を照合してから内部に新規作成する変更を加えた。合成データの 1,536 バイトと 1 MiB、サイズ不正、ハッシュ不一致、重複作成、元ファイルと配置先のリンクの各試験が通った。`tests/state-scope` で以前の保存先と 5 種類の容量も再検査した。

### 自作 DLL 付きのコンソールアプリの導入と起動

2026-12-30。手元の Linux x64（gVisor）で `tools/host && tests/install-application-dll`。両 ISA の [14,336 バイトの MSI](../tests/msimath/PACKAGES.sha256) は [既存の client.exe と math.dll](../tests/dll/SHA256SUMS) を各 2,048 バイトのまま収録。インストール後に原媒体を外し、別プロセスから両ファイルを全バイトの SHA-256 で照合。各 ISA の [起動元](../tests/msimath/SHA256SUMS) がメニューのリンクを開いた。DLL で 31 と 67 を加算し、子の返り値を親が表示した。

| 子と DLL | 親 x64 | 親 ARM64 |
|---|---|---|
| x64 | 出力 `98`、終了 98 | 出力 `98`、終了 98 |
| ARM64 | 出力 `98`、終了 98 | 出力 `98`、終了 98 |

同じ組を `--dynamic` 付きでも確認した。どちらも PE の通常インポートを使用。DLL の参照が未指定なら未対応 DLL で停止、登録外の 2 本目は起動前に拒否、同じ参照の重複は 32、別 ISA の照合用ファイルと末尾だけ変更した照合用ファイルはそれぞれ 193 を取得。全操作で保存領域のハッシュは不変だった。`build/volumeimage` の合成データでは 4 本目だけ不一致の場合の予約と、転送時の再検査も確認した。この MSI の Windows 参照環境、物理ホスト、GUI や実機ドライバーは未検証。

直前の `fb45e886` の両 Linux 用 OCI を生成した。通常用インデックスは `800fe5b6657163083f0dfabdb79b2da104131328636802a2d9b0156fd8b238b9`、試験用は `d463f2746862f85cc78e0ca9cee67ab934103940df73826ea326fd4f958e104a`。[ローカルの 176 件](console-fb45e886-local.tsv) は x64 層から展開した実行ファイルと検査プログラムで `tests/pod-matrix` を実行。x64 / ARM64 ゲストのコマンド経過中央値は 18.86 / 17.35 ms、CPU 中央値は 30,000 / 20,000 µs、最大 RSS は 11,616 / 11,800 KiB。`tests/pod-paper` も同一の x64 層のホスト実行ファイルで通った。実クラスタでの実行は含まない。

### ファイル検索と名前の長さ

2026-12-30。手元の Linux x64（gVisor）で `tools/host && tests/native-entrypoints --paths`。両 ISA の自作 PE を各 1 回生成。各組の SHA-256 はリンク先に記録した。x64 と ARM64 でそれぞれ 61 項目が期待値と一致。`tools/host aarch64` はクロスビルド。

| 試験 | x64 PE | ARM64 PE | 照合内容 |
|---|---|---|---|
| [longfile](../tests/longfile/SHA256SUMS) | 13 | 13 | 容量照会、同じバッファ、日本語名、削除後のエラー 2 |
| [findpaths](../tests/findpaths/SHA256SUMS) | 24 | 24 | 同名の 2 候補、優先順位の反転、拡張子、末尾要素、モード変更エラー 87 と 5 |
| [findjp](../tests/findjp/SHA256SUMS) | 24 | 24 | CP932 の「表」、安全検索モード、プロセスの Path、範囲外の候補 |

上 2 組を Windows の比較試験にも登録。日本語 ACP と仮想ルートを前提とする `findjp` はランタイム用。実機および日本語版 Windows 11 の照合は未検証。

### 2 種類の Linux CI でのデスクトップ再試験

[81d59548](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52858124184) で Linux x64、ARM64 の両ジョブとも各 18 画面、再接続、42 バイトの文書を確認。[ebcca8c4](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52858914603) で両ジョブとも RDP 配布物の 13 構成と MSI 2 個を検査。[fb45e886](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52860974200) で両ジョブとも媒体の専用コピー、2 セッションの同時利用、再接続と再起動を通常ビューアと RDP で確認。いずれも仮想環境。実クラスタでの顧客間隔離は未検証。

### インストール後の Path からの起動

2026-12-30。手元の Linux x64（gVisor）で `tools/host && tests/install-application-path && tests/install-environment`。両 CPU 向け [13,312 バイトの自作 MSI](../tests/msimathpath/PACKAGES.sha256) をそれぞれ別のボリュームに導入し、媒体を外して新しいプロセスで検索した。検索した名前は `client`、補った拡張子は `.exe`、ファイル名へのポインターと 30 文字のパスを照合。4 組とも通常実行と `--dynamic` の両方で `length=30 type=6 missing=2 exit=98` を得て終了 98。プロセス内で Path を削除した場合と、独立した空のセッションではエラー 2。検索が成功しても子の起動を許可しない場合はエラー 5。全試行で導入済みと空のボリュームの SHA-256 は開始時と同じ。6 種類 12 個の MSI を生成し直し既定の SHA-256 と照合。ARM64 実機と日本語版 Windows は未検証。

[dbcd2144 の Linux x64 と ARM64 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52862537803) では両方とも、ショートカットを起点にする `tests/install-application-dll` で親子の ISA 4 組の終了 98 を確認した。同じコミットの [Server 2025 x64 の補助ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52862537803/job/163647445362) は `editpaste` で失敗。9 回目の貼り付けの文字数、内容の集計値、選択範囲が 3、62779、196611 の代わりに全て 0 だった。原因は未確定。[96 語の記録](../tests/editpaste/ninth-deleted.txt) と完全一致した場合だけ既存の補助機用再試行条件に追加し、上限は計 3 回、合格は従来の全項目一致のみ。手元の両 PE と [直前の Server ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52860974200/job/163642110986) は従来値と一致。

### SHLWAPI のパス試験の開始点

2026-12-31。Linux x64 上で 07a3eb8f のランタイムに [pathslots](../tests/pathslots/SHA256SUMS) と [shlparts](../tests/shlparts/SHA256SUMS) を投入。x64 と ARM64 で前者は 32 組とも未確認の 0、後者は `unsupported import PathFindExtensionW` で終了 255。参照試験は最初に出力形式だけを検査する。この時点で機能の合格はない。

### fd6fb11e の同一コンソール PE の照合

[CI 52856054208](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52856054208)（2026-12-30 開始、翌日集計）で [Linux 352 件](console-fd6fb11e-linux.tsv) と [Windows 104 件](console-fd6fb11e-windows.tsv) を取得。各 ISA で [O0、O2、O3、Oz の同じ 4 本](../tests/pe/SHA256SUMS) を使用。Windows の各入力を Linux 2 ホストで照合した 208 組は PE、入力、出力、終了値が一致した。`414243` は出力 `198` と終了 198、`7a7a7a7a` は `488` と終了 237。個別の入力、時間、SHA-256 は TSV 参照。

| Linux で表示された CPU | ゲスト | 自作インタープリター | 経過中央値 ns | CPU 中央値 µs | 最大 RSS KiB |
|---|---|---:|---:|---:|---:|
| x64 AMD EPYC 9V45 | x64 | 88/88 | 894072 | 977.5 | 1480 |
| x64 AMD EPYC 9V45 | ARM64 | 88/88 | 906040 | 997.5 | 1480 |
| ARM64 0x41 / 0xd84 | x64 | 88/88 | 716013 | 771.5 | 1292 |
| ARM64 0x41 / 0xd84 | ARM64 | 88/88 | 723998.5 | 783 | 1272 |
| [手元の x64、gVisor](console-fd6fb11e-local.tsv) | x64 | 88/88 | 22572458 | 30000 | 11352 |
| 手元の x64、gVisor | ARM64 | 88/88 | 22242082.5 | 30000 | 11304 |

| 英語版の補助参照環境 | ゲスト | 合格 | 経過中央値 ns | ピークワーキングセット最大 B |
|---|---|---:|---:|---:|
| Windows Server 2025 26100.34034 AMD EPYC 7763 | x64 | 52/52 | 5183050 | 3420160 |
| Windows 11 25H2 26200.10251 Cobalt 100 | ARM64 | 52/52 | 6884450 | 4448256 |

GitHub ホステッドランナーおよび手元の隔離環境でのコマンド単位の値。物理機 4 通り、日本語版 26H2、デスクトップの応答時間はこの表では未検証。ソース `fd6fb11e540711dc1df0744e32941b229a4bf572` 上で `tools/host && tools/unit` の後、ホストに対応する 2 行だけを実行する。後続コミットでの保存記録検査は最後の 2 行。

```bash
tools/cell x86_64 x86_64
tools/cell x86_64 aarch64
tools/cell aarch64 x86_64
tools/cell aarch64 aarch64
tests/console-records
tools/console-summary fd6fb11e540711dc1df0744e32941b229a4bf572 docs/console-fd6fb11e-{linux,windows}.tsv
```

### ファイル検索 04f1b354 の補助機比較

[Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52865622141/job/163657975700) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52865622141/job/163657975252) は各ゲストで `longfile`、`findpaths`、`findjp` の 61 項目を照合。[英語版 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52865622141/job/163657975552) では同じ x64 バイナリの先頭 2 組 37 項目を照合し、`editpaste` も従来の 60 項目と一致した。

### 導入済みの EXE を検索する CI

[07a3eb8f の Linux x64 と ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52866409723) でそれぞれ `tests/install-application-path` に合格。両 ISA で生成した 2 本の親と 2 組の EXE・DLL を交差させ、各ホストで 4 組の `length=30 type=6 missing=2 exit=98` を確認した。親の Path を削除しても次の起動では導入状態から再構成できた。

### SHLWAPI の照合

2026-12-31。手元の Linux x64（gVisor）。`tools/host && tests/native-entrypoints --shell-paths` で [関数番号 32 組](../tests/pathslots/server.txt)、[文字列 18 例](../tests/shlparts/server.txt) を比較した。基準は [b213d28f の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52866972782/job/163662563369) で実行した同じ x64 PE。初回の 7 例の差を受けてドライブのみの場合と、単独の先頭区切り、共有名の末尾の処理を修正。x64 と ARM64 のゲスト両方で全数値が一致した。後者の比較元も Server x64。

| 追加試験 | x64 と ARM64 それぞれの一致数 | 照合した内容 |
|---|---:|---|
| [shltext](../tests/shltext/SHA256SUMS) | 29/29 | 拡張子の追加・置換・除去、引用符、引数 |
| [shljoin](../tests/shljoin/SHA256SUMS) | 34/34 | 連結、共通部分、ワイルドカード、親ディレクトリ |
| [shldirs](../tests/shldirs/SHA256SUMS) | 16/16 | ファイル、空フォルダー、子の生成と削除 |
| [shlcp](../tests/shlcp/SHA256SUMS) | 29/29 | CP932 の「表」、返却位置、容量不足時のガード |

表は自作期待値との比較。上 3 本は参照環境にも追加した。全体で 64 個の入口を直接インポートする。[単体試験](../tests/shlunit.c) は 7 文字の集合で長さ 0〜6 の全 137,257 通りと上限付近の長さを検査。返す位置の範囲と、根まで短縮した文字列を再度短縮しても長さが変わらないことを確認した。`tools/host aarch64` はクロスビルド。実機、日本語版 Windows 11 26H2 上の同一性は未検証。

### PathCch の拡張子、区切り、ルート

2026-12-31。Linux x64（gVisor）で `tools/host && tests/native-entrypoints --pathcch`。x64、ARM64 の各 PE で [cchfile](../tests/cchfile/SHA256SUMS) の 34 項目、[cchroot](../tests/cchroot/SHA256SUMS) の 37 項目を照合した。拡張子前の 321 単位、日本語文字、終端アドレスと残量、容量 0 と 2³²+40、容量不足時の不変領域、拡張ドライブ・共有パスの接頭辞、ボリューム GUID 形式を含む。いずれも自作期待値。`tools/host aarch64` はクロスビルド。対象 OS と物理機は未検証。

### PathCch の正規化と連結、PathAlloc の解放

2026-12-31。Linux x64（gVisor）で `tools/host && tests/native-entrypoints --pathcch` を実行。各 PE の観測値を自作の期待値と照合した。

| 試験と SHA-256 | 各ゲストの項目数 | Windows x64 PE | Windows ARM64 PE |
|---|---:|---|---|
| [cchjoin](../tests/cchjoin/SHA256SUMS) | 49 | 一致 | 一致 |
| [cchalloc](../tests/cchalloc/SHA256SUMS) | 25 | 一致 | 一致 |

日本語名、`.` と `..`、共有パス、別ドライブ、出力先と入力の重なり、終端の有無で変わる容量不足、304 単位の入力、長いパス対応の強制有効・無効、フラグの矛盾、2 つの返却領域の独立性と解放を含む。先行 71 項目、`--paths`、`--shell-paths`、`--contracts`、単体試験 systems、shlunit も通過。`tools/host aarch64` はクロスビルド。物理機と日本語版 Windows 11 での比較は未検証。

### Windows Server 2025 x64 のパス比較

2026-12-31。[7d74f4c0 の参照試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52869636201/job/163671536147) は shltext 29、shljoin 34、shldirs 16 項目が同一ハッシュの x64 PE で一致した。[a3b72601 の参照試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52870145170/job/163673268439) は cchroot の全 37 項目が一致し、cchfile の 34 項目中 3 項目が不一致だった。

321 単位の相対名では拡張子追加と削除がともに `0x80070057`、検索は成功して終端を指す。編集時の長さの扱いと [比較値](../tests/cchfile/expected.txt) を修正した。長さ別の [cchrange](../tests/cchrange/SHA256SUMS) と MSI の構成変更用 [msimaint](../tests/msimaint/SHA256SUMS) は先に両 PE で記録の形式と同一性を確認した。対象の日本語版 Windows 11 上の測定は未検証。

### fb45e886 のコンソール試験と OCI

[GitHub Actions 52860974200](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52860974200) で Linux の [352 件](console-fb45e886-linux.tsv) と Windows の [104 件](console-fb45e886-windows.tsv) を記録した。各 Windows 記録と同じ PE、同じ入力で走らせた Linux の両ホストを比較し、208 組で標準出力と終了値が一致した。集計は 2026-12-31。各行の SHA-256、コミット、入力、実測値はリンク先の TSV にある。

| Linux 環境 | Windows PE | 試行 | 経過中央値 ns | CPU 中央値 µs | 最大 RSS KiB |
|---|---|---:|---:|---:|---:|
| CI x64 AMD EPYC 7763 | x64 | 88 | 1096982.5 | 1215.5 | 1496 |
| CI x64 AMD EPYC 7763 | ARM64 | 88 | 1090390.5 | 1210 | 1496 |
| CI ARM64 0x41 / 0xd84 | x64 | 88 | 707860.5 | 770 | 1356 |
| CI ARM64 0x41 / 0xd84 | ARM64 | 88 | 718605.5 | 781 | 1336 |
| [手元の x64、gVisor](console-fb45e886-local.tsv) | x64 | 88 | 18859987.5 | 30000 | 11616 |
| 手元の x64、gVisor | ARM64 | 88 | 17347689 | 20000 | 11800 |

| 英語版の補助参照環境 | Windows PE | 試行 | 経過中央値 ns | ピークワーキングセット最大 B |
|---|---|---:|---:|---:|
| Windows Server 2025 26100.34034 AMD EPYC 7763 | x64 | 52 | 3989000 | 3416064 |
| Windows 11 25H2 26200.10251 Cobalt 100 | ARM64 | 52 | 5955600 | 4308992 |

両 Linux 上では自作インタープリターを使用。ホスト名はランナーが報告した CPU。物理機での 4 セル、日本語版 Windows 11 26H2、Kubernetes での経過時間は未検証。計測値はコマンド全体が対象。RDP の遅延と切断中の負荷は含まない。リポジトリで各 CPU の `tools/cell` を対応するホストで実行できる。

```bash
tools/cell x86_64 x86_64
tools/cell x86_64 aarch64
tools/cell aarch64 x86_64
tools/cell aarch64 aarch64
tests/console-records
tools/console-summary fb45e8868c969463821952ada00841ae94f29008 docs/console-fb45e886-{linux,windows}.tsv
```

### MSI による削除、文書の保持、同じ製品の再導入

2026-12-31。手元の Linux x64（gVisor）、両ゲストとも自作インタープリター。`tools/host && tests/remove-application` を実行した。[自作 MSI](../tests/msimaintapp/PACKAGES.sha256) は各 13,312 バイト。[導入対象](../tests/msilinkapp/SHA256SUMS) は両 ISA とも既存の 3,584 バイトの PE を使用した。[削除元](../tests/msiremove/SHA256SUMS) は両ゲストで 16 個のインポートを照合。

| MSI 内のアプリ | 削除元 | 成功した API | 文書の保存 | 削除後に別プロセスで製品の消失を確認 | 同じ MSI を再導入し再読込 |
|---|---|---|---|---|---|
| x64 | x64 | MsiConfigureProductW | 成功 | 成功 | 22 B 一致 |
| x64 | ARM64 | MsiConfigureProductA | 成功 | 成功 | 22 B 一致 |
| ARM64 | x64 | MsiConfigureProductExW | 成功 | 成功 | 22 B 一致 |
| ARM64 | ARM64 | MsiConfigureProductExA | 成功 | 成功 | 22 B 一致 |

- 削除後は実行ファイル、MSI キャッシュ、メニューとスタートアップのリンクが開けず、登録済みアプリとしての起動も拒否された。2 度目の要求は 1605。空のフォルダーについて、導入時に作ったものと既存のものを分けて確認した。
- スコープ不一致、PackageCode 不一致、対象外の製品、通常のディレクトリ変更、無効な引数、部分削除、開いたままの EXE またはキャッシュを含む拒否試験の前後でボリュームの SHA-256 は一致した。削除アクションのない従来の製品も変更されなかった。
- [単体試験](../tests/removeunit.c) で 32 ビットを超える ID、配列の順序、ディレクトリの再作成、保持対象と所有情報の不一致、個数と整数の上限を確認した。`tools/host aarch64` はクロスビルド。物理機、対象 Windows での実際の削除、顧客間隔離は未検証。
- [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52872120763/job/163679907987) の同一 PE では [公開番号](../tests/msimaint/server.txt) を確認した。MsiConfigureProduct は A が 15、W が 16。Ex は A が 189、W が 190。同じジョブでパス関数の cchfile、cchroot、cchjoin、cchalloc の計 145 項目も一致した。

### パス長と接頭辞の比較（2026-12-31）

[自作 cchrange](../tests/cchrange/client.c) は相対、ドライブ、拡張ドライブ、UNC、拡張 UNC の 5 種類を、終端を除き 32、257、258、259、260、261、262、266、321 UTF-16 単位に調整する。拡張子の追加と結果の末尾、検索位置、改名、削除、末尾区切りの追加と削除、通常と拡張の正規化を比較した。[76b03fea の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52872120763/job/163679907987) で採録した [45 組の各 9 項目](../tests/cchrange/server.txt) に修正後の手元の Linux x86-64 で両 ISA の PE が一致した。`tests/native-entrypoints --pathcch` で再現する。文字列だけの試験で共有先や実ファイルへのアクセスはない。Windows 11 日本語版の判定は保留。

### 仮想バス上のメモリー装置（2026-12-31）

`tools/host && tests/pnp-devices && tests/devices && tests/driver-service`。手元の Linux x86-64 で [同じ PE と SYS](../tests/pnp/SHA256SUMS) を別プロセスの命令解釈器で動かした。両 ISA の [生成手順](../tools/pnp-probe) は空の build/pnp に対して各 1 回実行する。ホストのカーネル、実デバイス、ネットワークを介した装置アクセスは行わない。

| アプリ | 自作 SYS | 追加と起動 | 列挙、排他 I/O、開き直し | 終了処理と取り外し | stdout | 終了値 |
|---|---|---|---|---|---|---:|
| x64 | ARM64 | 成功 | 成功 | 成功 | 空 | 0 |
| ARM64 | x64 | 成功 | 成功 | 成功 | 空 | 0 |
| x64 | x64 | 成功 | 成功 | 成功 | 空 | 0 |
| ARM64 | ARM64 | 成功 | 成功 | 成功 | 空 | 0 |

- [アプリ](../tests/pnp/client.c) が A/W の一覧を比較し、別インスタンス、別クラス、短いバッファー、2 回目の排他オープン、読み取り専用ハンドルへの書き込みを検査した。`仮想機器、接続中` の終端を含む 18 バイトとオープン回数 2 を照合した。再読込は同じ装置の存続中に限る。最終ハンドルをアプリが閉じずに終えた後、[ドライバー](../tests/pnp/pad.c) が Cleanup、Close、Remove の順序を検査した。
- [仲介側](../tests/irp.c) では任意の 32 種類の GUID から各 16 バイト位置の 1 ビットだけを変えた 512 件を拒否。開始前と終了後、旧方式と新方式の取り違え、[NT 名](../tests/ntname.c) の長さも検査した。別顧客間の隔離保証、実機での着脱、実機ドライバーの署名と実行、Windows 側での SYS 実行は判定外。Linux ARM64 はここではクロスビルドのみ。
- 大型 MSI の回帰試験 `tests/install-coupled --cache-start` で最初は `worker mapping 0xc` と子プロセス終了 255 を観測。[権限表](../src/imagepages.h) を縮小し、同じ制限のまま両ゲストで 164 MiB のキャッシュ全体、CRC、製品、サービス、異種 ISA の相手を照合できた。`llvm-size -A` で測った ib_guest は Linux x86-64 用で 974,160 → 909,136 バイト、ARM64 用で 973,669 → 908,645 バイト。どちらも ELF 内の領域サイズで RSS とは異なる。
- 別試験の [b213d28f の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52866972782/job/163662563789) は pathslots の 32 組、shlparts の 18 組が Windows Server x64 の記録に一致した。[1069bdab の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52876761814/job/163695378189) では模擬相手の起動と応答が PowerShell 7.6.11 で 434 ms と 128 ms、5.1.26100.34029 で 345 ms と 186 ms。実際の接続遅延を測る試験とは別に各 1 回記録した。

### パスの字句処理（2026-12-31）

[1069bdab の Windows Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52876761814/job/163695378189) で [採録した 40 件](../tests/cchforms/server.txt) のうち、当初の Linux 実装との差は 12 件。`tests/native-entrypoints --pathcch` で修正後の Linux x86-64 上の両 PE が全件一致した。既存の 45 組の長さ試験と 145 項目も一致した。[単体試験](../tests/cchforms/unit.h) では 5 記号で長さ 0～7 の全 97,656 文字列について 4 種類のオプションで入出力の番兵と終端を確認した。最大長の前後と入出力の重複も試した。全列挙は境界の検査に限る。別の [55 件](../tests/cchsteps/client.c) は Windows 採録用で、手元では x64 と ARM64 の出力が互いに一致した。

### 構成マネージャーと SetupAPI（2026-12-31）

- `3d2a3ff9` の仮想装置は GitHub Actions の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52879056209/job/163703026136) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52879056209/job/163703026509) でそれぞれ同じ 4 組が通った。両方とも仮想環境。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52879056209/job/163703026639) と [同じ PE の再測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52879718747/job/163705182813) を比較した。容量ゼロでは CR_INVALID_POINTER を返した。フィルター指定時の ANSI 空一覧は終端の次の 2 バイトが一定でなく、OS 比較では成功した空一覧の使用範囲だけを照合する。Linux は未使用領域を保持し、両ゲストが [再測定の 16 件](../tests/cfglists/server.txt) に一致した。
- [新しい試験用 PE](../tests/setupdev/client.c) は詳細のサイズ照会で得た装置情報、ID の文字数、親子、兄弟の終端、短い領域への部分転送、SetupAPI と CM の列挙結果、W と A の両方で開いたときのオープン回数を検査する。破棄済みと別の集合の情報、構造体サイズ違い、16 件を超える同時割り当ても確認した。比較 OS で実行するのは [空の集合と未登録クラスだけを扱う PE](../tests/setupnone/client.c) に限る。
- `tools/host && tools/unit && tests/pnp-devices --measure`。同時実行の後、同じ 8 組を個別に実行し、標準出力が空で終了 0 であることを確認する。`pnp-record` にホスト CPU、試験、アプリと SYS の順で CPU と SHA-256、終了値、全所要時間 ns、wait4 の最大 RSS KiB、ユーザーとシステムの CPU 合計 µs を記録する。RSS が未取得なら空欄にする。個々のプロセスのピーク値の合計やデスクトップ応答時間とは異なる。
- 手元の Linux x86-64（gVisor）での開発時の計測。組み合わせごとに 1 回。Windows 11 指定ビルドとベアメタルは未検証。

| 試験 | アプリ | SYS | 経過 ms | 最大 RSS KiB | CPU µs |
|---|---|---|---:|---:|---:|
| pnp | x86_64 | aarch64 | 37.761 | 12424 | 60000 |
| pnp | x86_64 | x86_64 | 31.979 | 11816 | 40000 |
| pnp | aarch64 | aarch64 | 33.542 | 11100 | 50000 |
| pnp | aarch64 | x86_64 | 37.343 | 11632 | 70000 |
| setupdev | x86_64 | aarch64 | 39.712 | 11284 | 50000 |
| setupdev | x86_64 | x86_64 | 30.211 | 10416 | 50000 |
| setupdev | aarch64 | aarch64 | 35.862 | 10864 | 60000 |
| setupdev | aarch64 | x86_64 | 38.400 | 11264 | 60000 |

[同一 PE の Windows 11 ARM64 での比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52875540091/job/163691289233) では、パス長 45 組、cchfile、cchroot、cchjoin、cchalloc の計 145 項目と MSI 保守 8 組が保存した記録に一致した。Windows 11 25H2 英語版 26200.10251。`e00e0693` のコンソールは `tools/ci-log 52875540091 | tools/compare 出力先` で Linux 352 行と Windows 104 行のうち比較可能な 208 組の一致を確認した。

### ドライブ相対パスと拡張表記

[3c5b5f63 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52879718747/job/163705182813) で [55 組](../tests/cchsteps/server.txt) を採取した。修正前の差は `C:x\..\b`、`C:..\b` とフラグ 16 の `C:`、`C:a`。修正後、手元の Linux x64 で両 ISA の PE とも 55 組の戻り値と出力が一致した。`tests/native-entrypoints --pathcch` と `tests/reference.ps1` で全件を照合する。日本語版 26H2 は未検証。

### e00e0693 のコンソール試験

[CI 52875540091](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52875540091) の [Linux 352 件](console-e00e0693-linux.tsv) と [Windows 104 件](console-e00e0693-windows.tsv) を `tests/console-records` で再計算。Windows Server 2025 x64 と Windows 11 ARM64 の記録を同じ PE、同じ入力の Linux 2 環境と照合し、208 組で標準出力と終了コードが一致した。Linux でのみ生成した入力は Windows との照合数に含めていない。

| Linux CI の仮想 CPU | PE | 試行 | 経過中央値 ns | CPU 中央値 µs | 最大 RSS KiB |
|---|---|---:|---:|---:|---:|
| x64 AMD EPYC 7763 | x64 | 88 | 1111294.5 | 1230 | 1392 |
| x64 AMD EPYC 7763 | ARM64 | 88 | 1080707 | 1200 | 1352 |
| ARM64 0x41 / 0xd84 | x64 | 88 | 762566 | 827 | 1452 |
| ARM64 0x41 / 0xd84 | ARM64 | 88 | 747030 | 811.5 | 1400 |

全件インタープリター。物理ホスト 4 セルとデスクトップの応答遅延はこの表では未検証。集計の再現には `tools/console-summary e00e0693b61cb9d3a28a969690318e878e8602a3 docs/console-e00e0693-{linux,windows}.tsv` を使う。

### 仮想装置の説明と識別子の照会

[91f9a158 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52883691021/job/163718349837) の空集合 6 組と、手元の Linux x64 上の x64／ARM64 アプリの出力が[一致](../tests/setupnone/server.txt)。Windows 側ではクラスの対応、空一覧の終端、集合の破棄のみを観測し、実機を開いていない。

`tools/host` と `tests/pnp-devices` で追試できる。新しい自作アプリと SYS は手元の x64（gVisor）で 4 通りとも無出力、終了 0。SYS は接続直前に 9 項目を照会し、開始後のアプリは 12 項目を 2 系統の API の A/W 双方で検証した。CP932 の日本語名、複数の ID、必要長、1 バイト不足、無効な装置情報、未登録値と破棄後のハンドルを検査した。x64 ネイティブビルドと ARM64 クロスビルドの両 ELF で `tools/audit` が通過。実機、顧客間隔離、Windows 上でのドライバー動作は判定しない。`tools/abi-probe devprops` と `tools/propdriver-probe` は空のビルド先に各 ISA を 1 回だけ生成し、配布元のハッシュと比較する。

### ドライブ相対パスと装置列挙の追試

[3c5b5f63 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52879718747/job/163705182420) では、ドライブ相対表記など 55 組が Windows Server と一致した。[6f80b73a](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52884249207) では Linux 両 CI と Windows Server で同じ比較を通過。対象の日本語版 26H2 と物理ホストは未検証。

[91f9a158](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52883691021) の装置列挙について、[24 件の計測](devices-91f9a158.tsv) を `tests/device-records` で照合した。各行はアプリと SYS の 4 組を 1 回ずつ実行した時間の範囲と、その中の最大 RSS を示す。起動・終了を含む。アプリの標準出力は空、終了値は 0。時間は操作 1 回の待ち時間には換算しない。

| 環境 | PnP 経過 ms | 最大 RSS KiB | SetupAPI 経過 ms | 最大 RSS KiB |
|---|---:|---:|---:|---:|
| 手元 x64、gVisor | 31.979–37.761 | 12424 | 30.211–39.712 | 11284 |
| [Linux CI x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52883691021/job/163718350060) | 2.209–2.289 | 1584 | 2.479–2.594 | 1584 |
| [Linux CI ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52883691021/job/163718350081) | 2.163–2.255 | 1720 | 2.432–2.482 | 1592 |

[7b756296](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52886020509) の追加プロパティ試験も Linux CI x64 と ARM64 で各 4 通り通過。この結果は上の経過時間に含めていない。

### 自作サービスと画像専用 PE を含む MSI

`tools/host && tools/unit && tests/install-badge --measure`。手元の x64（gVisor）で [MSI](../tests/msibadge/PACKAGES.sha256) は x64 57,344 バイト、ARM64 57,856 バイト。[画像専用 PE](../tests/msibadge/SHA256SUMS) は両方 43,520 バイト。自作のサービスと読み取り専用の媒体だけを使用した。

- 保存対象の画像を破損させた場合は両方とも 1620。ボリュームのハッシュは一致し、サービス照会は 1060。PE の単体試験で短い入力、重なる領域、画像とグループの不一致も拒否した。
- 正常な場合は両方とも `MsiInstallProduct=0`。元の媒体を外してから両 ISA の別プロセスで照合し、製品 1 件、サービスの停止状態、画像と MSI の長さ・SHA-256、ショートカット 2 件の A/W 読み取りが全 4 組で一致した。各サービスを保存先から 2 回起動し、実行状態 4 と停止後の状態 1 を確認した。
- 以下は別のビルド試験を同時実行した単発値。導入にはサービス登録、起動試験には照会、停止、仲介側の終了も含む。CPU 差の推定には使わない。実際の Windows での導入、第三者製品、実機、顧客間隔離は未検証。

| MSI | 操作 | 経過 ns | 最大 RSS KiB | CPU µs |
|---|---|---:|---:|---:|
| x86_64 | 導入 | 258481248 | 15768 | 160000 |
| x86_64 | 起動 1 | 42044692 | 12100 | 60000 |
| x86_64 | 起動 2 | 44212466 | 12664 | 60000 |
| aarch64 | 導入 | 160852996 | 15404 | 140000 |
| aarch64 | 起動 1 | 53416135 | 11740 | 40000 |
| aarch64 | 起動 2 | 44294137 | 12020 | 70000 |

### 導入済み画像の抽出と破棄

2026-12-31、手元の Linux x86_64 隔離環境。`tools/host && tests/install-badge && tests/install-shortcuts` を実行した。各パッケージを導入した後、別プロセスで [同じ照会用 PE](../tests/iconextract/SHA256SUMS) を使った。

| 入力 | パッケージ ISA × 読取 ISA | 照合内容 |
|---|---|---|
| [画像専用 PE](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/fb73f293/tests/iconextract/pe.txt) | 2 × 2 全件一致 | 42 値。大小同時取得、個別取得、ID 17、幅・高さ・中心座標・描画色を含む |
| [単独の ICO](../tests/iconextract/ico.txt) | 2 × 2 全件一致 | 34 値。ID 17 の画像なし、サイズと色、範囲外の番号も検査 |

[上限試験](../tests/iconlimit/client.c) は 16 個中 15 個を占有後、大小 2 個の取得がエラー 8 となり、両出力の値が保存されることを確認した。直後の 1 個取得、二重解放の拒否、再利用、共有違反の検査も通った。当初は同一プロセスからの繰り返し読み取りで仲介の上限に達したため、画像の先読み量を半減して再試験した。ARM64 向けランタイムはクロスビルド。Windows での比較は自作の画像専用 PE に限定し、参照側で MSI の導入やサービスの起動を行わない。

### サービス付き自作 MSI の実測

[98020334 の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52888694452) と手元の結果を合わせた [18 件の記録](badge-98020334.tsv) を `tests/badge-records` で検査する。再現は同コミットで `tools/host && tools/unit && tests/install-badge --measure`。MSI、画像、サービス、起動元と相手側の PE をハッシュで識別する。標準出力は試験が完全一致を確認した文字列を記録し、改行を `\n` と表した。起動時は別 ISA の照会用 PE がサービスを起動して停止を待つ。

| Linux 環境 | 導入 2 回の範囲 ms | 起動・停止 4 回の範囲 ms | 導入時の最大 RSS KiB | 起動・停止時の最大 RSS KiB |
|---|---:|---:|---:|---:|
| Actions x86_64 | 13.495–14.863 | 2.462–2.626 | 2752 | 1868 |
| Actions aarch64 | 8.613–8.798 | 2.372–2.521 | 2620 | 1476 |
| 手元 gVisor x86_64 | 160.853–258.481 | 42.045–53.416 | 15768 | 12664 |

各行とも自作の x64 と ARM64 の製品が対象。計測にはプロセスの開始と終了も含む。仮想環境の値であり、物理ホストや実運用での応答時間と同一視できない。

### 画像参照とメモ帳の削除後の再読込

- [23320ccc の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52890267723) では Windows Server 2025 x64 26100.34034 と Windows 11 ARM64 25H2 26200.10251（いずれも英語）の [42 項目](../tests/iconextract/windows.txt) が相互に一致した。ランタイムは 41 項目一致。画像グループが 1 件のときに 2 件を要求した場合、第 2 要素が両配列ともゼロかを示す 6 項目目に差があり、当初の判定は失敗した。第 1 要素のサイズ、中心と描画色は一致した。[追加試験](../tests/iconslots/client.c) は余った位置の数値を出力せず、初期値・返却ハンドルとの等値を報告する。同コミットで Linux の `scaled` 単体試験がファイル読取処理に依存したため、呼出先をシェルの分岐に移した。
- 手元の Linux x86_64 隔離環境で `tools/host && tools/unit && tests/install-application-ui --icon`。自作 [MSI](../tests/msiiconapp/PACKAGES.sha256) は x64 61,952 バイトと ARM64 62,464 バイト。元の媒体を外した後、逆の ISA の起動元と同じ ISA の起動元を順に使用。製品ごとに 12 回、[画面全体](../tests/msiiconapp/frames.sha256) を照合した。画像領域 32×32 の全画素が元の図柄と一致し、前の版と共通の 18 画面では旧図柄の領域外に変化はなかった。
- 両製品とも日本語 2 行の入力、保存、切断・再接続、再起動、再読込を確認した。画像を開いたままの削除は 1603 でボリューム不変。閉じた後の削除は 0。別プロセスから製品の登録がなく、実行ファイル、画像、MSI キャッシュ、リンク 2 件が消えたことを確認した。UTF-16LE の文書は 42 バイトで削除前、削除後、再導入後の SHA-256 が一致。第三者のアプリ、対象の日本語版 Windows、顧客間の隔離については未検証。

### 画像付きメモ帳の RDP 操作

2026-12-31。手元の Linux x86_64 隔離環境のローカルソケットで、`notebook`（起動元 ARM64、メモ帳 x64）と `paper`（逆方向）の各セッションに接続し、起動、入力、保存、切断後の再接続、ランタイム再起動後の再読込を確認した。接続先に保存された 42 バイトの文書とボリューム全体の SHA-256 も照合した。F5 で同じ画面に戻ると差分通知が来ないため、試験では画面の再送を要求する。標準 Windows クライアントからの実接続や外部ネットワークの遅延は未検証。

- ソースからの操作試験は `tools/host && tools/unit && tools/rdp-node fetch && tests/rdp-check`。配布物は `tests/rdp-package` で作成・照合する。メモ帳の専用媒体は新規作成時のみ導入する。
- `tools/rdp-profile --notebook | tee build/notebook-profile.tsv` と `tests/rdp-records --notebook` で測定・検査する。起動は新規 MSI 導入、ローカル接続、メモ帳の表示まで。異なる文書を 1、2 セッションでそれぞれ 32 回保存する。測定前に各セッションの保存済み文字列と表示を確認し、操作中は受信した画面全体が一致するまで計時する。停止後は個別の文書の内容も照会する。CPU はプロセス群のクロック刻み、メモリは各測定点における RSS の合算。共有ページの重複があり得る。PSS が読めない場合は空欄にする。複数文書の一致だけでは顧客間隔離の証明にはならない。
- [c2149959 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52892338086) では英語版 Windows Server x64 と Windows 11 ARM64 の [両方](../tests/iconslots/windows.txt) で、同じサイズを最大 2 件求めると返り値は 2。当初予想した 1 と異なるため試験が失敗した。2 番目の要素は初期値とも先頭のハンドルとも異なった。[個別の再試験](../tests/iconbatch/client.c) ではハンドルごとに寸法と描画結果を比較する。

### 仮想装置の 15 属性

2026-12-31。`tools/host && tools/unit && tests/pnp-devices --measure`。入力は [自作のアプリ](../tests/devkeys/SHA256SUMS) と [自作のドライバー](../tests/keydriver/SHA256SUMS)。再生成は空の build ディレクトリで `tools/abi-probe devkeys keynone && tools/propdriver-probe --typed` を一度だけ実行する。

- 手元の Linux x86_64 隔離環境で、アプリと SYS の x64、ARM64 の全 4 組が成功した。開始時の PDO で 15 属性を検査し、同じ属性を SetupAPI と Configuration Manager で照合した。キーの重複・欠落、型と長さ、終端、未登録のキー、短い出力先、解放後のハンドルも検査した。各組の標準出力は空、終了コードは 0。
- 最適化したビルドで、各組 1 回の起動から終了まで 48.327–50.844 ms、最大 RSS は 10,824–13,432 KiB。ARM64 ランタイムはクロスビルド。比較用 Windows では自作クラスの空の集合だけを照会し、SYS をロードしない。

### RDP 版の保存時間

[fb73f293 の手元の記録](notebook-fb73f293-local.tsv)。2026-12-31、Linux x86_64、gVisor 内のローカル接続で `tools/rdp-profile --notebook` を実行。別のビルドが同時進行していた。パッケージは x64、起動元は ARM64 で固定。1 セッションにつき接続中 7 プロセス、切断中 6 プロセス。操作時の CPU はプロセス群の合計秒数を示す。

| 同時数 | 起動 ms | 保存回数 | 保存 p50 / p95 ms | 操作中の CPU 秒 | 待機 / 操作 / 切断時 RSS 合計 KiB | 再接続 ms |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 3474.2 | 32 | 149.3 / 192.5 | 3.51 | 204628 / 202020 / 196684 | 185.8 |
| 2 | 4206.0 | 64 | 164.5 / 229.9 | 6.02 | 412980 / 408024 / 399296 | 266.4 |

待機時・切断中の各約 0.5 秒間は、両条件で CPU 刻みの増分が 0。計測粒度は 10 ms。配布物は `tests/rdp-package` で Linux 両 ISA の収録物と Windows 用の設定を照合し、手元の x64 で 14 種類の画面と再開を検査した。

### 配布版のメモ帳を RDP から操作した結果

[fb73f293 の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52893494972) は x64・ARM64 の両方で成功。[CI の 20 件](notebook-fb73f293-ci.tsv) と [手元の 10 件](notebook-fb73f293-local.tsv) を分離した。下表は仮想ランナー同士の比較。導入から初回描画まで、保存操作から描画一致まで、切断後の再接続から復元までをミリ秒で示す。メモリは各区間の RSS 合計 KiB。1 行につき接続待機、操作、切断の順に並べた。CPU の単位は 1/100 秒で、待機と切断の観測は各約 0.5 秒。0 は測定刻み未満を含む。

| Linux CI | 同時利用数 | 初回 ms | 操作 p50 / p95 ms | 再接続 ms | CPU 刻み | RSS KiB |
|---|---:|---:|---:|---:|---|---|
| x64 | 1 | 430.7 | 9.6 / 12.3 | 43.6 | 0 / 62 / 0 | 96732 / 95240 / 92764 |
| x64 | 2 | 448.7 | 11.4 / 15.8 | 66.5 | 0 / 117 / 0 | 193848 / 192648 / 185072 |
| ARM64 | 1 | 439.9 | 9.1 / 11.4 | 39.1 | 0 / 46 / 0 | 91008 / 91196 / 88728 |
| ARM64 | 2 | 473.2 | 8.9 / 13.6 | 54.4 | 0 / 86 / 0 | 187460 / 184960 / 180040 |

再検査は `tools/rdp-records --notebook saved-ci fb73f293aba8697310f21a7b2565785ca5c41b79 <docs/notebook-fb73f293-ci.tsv`。同じコミットで生成した [導入済みメモ帳](../tools/rdp-start) を 1 または 2 組立ち上げ、各 32 操作した。外部回線とベアメタルは未測定。

### 一括取得と空の装置集合の再検査

- [fb73f293](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52893494972/job/163750965693) と [5947f18d](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52894802468/job/163755276586) の Windows Server 2025 x64 で [一括取得 94 値](../tests/iconbatch/windows.txt) が一致した。先頭の大小、大小の各 2 枠、両方 2 枠の順で、生成されたハンドル数は 2、2、2、4。戻り値は全て 2。最後の組は大 32、小 16、大 16、小 16 ピクセル。
- 手元 Linux x64 で `tools/host && tests/install-badge && tests/install-shortcuts`。2 種の自作 PE 画像をそれぞれ x64 と ARM64 の読取側に渡し、[42 値](../tests/iconextract/windows.txt)、[出力配列の 4 組](../tests/iconslots/windows.txt)、94 値を Windows 比較と同じファイルで照合した。4 通りとも一致。ICO 既存試験を維持。16 中 13 枠を占有後、4 枠の要求は 8 で失敗し、未変更の出力と残り 3 枠の再利用を確認した。
- キャッシュの変更時、ページをまたぐ 4 バイトの読み出し試験と RDP 最初のメモ帳描画が失敗した。コピー後に読み取り位置も進めるよう修正し、[境界試験](../tests/peinventory.c)、RDP 保存・再起動、1 組と 2 組の計測検査を再実行して成功。Windows Server での [空の装置集合の比較](../tests/keynone/runtime.txt) も 4 件一致。対象の日本語 Windows 11 実機では未検証。

### 保存したサービスと操作側の 2 プロセス

2026-12-31、手元 Linux x86_64、`tools/host && tools/unit && tests/install-service-client --measure` の自作プログラム。[再現例](service-client.md)。下表は初回の最適化ビルドでの経過時間 ms とピーク RSS KiB。各欄は導入、1 回目の起動、2 回目の起動の順。起動の計測には稼働確認から停止・終了までを含む。

| サービス | 操作側 | 経過 ms | ピーク RSS KiB | 2 回の稼働照会 / 終了後の照会 |
|---|---|---|---|---|
| x64 | ARM64 | 139.6 / 66.8 / 42.3 | 15836 / 11428 / 11892 | 4 / 1 |
| ARM64 | x64 | 156.7 / 40.4 / 42.4 | 13500 / 12652 / 12292 | 4 / 1 |

- 媒体を外してから、2 本の実行ファイルのハッシュ、2 個のショートカットのリンク先と引数を両方の CPU 用 PE で照合した。各パッケージで別セッション、異なる GUID、実行ファイルの交換・重複・不一致など 13 通りを拒否した。いずれも標準出力は空でディスクの SHA-256 は不変。
- [受け渡し単体試験](../tests/volumeimage.c) では起動前の確認後に読み出すデータが変化していれば渡さず、同じ内容に戻して再試行すると 1 回だけ渡した。従来のサービス、導入時起動と取り消し、アプリ、DLL、リンクの回帰試験を通した。ARM64 向けの Linux ランタイムもクロスビルドと監査済み。物理機、Windows 11 日本語版の照合、第三者製品の導入と実運用は未検証。

### サービスの応答を確認する日本語画面

2026-12-31。手元 Linux x86_64 で `tools/host && tools/unit && tests/install-service-panel`。サービス x64 と画面 ARM64、サービス ARM64 と画面 x64 の両方で [画像 8 種](../tests/msipanel/frames.sha256) が一致した。初回に 2 回応答、詳細の表示、切断と復帰、再起動後にカウンター 0 と再度の応答、終了後の停止状態 1 を確認した。中継は手元の seat と試験用のビューアーを使用した。Windows の実機や広域回線には接続していない。

- 当初の失敗は F5 からの `WaitForSingleObject`。自作の [最小試験](../tests/wndwait/client.c) でも両 CPU で同じゲート位置で終了 255 となった。同一 PE で修正後は同期メッセージとキュー経由の両方で成功。タイムアウト 258、無効なハンドルのエラー 6、別スレッドからの通知、待機した要素 1、呼出元スレッドへの復帰を検査した。
- `tests/install-service-client` の拒否試験を 15 通りに拡張した。標準出力に文字を書こうとするサービスを画面モードで起動すると、出力前に仲介側が停止した。前項の 13 通りは初版の件数。MSI DLL のスレッド試験、複数待機、タイマー、従来のメモ帳の画面試験も成功。Linux ARM64 用ランタイムはクロスビルドと監査済み。

### 登録済みのサービスと照会側を同時に起動した計測

[932b503f の記録 18 件](service-client-932b503f.tsv) を `tests/badge-records --service-client` で検算する。再測定は `tests/install-service-client --measure`。[x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52897351143/job/163763566697) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52897351143/job/163763566690) の Linux CI および手元の gVisor でサービス x64＋照会 ARM64 とその逆を各 1 回導入した。媒体を外してから各 2 回起動。下表の 4 回は起動、状態 4 の照会、停止、終了まで。画面表示までの時間や常駐量ではない。経過時間は ms、ピークは試験用計測器が返した KiB。ベアメタル 2 台は未検証。

| Linux 環境 | 導入 2 回 | 起動から終了まで 4 回 | 後者の最高ピーク |
|---|---:|---:|---:|
| 手元 gVisor x64 | 139.611–156.749 | 40.351–66.804 | 12652 |
| Actions x64 | 3.746–4.200 | 1.445–1.513 | 1868 |
| Actions ARM64 | 9.271–9.354 | 2.469–2.635 | 1752 |

### 単一グループ PE の 3・4 枠と ID 指定

[Windows Server 2025 での 1 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52896503787/job/163760830888) と [2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52897351143/job/163763566344) の自作試験 8 組 72 値が一致した。Linux x64 手元の最適化ビルドで `tests/install-badge`、`tests/install-shortcuts`、`tests/native-entrypoints --icons`、`tests/install-service-panel` が完走。Linux ARM64 のローカル結果はクロスビルドのみ。

### RDP からのサービス応答確認

2026-12-31。手元の Linux x64（gVisor）で `tests/rdp/launch.cjs --src` の `panel`、`panelarm`、既存の `notebook` を実行した。自作 RDP クライアントを同じ環境の専用ソケットへ接続。サービスと操作側の両方向とも、初回の MSI 導入、F5 による初回応答、再接続、詳細表示、2 回目の応答と停止を確認した。再起動後は開始画面、F2、Enter で 1 回目の応答を確認した。2 回の終了後に読み取り専用の照会で停止状態 1 を確認し、保存領域のハッシュとコンピューター名が同一だった。日本語メモの保存と再読込も通過。物理機、Windows の標準クライアント、外部ネットワークの遅延、顧客間の隔離はこの試験の対象外。

### RDP のサービス応答試験

2026-12-31。手元の Linux x64（gVisor）で `panel` と `panelarm` 各 1 および 2 画面同時の応答を確認。予備操作を除く 192 回の F5 で各回の数字とその他の画素、再接続時の画面、終了後の停止状態を照合した。`notebook` の保存試験も再実行した。比較条件は [計測手順](service-client.md#応答までの時間を測る) に記す。検査用スクリプトの開発中の計測値は確定したコミットの記録から除外した。

### Linux x64 と ARM64 の CI および RDP 配布物

- [82f29e8c の x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52899120805/job/163769318512) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52899120805/job/163769318747) で、サービス画面と反対の ISA のサービスを起動。両方向で詳細表示、応答、切断・再起動と停止を確認。[Windows Server 2025 x64 の自作 PE](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52899120805/job/163769318144) のウィンドウ内の待機結果は `8,25`、終了コード 0。
- 手元で [4e1733c5](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/4e1733c56dd887383d97ed9f4d3b5ec29692f0b1) の `tests/rdp-package` を実行。両 Linux アーカイブの MSI は各 6 本で全バイトが元の媒体と一致した。展開した Linux x64 の 16 種を操作した。集計表示が旧版のままだったため、以後は検査対象の配列から件数を求める。手元の ARM64 アーカイブは形式と内容の検査のみ。

### 2 セッションの新規導入と再開

2026-12-31。手元 Linux x64 で `tests/pod-paper`、`--panel`、`--notebook` の各構成をローカルの Web 試験クライアントと `--rdp` の両方で確認した。各回 2 つのスコープで MSI を導入し、媒体を外して同時操作、再接続、再起動、スコープの取り違え時の拒否を確認。サービスでは異なる回数の応答、終了後の停止、画像付きメモ帳では独立したクリップボード、2 種の日本語文書の保存と再読込を確認。`tests/msiiconapp/pod.sha256` に 10 枚分のハッシュを記録した。Kubernetes 実機および他社製アプリの実行は含めない。

### 配布版の追加照合

- [4e1733c5 の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52900749571/job/163774670891) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52900749571/job/163774670806) で、配布物のサービス画面の新規起動、操作、再開が両方のサービス形式で通った。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52900749571/job/163774670829) の接続用スクリプトとアイコン配列の比較も通過。
- 手元で `97f4cb0a05b9e2eab5b51d0521d1d1fe640e6d5a` から `tools/oci` で両 ISA 用の静的 ELF を含む 2 種の OCI を作成した。通常の index.json SHA-256 は `cdb279a451b4fa82c1e79e48fcca4a58df7a65124562eb6eafb0819484f04f07`、試験用は `6a15853d4f0ec2293f6226a6ff24f15f051bb9c1eba2f7df88306f2e0eede573`。両方から取り出した Linux x64 版のランタイムと中継はバイト単位で一致。これを使って `tests/pod-matrix` の PE 各 88 件、`tests/prepare-media`、`tests/pod-paper` 3 種と `--panel --rdp`・`--notebook --rdp`、デプロイ文書の設定生成を確認した。実クラスタの結果と区別する。

### RGB24 の出力照合と単体計測

- Linux x64 で `tools/unit` の `rgbruns`、`restore`、`web` 相当の対象別実行を確認。[試験](../tests/rgbruns.c) は画素単位の参照処理で期待する記録列を別に作り、長さと全バイトを比較する。該当する圧縮結果がないときは両方が非圧縮を選ぶことも確認する。16 種のアラインメント、RGB の各バイト、16384 画素の記録境界、未マップ領域直前の終端を検査する。ARM64 の手元の結果はクロスビルドと ELF 検査のみ。
- 再測定は `tools/unit && tests/encoder-profile`。同じ実行ファイルの中で、旧処理相当と更新後の処理の測定順を入れ替えながら 8 枚ずつを 7 回計り、8 枚の経過時間の中央値を ns で出す。1024×384 と 1024×720 で単色、無変更、16×16 の部分変更、連続した異色、前フレームとの比較を伴う異色、タイル、疑似乱数、緑成分共通、短い繰り返しを含む画像の 9 種。`body_bytes` はヘッダーを除く転送量。測定範囲はレコード列の選択と符号化であり、非圧縮選択後のコピー、ゲスト計算、ネットワークや表示は含めない。負荷で値が変わるので時間を合否の閾値にはしない。

### 97f4cb0a の 2 種のサービスの応答

[手元のコンソール 176 件](console-97f4cb0a-local.tsv) と、以下の RDP 試験を分けた。CI は [x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52902122408/job/163779141848) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52902122408/job/163779141751) の Linux ゲスト環境。表は画面ごとに F5 を 32 回送り、すべての画素を照合するまでの 95 パーセンタイル（ms）。1 セッションは 32 試行、同時 2 セッションは 64 試行。単一回の測定であり物理ホスト間の優劣を示さない。

| ホスト | x64 サービス 1 | 同 2 | ARM64 サービス 1 | 同 2 |
|---|---:|---:|---:|---:|
| 手元 gVisor x64 | 20.708 | 18.691 | 16.208 | 46.390 |
| Actions x64 | 2.459 | 3.016 | 2.154 | 2.627 |
| Actions ARM64 | 1.788 | 2.060 | 1.973 | 2.076 |

[計測手順](service-client.md#応答までの時間を測る)。起動、接続時の待機、操作、切断時の待機、再接続に分け、CPU と RSS は取得できた値だけを記録した。x64 サービスの [手元](panel-97f4cb0a-local.tsv)・[CI](panel-97f4cb0a-ci.tsv)、ARM64 サービスの [手元](panelarm-97f4cb0a-local.tsv)・[CI](panelarm-97f4cb0a-ci.tsv) を `tests/rdp-records` で照合する。この時点では画面転送の比較処理の変更は入っていない。

### 仮想デバイスインターフェイス

手元 Linux x64 で `tests/pnp-devices --measure` の 5 種、計 20 組を検査。新しい [ifacekeys](../tests/ifacekeys/client.c) は、同じ形式と別形式のアプリと SYS の 4 組で 2 種のキーと値、領域不足、セットの寿命、異なるクラス、取り違えたセット、無効なフラグを確認した。ドライバーのない状態も別に検査する。参照 Windows に渡す [ifacenone](../tests/ifacenone/client.c) は空の情報セットと自作の未登録名の照会だけを行う。`runtime.txt` は独自実装の初期結果で、参照機の実測結果は別に扱う。実機への入出力、ドライバーのホストへの登録や配布は行っていない。

### SYS 内の一覧と属性

手元 Linux x64 で `tests/pnp-devices --measure`、`tests/devices`、`tests/driver-service` が通過。最適化前のホストビルドでも一覧と属性を検査した。[自作 SYS](../tests/ifacedriver/props.c) と `ifacekeys` の 4 組で、開始前は有効な名前がなく非アクティブを含めると 1 個、取り外し直前は有効な名前が 1 個だった。有効属性は 0 から 255 に変わり、初回取得した空の一覧は有効化後も空。未登録クラス、必要サイズ、同時に保持した別の領域、列挙した名前での再照会と解放も確認した。SYS の実行は専用インタープリター内のみ。

別の比較として `5947f18d` の [Actions 52894802468](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52894802468) で [keynone](../tests/keynone/client.c) を実行した。Windows Server 2025 x64 のジョブ `163755276586` と Windows 11 ARM64 の `163755276184` で、空の情報セットに対するノード属性の 4 回の照会はいずれも `87,1,1` だった。エラー 87 かつサイズと種類の初期値が維持され、両 PE と独自実装で一致した。以降は参照試験もこの値を照合する。日本語版の対象ビルドは未検証。

### タグ付き領域を使う仮想 SYS

手元 Linux x64 の `tests/pnp-devices --measure` は 28 組の並行試験と従来の 20 組の個別計測が完了。新しい [pooldriver](../tests/pooldriver/props.c) は並行試験側の 4 組。8 枠の同時確保、満杯時の失敗、解放と再確保、境界整列、タグありとなしの解放、開始と取り外しの両時点での内容、アンロード時の最後の解放を確認した。4 GiB を超える指定も小さな値に丸めずに拒否した。`tests/devices`、`tests/driver-service` も通過。実機のカーネル、ページングや割り込みは試験に含めない。

### デバイス属性の変更と再読込

手元 Linux x64。`tools/host && tools/unit && tests/pnp-devices --measure` を使用する。前回の内訳を訂正し、通常の SYS と属性照会用 SYS を別々に数えた。既存の 28 組に加え、[ifacelive](../tests/ifacelive/client.c) と [livedriver](../tests/livedriver/props.c) を 2 セッションずつ 4 組、計 8 セッションで並行実行した。各セッションの標準入力は `P001` から `P008` のいずれか。初回の数値 17、入力値、削除、ビット反転した値の再登録、ハンドルを閉じた後まで同じセットから再取得した。両 API で日本語の値を維持し、一覧は 4 件から 3 件、再び 4 件となった。すべて標準出力なし、終了コード 0。プロセスごとの状態を確認した範囲で、ホストの顧客間隔離、切断や再起動をまたぐ永続性は未評価。

`3c9e6022` の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52904450273/job/163786778348) で `ifacenone` が `87,1,1/87,1,1/87,1,1/87,1,1/55,0,1/55,0,1` を返した。空のセットでサイズがゼロのときもエラーは 87 だったので修正した。末尾 2 件はサイズが変化した事実だけを読み取れる。値を確定するため別の [ifacesize](../tests/ifacesize/client.c) で出力引数とバッファへの影響を採取する。仮想バスの実装側で得た `runtime.txt` とは区別する。

### 画面転送用の符号化時間

`3c9e6022` の [手元と両 Linux CI の計測](encoder-3c9e6022.tsv) は `tests/encoder-records` で検算できる。`tests/encoder-profile` の 9 入力、2 解像度の各 18 組で、旧処理の時間を新処理の時間で割ると、手元 x64 は 1.185〜13.273、[CI x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52904450273/job/163786778296) は 1.146〜6.547、[CI ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52904450273/job/163786777953) は 1.011〜8.421 だった。各行は 8 フレームの処理を 7 回測った中央値。出力バイト列の照合は各実行ファイルの中で行い、集計時には実行ファイルのハッシュと同じ設定での符号化後のサイズを照合した。実ネットワーク経由の遅延やデスクトップ全体の速度はこの計測から算出できない。

### 仮想デバイスの操作画面

2026-12-31。手元 Linux x64 で `tools/host && tools/unit && tests/device-meter`。自作 [devmeter](../tests/devmeter/SHA256SUMS) と [livedriver](../tests/livedriver/SHA256SUMS) を専用ワーカーに分離し、既存のループバックの画面接続を使用した。[16 枚の照合値](../tests/devmeter/frames.sha256) と終了状態を検査した。

| 試験 | x64 アプリ・ARM64 SYS | ARM64 アプリ・x64 SYS |
|---|---|---|
| 起動 | 現在値 17、未保存 | 現在値 17、未保存 |
| 操作 | 右キーで 18、ボタンで 17 | 同左 |
| 保存と再読込 | 18 を保存して F3 で復元 | 同左 |
| 切断と再接続 | 現在値と保存値は 18 | 同左 |
| 再起動 | 現在値 17、保存値 18、復元後 18 | 同左 |
| 同時利用と顧客間の隔離 | 画面試験では未検証 | 画面試験では未検証 |

未保存時と保存後の読み取りを分けた。既存のサービス操作画面、ドライバーサービス、仮想 I/O と PnP の回帰試験も通過した。この結果はローカルの表示試験。Kubernetes、外部回線、実デバイスは未検証。

別の測定として `e9a14871` の [仮想装置のコンソール 60 件](devices-e9a14871.tsv) を収録した。[CI x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52905419444/job/163789932049)、[CI ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52905419444/job/163789931663)、手元 x64 の各 20 件でアプリと SYS のハッシュを `tests/device-records` で照合する。両者ともインタープリターを使い、標準出力は空、終了値は 0。起動から終了までの経過時間、wait4 の CPU 時間と最大 RSS を収録し、取得できない値は空欄にした。このコミットに操作画面は含まない。

### インターフェイスが存在しない場合の出力引数

`d36505db` の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52906975170/job/163795014487) で `ifacesize` が 6 回とも `55,0,56,1` を返した。照会する名前は自作の未登録名のみ。キー列挙と値の取得で、初期値が 37、1、0 の各場合にサイズは 0、型は初期値 56、バッファは初期値のまま。判定値だけの `ifacenone` とも整合した。未登録時の処理を修正し、手元の Linux x64 で 2 種類とも x64 版・ARM64 版の出力がこの記録と一致した。参照 ARM64、対象の日本語版ではこの時点で未検証。

### 仮想デバイスの RDP 操作

手元 Linux x64 で `tests/rdp/launch.cjs` の `meter` と `meterarm` を使用した。自作クライアントからローカルの RDP 接続で 17 から 18 への操作、保存、切断と再接続、17 への変更、復元、再照会を確認した。起動プロセスを終了してから同じボリュームを再利用し、初期値 17 と保存した 18 の表示、復元操作を照合した。Linux のローカル接続の結果であり、Windows 実クライアントや外部回線での操作は未検証。

### 仮想装置を使う 4 画面の動作

手元 Linux x64 で [1、2、4 画面の測定手順](rdp.md#仮想デバイスの応答時間と同時起動) を実行した。`meter` と `meterarm` の各構成で 3 条件、合計 224 回ずつ操作した。各測定は同じ画面の再接続を確認し、終了時に 18〜21 の異なる保存値を独立に検算した。同名ファイルが別々に保持されることを試した範囲で、実運用の顧客隔離は未検証。起動と再接続はグループ全体の経過時間で、操作の分位点とは別に扱う。

### 2 台の仮想デバイスを保存して再起動

2026-12-31、手元の Linux x64。`tests/pod-meter`、`tests/pod-meter --rdp` と [YAML 生成手順](deploy.md#仮想デバイスの保存と再開) を実行。両試験は固定のアプリと SYS を使い、同一の ConfigMap 名 `inchiki-meter-8e5e39f445357aaa15cc7ee3` を検査した。再開時はゲスト両方の命令セットを交換した。

| 項目 | 手元での結果 |
| --- | --- |
| 起動・操作 | 2 画面とも ARM64 アプリと x64 SYS。現在値 17 から 18 と 19 に変更 |
| 保存・再読込 | 切断して再接続。値を 1 減らした後で F3 を押すとそれぞれ 18 と 19 に復元 |
| 再起動 | x64 アプリと ARM64 SYS で現在値 17。前回の保存値を表示し F3 で各値を復元 |
| 同時利用 | 2 組のソケット、RDP の接続と再接続、終了後の 2 ファイルの独立検算に成功 |
| 顧客間の隔離 | 相手のコードを拒否。保存先の交換も拒否しファイルのハッシュ不変。実際の Pod、CNI、CSI と実機ドライバーは未検証 |

`b1c98bf2` の [Windows Server の検査](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52908728797/job/163800759906) は管理スクリプトに 2 画面を追加した後、変更前の照合値を検出して停止した。変更箇所を確認して `tests/rdp-windows.ps1` を更新し、`tests/rdp-check` に同じ照合の事前検査を追加した。Windows 側での再試験とは分けて扱う。

### 同一 PE の再照合と仮想デバイスの 1・2・4 画面

2026-12-31。次の記録では GitHub Actions の仮想マシン、手元の Linux x64、物理ホストの実証を区別する。物理ホストと指定の Windows 11 日本語版は未検証。

[97f4cb0a の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52902122408) は [Linux の 352 件](console-97f4cb0a-linux.tsv) と [Windows の 104 件](console-97f4cb0a-windows.tsv) を保存した。`tools/compare` で同一バイナリ・入力の比較対象 208 組の標準出力と終了値が一致した。各行のメモリは Linux の最大 RSS と Windows の最大ワーキングセットを個別に記録。時間の中央値は `tools/console-summary "$(git rev-parse 97f4cb0a)" docs/console-97f4cb0a-{linux,windows}.tsv` で再計算できる。

| CI ホスト | Windows PE | 件数 | 方式 | 時間中央値 ms | 最大 RSS KiB |
| --- | --- | ---: | --- | ---: | ---: |
| Linux x64 | x64 | 88 | インタープリター | 0.855 | 1544 |
| Linux x64 | ARM64 | 88 | インタープリター | 0.846 | 1544 |
| Linux ARM64 | x64 | 88 | インタープリター | 0.772 | 1552 |
| Linux ARM64 | ARM64 | 88 | インタープリター | 0.782 | 1404 |
| Server 2025 x64 en-US 26100.34034 | x64 | 52 | Windows | 3.534 | |
| Windows 11 ARM64 en-US 26200.10251 | ARM64 | 52 | Windows | 4.766 | |

[919e12fe の Linux 2 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52909210931) と手元で [計測手順](rdp.md#仮想デバイスの応答時間と同時起動) を実行。`meter` は ARM64 アプリ・x64 SYS、`meterarm` は逆。各画面 32 操作。列の時間はローカル RDP クライアントで画像を復号して照合するまで。CPU は操作区間の全プロセス合計、RSS は区間末の合計で共有ページを重複して含む。起動・再接続は同時実行グループ全体の経過時間。接続中の待機と切断の実測値も TSV に記録した。外部の通信遅延と PSS は未測定。

| 記録 | Linux | 画面数 | 起動 ms | 操作 p95 ms | CPU ms | RSS KiB | 再接続 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [meter ci](meter-919e12fe-ci.tsv) | x86_64 | 1 | 284.5 | 3.04 | 50 | 95992 | 34.2 |
| [meter ci](meter-919e12fe-ci.tsv) | x86_64 | 2 | 326.1 | 3.49 | 120 | 190176 | 45.2 |
| [meter ci](meter-919e12fe-ci.tsv) | x86_64 | 4 | 501.1 | 5.07 | 260 | 381472 | 80.9 |
| [meter ci](meter-919e12fe-ci.tsv) | aarch64 | 1 | 311.9 | 3.69 | 70 | 89360 | 37.6 |
| [meter ci](meter-919e12fe-ci.tsv) | aarch64 | 2 | 354.2 | 2.93 | 120 | 184188 | 45.9 |
| [meter ci](meter-919e12fe-ci.tsv) | aarch64 | 4 | 415.3 | 4.32 | 260 | 370824 | 75.9 |
| [meter local](meter-919e12fe-local.tsv) | x86_64 | 1 | 2723.3 | 18.46 | 680 | 190620 | 161.1 |
| [meter local](meter-919e12fe-local.tsv) | x86_64 | 2 | 3378.3 | 34.54 | 1140 | 393404 | 243.2 |
| [meter local](meter-919e12fe-local.tsv) | x86_64 | 4 | 6128.3 | 62.94 | 2120 | 800684 | 424.9 |
| [meterarm ci](meterarm-919e12fe-ci.tsv) | x86_64 | 1 | 300.0 | 2.93 | 70 | 96492 | 31.4 |
| [meterarm ci](meterarm-919e12fe-ci.tsv) | x86_64 | 2 | 313.4 | 3.06 | 150 | 192584 | 49.7 |
| [meterarm ci](meterarm-919e12fe-ci.tsv) | x86_64 | 4 | 503.2 | 5.13 | 300 | 386648 | 80.4 |
| [meterarm ci](meterarm-919e12fe-ci.tsv) | aarch64 | 1 | 322.2 | 3.00 | 60 | 91776 | 38.6 |
| [meterarm ci](meterarm-919e12fe-ci.tsv) | aarch64 | 2 | 392.2 | 3.03 | 130 | 184724 | 47.4 |
| [meterarm ci](meterarm-919e12fe-ci.tsv) | aarch64 | 4 | 444.3 | 4.80 | 260 | 363944 | 74.7 |
| [meterarm local](meterarm-919e12fe-local.tsv) | x86_64 | 1 | 2842.9 | 24.76 | 680 | 194464 | 180.8 |
| [meterarm local](meterarm-919e12fe-local.tsv) | x86_64 | 2 | 3533.2 | 53.46 | 1160 | 395236 | 293.1 |
| [meterarm local](meterarm-919e12fe-local.tsv) | x86_64 | 4 | 5711.8 | 70.63 | 1980 | 774028 | 439.3 |

この版の Windows Server ジョブは接続スクリプトの照合値が古く途中で停止した。上のコンソール表は全ジョブが完了した別のコミットに限定している。

[Windows 11 ARM64 の待機試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52899120805/job/163769318659) は `wndwait` の出力が `8,25`。`4e1733c5`、`97f4cb0a` でも同じ。さらに [e9a14871 の ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52905419444/job/163789931989) で `ifacenone` の 6 組を [出力](../tests/ifacenone/runtime.txt) と照合し一致した。仮想デバイスが存在しない場合の検査に限る。

[`e0d717c1` の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52911072551) は自作の `meter.cjs` を読める箇所を登録し忘れて `tools/rdp-audit` が両 CPU とも停止した。参照先と使用箇所 2 本を確認し固定の読取先だけを登録。ソース一覧のハッシュ検査とモジュール検査を個別に再実行した。

### 部分描画の通信量

2026-12-31。手元の Linux x64 で同じ SHA-256 の操作画面 7 枚を使用した。ARM64 の `devmeter` から得た連続する差分 6 回を RGB24、Fast-Path、短い圧縮ヘッダーで送信し、テストクライアントで全画素を検査。TLS と外部通信のヘッダーは含めない。

| RDP の送信処理 | 矩形 | 転送画素 | 圧縮あり B | 圧縮なし B |
| --- | ---: | ---: | ---: | ---: |
| `4315ce1c` の 32 画素境界 | 79 | 46,592 | 24,077 | 141,318 |
| 8 画素境界、左右端が一致する帯を結合 | 29 | 38,624 | 22,666 | 116,494 |

`tools/host && tools/unit && tests/device-meter && tools/rdp-node verify` の後に実行する。試験用 Node.js は管理側で事前に `tools/rdp-node fetch` を行う。下 2 件は各 48 通り。RGB565 と RGB24、圧縮の有無、通常と Fast-Path、短縮ヘッダーの有無で、変化と取り消しと同一画像を照合する。転送バイト数は 1 台の仮想デバイス試験での実測であり、他の画面や外部回線での削減率は未測定。

```bash
for mode in '--meter' '--mode ephemeral' '--mode ephemeral720'; do
    read -ra args <<<"$mode"
    env -i PATH=/usr/bin:/bin build/rdp-node/node --no-global-search-paths --no-addons tests/rdp/regions.cjs "${args[@]}"
done
```

### 仮想デバイスの設定を ISA をまたいで保存

手元の Linux x86_64 隔離環境で `tests/pnp-volume --measure` を実行した。自作アプリと自作 SYS の x64 / ARM64 全 4 組を並行起動し、別々の値 42～45 を書き、再起動して 81～84 に変更し、再度起動して削除した。途中でゲスト形式を入れ替え、文字列、数値、同名のインターフェイス値、既存ファイルとレジストリも照合した。うち 2 セッションはパッケージ枠 4 MiB を併用。別スコープでの利用と、世代番号・検査値を整えた不正レコード 5 種を拒否し、読取のみの実行で保存先の SHA-256 は変化しなかった。

計測は上記と独立に、各組で標準入力 `002a 2a33 33ff 3300 00ff`（各 2 バイトの十六進表記）を順に渡す。作成、変更、照会、削除、削除後の照会の 20 起動で標準出力は空、終了 0。ホスト単体試験では空照会 120 回、保存枠の境界と拒否時の旧値保持を確認した。ARM64 用 ELF は手元ではクロスビルドのみ。顧客間の完全な隔離、実機ドライバー、Windows 上でのドライバー実行は未検証。

### デバイス情報一覧の寿命

手元の Linux x86_64 で `tests/pnp-devices --measure` を使用。自作 [setupedit](../tests/setupedit) と [pad.sys](../tests/pnp) の x64 / ARM64 全 4 組で、A/W の再オープン、ルートと子の選択、削除後の再追加、旧トークンと他の一覧への持ち込み拒否を確認。出力構造体の長さが不正でも一覧に追加された。最後の一覧を破棄した後も既存ハンドルから DeviceIoControl でオープン回数 1 を取得し、標準出力は空、終了値は 0。

[setupopen](../tests/setupopen) は装置がない環境でクラス指定の有無それぞれ 11 項目を出力する。両 ISA で [ローカル期待値](../tests/setupopen/runtime.txt) に一致。Windows の比較対象はこの読み取り試験に限る。自作 SYS と仮想ルートの試験を Windows 実機と一致した件数に含めない。

### 保存した装置プロパティの測定と照合

[2b582fd5 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52915186879) と手元で `tools/host && tools/unit && tests/pnp-volume --measure` を実行した。[全 60 件](nodes-2b582fd5.tsv) の各 2 バイト入力、PE / SYS の SHA-256、実行順、標準出力、終了値、時間とピーク RSS を `tests/node-records` で検査する。アプリ・SYS ともにインタープリターを使い、ホスト間で同一の 4 ファイルを使った。

| Linux 実行環境 | 起動数 | コマンド全体の最小～最大 ms | 最大 RSS KiB |
| --- | ---: | ---: | ---: |
| 手元 x64（gVisor） | 20 | 32.345～145.782 | 13124 |
| Actions x64 | 20 | 1.385～2.751 | 1716 |
| Actions ARM64 | 20 | 1.228～2.477 | 1820 |

各環境でアプリと SYS の 4 組を 5 回ずつ起動した。CPU 時間は µs。起動、読み書き、終了を一緒に測った値であり、個々の DDI の遅延やセッション全体の合計メモリーとは区別する。実機 2 種と日本語版 Windows の実測は未検証。

### 構成マネージャーからデバイスを開く

`tests/pnp-devices --measure` で [cfgids](../tests/cfgids) が列挙した ID を SetupDiOpenDeviceInfoA に渡し、取得したクラスから同じ ID を検索した。続いて返されたインターフェイスのパスで装置を開き、DeviceIoControl の結果を確認した。手元 Linux x64 上で自作 PE と SYS の 4 組とも標準出力は空、終了 0。短いバッファ、複数文字列の終端、存在しない親、未対応のサービス検索も検査した。[cfgempty](../tests/cfgempty) は独自クラスと独自機種名の 12 ケースを対象にした参照用。実機名、装置の ID、他社ドライバーは試験に使わない。

### コンソールと Windows の照合（d36505db）

[比較ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52906975170) の [Linux 352 件](console-d36505db-linux.tsv) と [Windows 104 件](console-d36505db-windows.tsv) を `tools/compare` に渡した。同一 PE・同一入力の全 208 組で標準出力と終了値が一致した。Windows 側の補助環境は x64 が Server 2025、ARM64 が Windows 11 25H2。日本語版 26H2 との照合は未検証。別試験の `ifacesize` は [ARM64 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52906975170/job/163795014678) も全 6 件で [記録](../tests/ifacesize/runtime.txt) に一致した。

| Actions ホスト | PE | 実行数 | 実行時間中央値 ms | 最大 RSS KiB |
| --- | --- | ---: | ---: | ---: |
| Linux x64 | x64 | 88 | 0.839 | 1488 |
| Linux x64 | ARM64 | 88 | 0.826 | 1464 |
| Linux ARM64 | x64 | 88 | 1.208 | 1624 |
| Linux ARM64 | ARM64 | 88 | 1.191 | 1596 |

全行がインタープリター。物理機での 4 セルは未検証。集計は `tools/console-summary "$(git rev-parse d36505db)" docs/console-d36505db-{linux,windows}.tsv` で再実行する。

### デバイスの管理番号の登録と取り消し

手元の Linux x64 で `tests/device-inventory` が [自作アプリの 26 画面](../tests/inventory/frames.sha256) を照合した。アプリを x64 → ARM64 と ARM64 → x64 の順に交代し、仮想ルートへの入力拒否、装置選択、数字キー、マウス、切断・再接続、管理番号 42 の保存と再読込、未確定の削除の取り消し、削除と再起動を確認。画面と別に [照会用 PE](../tests/nodefields) で番号と日本語タイトルを検査し、読取前後のファイルも一致した。

RDP の inventory と inventoryarm は各 4 起動。初回の保存、削除の取り消し、削除の確定、次回起動時の未登録表示を `tests/rdp/launch.cjs` で照合した。保存領域の Node42 / NodeEmpty はホスト側で読み取った。同じ伝送経路で meter と meterarm の復元も再検査した。実際の Windows クライアントからの操作や物理デバイスは未検証。

[ddf355c2 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52916365131) は Linux x64・ARM64 の setupedit と、[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52916365131/job/163825726617) の setupopen で正常終了。空の一覧を扱う後者は [22 項目](../tests/setupopen/runtime.txt) がすべて一致した。

### 管理画面を同時に開いた場合

手元の Linux x64 で `tests/pod-inventory` と `tests/pod-inventory --rdp` が成功した。2 セッションで保存した 42 と 43 が ISA 入れ替え後にもそれぞれ復元された。別スコープの保存領域と別セッションの接続コードは拒否された。従来の pnp-volume、pod-meter（通常と RDP）、pod-paper --panel、pod-appdesk、pod-daybook も通過。いずれもローカル試験であり、実クラスタでの隔離は未検証。

`tools/rdp-profile` の inventory と inventoryarm で、同時数 1・2・4、各 32 操作の計 448 操作を照合した。[追加の画面ハッシュ](../tests/inventory/steps.sha256) は各 ISA で管理番号 42 から 45 の入力、保存、加算、復元、削除確認の 5 場面を独立に採取したもの。

[28d1f010 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52917540082/job/163829580734) は [cfgempty](../tests/cfgempty/runtime.txt) の 12 組が一致した。参照試験でこの一致を必須にする。日本語版 Windows 11 実機との比較は未検証。

### 丸め命令とメモリの境界

2026-12-31。手元の Linux x64 で [x64 と ARM64 の PE](../tests/laneround/SHA256SUMS) を実行した。修正前の x64 は `0x140001157` の ROUNDPS で停止、ARM64 は 2,944 バイトを返した。修正後は `tests/pixels` で両方の PE が固定 1 入力とビルド後の乱数 16 入力について全 2,944 バイトで期待値と一致した。`pixelmix`、`lanes`、`lanewidth`、`lanemove` の回帰試験も通過。両ホストの ELF をビルドした。ARM64 ホストのローカル実行と日本語版 Windows 11 実機は未検証。

`tests/packed.c` は 4 命令 × MXCSR 4 方向 × 即値 256 通りの組合せを検査した。別に負のゼロ、SNaN、例外抑制、既存フラグの保持、RIP 相対、末尾までの読み出し、領域外エラーで状態を更新しないこと、未整列パックの拒否を確認した。`floatops` と `ieee` も通過した。

再現には `source tools/workspace-env` の後で `tools/host && tools/unit && tests/pixels --measure` を使う。固定入力の各行にコミット、ホスト、試験名、ゲスト、PE・入力・標準出力の SHA-256、終了コード、経過 ns、最大 RSS KiB、CPU µs を記録する。CLI 全体を計測し、取得できない最大 RSS は空欄。ゲストを生成する場合だけ、空の出力先に `tools/lanes-probe laneround` で各 ISA の PE を 1 回ずつ生成して検査する。

### デバイス列挙とコンソールの照合

[28d1f010 の 84 行](devices-28d1f010.tsv) を `tests/device-records` で検証した。手元の Linux x64 と [Linux x64・ARM64 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52917540082) の各環境で、7 種の自作アプリをアプリと SYS の全 4 組で実行。空の stdout、終了コード 0、ビルド済みの同一 PE と SYS のハッシュを確認した。

[ec498265](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52912298867) で [Linux 352 件](console-ec498265-linux.tsv) と [Windows 104 件](console-ec498265-windows.tsv) を照合し、共通入力の 208 組が一致した。Linux はインタープリターで各セル 88 件。括弧内は最大 RSS KiB、時間は CLI 実行の中央値。

| CI ホスト | Windows x64 PE | Windows ARM64 PE |
| --- | ---: | ---: |
| Linux x64 | 0.731 ms (1488) | 0.724 ms (1464) |
| Linux ARM64 | 1.306 ms (1560) | 1.294 ms (1532) |

Windows は Server 2025 x64 と Windows 11 Enterprise ARM64 の補助比較。ベアメタル 4 セルと指定の日本語版の比較は未検証。再集計は `tools/console-summary "$(git rev-parse ec498265)" docs/console-ec498265-{linux,windows}.tsv`。

### 2 種類の管理画面を 4 セッションずつ実行

[ded7a159 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52920352789) で、各アプリの SYS はアプリと反対の ISA。各行で 4 セッション × 32 操作を測定。起動と再接続は全画面が揃うまで、操作は入力ごとに画面の全画素が一致するまでの所要時間。すべて同一ホスト内の接続。

| Linux CI | アプリ | 起動 ms | 操作 p50 / p95 ms | 操作中の RSS 合計 KiB | 再接続 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| x64 | ARM64 | 537.55 | 3.63 / 6.12 | 382072 | 86.97 |
| ARM64 | ARM64 | 448.48 | 3.15 / 4.29 | 366128 | 76.69 |
| x64 | x64 | 522.91 | 3.57 / 5.05 | 379812 | 82.49 |
| ARM64 | x64 | 462.95 | 3.26 / 4.58 | 368768 | 81.92 |

両 CI とも 4 セッションの接続中と切断中の約 500 ms の待機で CPU カウンターの増分は 0 tick。分解能は 10 ms。RSS にはプロセス間の共有分が重複する。1・2・4 セッションそれぞれの時間、CPU、メモリと転送量の記録は [ARM64 アプリの CI](inventory-ded7a159-ci.tsv)・[手元の x64](inventory-ded7a159-local.tsv)、[x64 アプリの CI](inventoryarm-ded7a159-ci.tsv)・[手元の x64](inventoryarm-ded7a159-local.tsv) の計 90 行。PSS は未取得。

### レーンの選択と 4 バイト単位の比較

手元の Linux x64 で `tests/laneselect` の [PE](../tests/laneselect/SHA256SUMS) を実行した。修正前の AMD64 は `0x14000113c` の MOVNTDQA で停止した。修正後、両 ISA とも `tests/pixels` の固定入力と未知の 16 入力を通過した。各入力は 256 バイト、出力は 2,944 バイト。固定出力の照合には [独立した計算](../tests/laneselect/expected.awk) を使用した。

`tests/packed.c` で選択の即値 768 組、3 本のレジスターの組み合わせ 81 組、差の和の即値と同一レジスター使用の 512 組を検査した。絶対差の和 1020、末尾での整列読み取り、要素を選択しない場合の読み取り失敗、未整列メモリとレジスター指定の MOVNTDQA の拒否も通過した。ARM64 は UABDL と UABAL2 を連続して検査した。

### 横方向の演算と内積

手元の Linux x64 で [lanemath](../tests/lanemath/SHA256SUMS) の x64 版が修正前に `0x14000113c` の LDDQU で停止した。修正後は ARM64 版とともに、固定 1 組とランダム 16 組について [整数で求めた期待値](../tests/lanemath/expected.awk) と各 2,944 バイトが一致した。`tests/pixels --measure` で再現できる。

[命令単体の試験](../tests/lanemath/unit.h) は DPPS と DPPD の即値 512 組を検査し、演算順、積和の分離、無効にした入力の SNaN、出力がない場合の例外状態、符号付きゼロ、同一レジスター内の複製、メモリ末尾の 8 バイトの複製と領域外エラーを確認した。LDDQU のレジスター入力も拒否した。非マスク例外と VEX は引き続き未対応。

### CRC32 と CRC32C

手元の Linux x64 で両 CPU の [自作 PE](../tests/lanecrc/SHA256SUMS) を実行した。修正前は AMD64 の `0x140001148` と ARM64 の `0x140001140` で停止した。修正後は `tests/pixels --measure` の対象と同じ固定入力と乱数 16 入力を検査し、各組 736 個の途中結果が [別実装](../tests/lanecrc/expected.awk) と一致した。ホスト用 ELF は両 ISA をビルドした。

`tests/cpu-features`、`tests/shared-features`、単体試験 packed・bits・cpu・floatops・ieee が通過した。ARM64 の 64 機能フラグは `00000004ab8c1000`、AMD64 は `0000000100805744`。`123456789` を反転前の値で両多項式について照合。AH と SPL、2 種類の接頭辞順、REX、RIP 相対、入力幅ごとの境界、失敗後のフラグ、ゼロレジスター、予約済み符号化の拒否を確認した。

### 固定入力の記録と Windows 参照試験

[f0281640 の 30 行](vectors-f0281640.tsv) には手元と [両 Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52922295739) の試験環境、PE・入力・出力の SHA-256、終了コード、経過時間、最大 RSS と CPU 時間を記録した。各環境で同じ 5 組の両 PE を実行した。保存値は `tests/vector-records` で PE と各試験の `vectors.txt` に対して再検査できる。実行方式は全件インタープリター。固定入力 1 回ずつの値であり性能の分布は示さない。

| Linux 環境 | 丸め x64 PE の時間 / RSS | 丸め ARM64 PE の時間 / RSS |
| --- | ---: | ---: |
| 手元 x64 | 19.366 ms / 9148 KiB | 21.396 ms / 9768 KiB |
| CI x64 | 0.726 ms / 1472 KiB | 0.733 ms / 1432 KiB |
| CI ARM64 | 1.341 ms / 1452 KiB | 1.261 ms / 1404 KiB |

Windows Server 2025 x64 の参照試験で [丸め](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52922295739/job/163845056608) と [選択・差の和](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52923323263/job/163848400080) はそれぞれ固定出力 2,944 バイトと終了コード 0 が一致した。ベアメタル 4 セルと日本語版 Windows 11 との一致は未検証。

### 検索位置とマスクの突合

手元の Linux x64 で、修正前の [AMD64 PE](../tests/lanestring/SHA256SUMS) が `0x140001151` の PCMPGTQ で停止した。ARM64 版は Windows 用の独立した自作 C 実装。修正後は両版が固定 1 組・追加の乱数 16 組で `tests/lanestring/expected.awk` の全 2,944 バイトと一致した。11 種類の検索について位置、マスク、両命令のフラグまで照合した。UTF-16LE の「日本語」も含む。

`tools/unit` の packed で、手元の x64 CPU で使用できる SSE4.2 とインタープリターを直接比較した。文字列比較の 4 命令 × 即値 256 通り × 入力 64 組の 65,536 件で出力とフラグが一致した。固定の比較命令列を持つ Linux 側の試験補助コードは x64 でのみビルドし、CPUID で利用不可ならその旨を記録する。Windows PE の実行には使わない。別に REX.W の長さ、RCX の上位ビット、同じ XMM0 への書き戻し、境界にまたがる部分一致、論理長 0 での領域外読み取りを検査した。

[ff206994 の 36 行](vectors-ff206994.tsv) も `tests/vector-records` に追加した。[両 Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52923323263) と手元の x64 で 6 組の各版についてハッシュと終了コードを確認した。ベアメタル 4 セルは未検証。

### 内積と CRC の記録

[内積など 42 行](vectors-d2f11cbf.tsv) と [CRC までの 48 行](vectors-cc234cf0.tsv) を `tests/vector-records` で検査した。手元の x64 Linux と両 Linux CI の記録に同一 PE・入力・出力のハッシュと計測値を含めた。[Server 2025 x64 の内積](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52924126090/job/163851029464) と [同 CRC](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52925144195/job/163854366524) は各 2,944 バイトが一致し、終了値は 0。

### 自プロセスと子のセッション

`tools/host x86_64 && tests/terminal-services`。手元の Linux x64 で [wtsself](../tests/wtsself/SHA256SUMS) の x64 と ARM64 の両方が PEB・PID 照会・現在指定と明示指定の WTS A/W に同じ番号を得た。4 回とも 4 バイト。[wtsnames](../tests/wtsnames/SHA256SUMS) は仮想利用者名・端末名の照合、528 回の確保と解放、別セッション・他種ヒープの拒否に成功した。[wtschild](../tests/wtschild/SHA256SUMS) は親子それぞれ x64 と ARM64 の 4 組で、作成前の拒否、サスペンド中の照会、子から親への拒否、終了値 73 と終了後の照会失敗を確認した。この 4 組は単一ホスト上の親子の組。物理 ARM64 ホストの実測を含まない。

`tools/abi-probe wtsself wtsnames wtschild` がクリーンな作業領域での再生成手順。Windows 参照試験では wtsself のみを実行し、番号の実値や名前を出力しない。顧客間隔離、実ネットワーク・端末のセッション管理、対象の日本語版実機での一致は未検証。

### 日本語画面のセッション通知

手元の Linux x64 で `tools/host x86_64 && timeout 20 tests/session-change`。自作の [x64 と ARM64 の PE](../tests/wtswatch/SHA256SUMS) を同じデスクトップに起動した。直接のパイプ試験は未接続、接続、切断、再接続、切断、再接続の [6 画面](../tests/wtswatch/frames.sha256) を各 10 回照合した。x64 側では 3 件目に登録を解除し、ARM64 側だけが残りの 2 件を受け取った。ともに終了値 0。登録解除・通知数はゲスト自身が検査する。

事前に `tools/rdp-node fetch` で検証済み Node を準備して `timeout 40 tests/rdp-session`。ローカルの専用ソケット上の RDP 接続を 3 回行い、各回の 24 ビット画像を再構成した。接続中の 1、3、5 件目は直接実行と全 1,179,664 バイトの SHA-256 が一致した。切断中の 2、4 件目は直接試験だけで照合した。操作・保存と再読込・再起動・別顧客との隔離はこの通知試験の判定に含めない。`tools/abi-probe wtswatch` で再生成できる。

### 続報

[45867b40 の 54 行](vectors-45867b40.tsv) を `tests/vector-records` で検査した。[Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52926052249/job/163857309344) の lanestring は 2,944 バイト一致、終了値 0。[Windows 11 ARM64 25H2 26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52917540082/job/163829580374) では setupopen の 22 項目と cfgempty の 12 組が同じ PE の期待記録と一致した。対象の日本語版 26H2 は未検証。

### サービスと対話アプリへの接続通知

手元の Linux x64 で `tools/host x86_64`、`timeout 80 tests/service-sessions` を実行した。クリーンな作業領域では `tools/author-msi --session-service` を自動で行う。専用仮想ディスクごとに自作 MSI を 1 回導入し、媒体を外してから同じディスクを 2 回開く。`tools/rdp-node fetch` で試験用 Node を準備し、`timeout 80 tests/service-sessions --rdp` を実行すると、別の専用ディスクで RDP 経由の試験を行える。

| サービス PE | 管理画面 PE | 導入 | 直接試験の各起動 | RDP による確認 |
|---|---|---|---|---|
| x64 | ARM64 | 0 | 接続 3、切断 2、応答 3、停止 | 3 接続、3 応答 |
| ARM64 | x64 | 0 | 接続 3、切断 2、応答 3、停止 | 3 接続、3 応答 |

[サービス](../tests/scstation/SHA256SUMS) は自身がセッション 0 で動作し、セッション 1 の通知を登録済みのスレッドで順に受けたことを検査した。画面からの各要求には、対応する接続通知を受け取ってから応答する。[MSI](../tests/msisession/PACKAGES.sha256) と従来の msipanel は再生成して一致した。切り替え中の初回試験は起動待ちの状態で終了した。直前の 08d340da でもこの新しい入力で同じ停止を再現した。変更後の ELF を SHA-256 で固定した 8 反復は計 32 起動、[128 画面](../tests/msisession/frames.sha256) が一致した。サービス内部のゲスト試験に加えて処理中に停止が重なる場合を `tests/scm.c` で検査した。顧客アプリ、実ホストのサービス登録、顧客間隔離の検証は含まない。

08d340da のウィンドウ通知は [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52929663528/job/163869111610) と [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52929663528/job/163869111633) の CI でも通った。手元の RDP 全試験は 180 秒制限では途中までで、`timeout 480 tests/rdp-check` で 211 秒で完了した。新しいサービスの RDP 試験は別に実行した。[Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52927808734/job/163863016655) でも wtsself が一致した。

### d2f11cbf のコンソール再計測

[CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52924126090) の [Linux 352 行](console-d2f11cbf-linux.tsv) と [Windows 104 行](console-d2f11cbf-windows.tsv) を `tools/compare` で照合した。同じ PE と入力の 208 組が一致した。`tools/console-summary "$(git rev-parse d2f11cbf)" docs/console-d2f11cbf-{linux,windows}.tsv` で再集計できる。Linux の各セルは 88 件。経過時間の中央値とピーク RSS の最大値を示す。

| Linux CI | x64 PE | ARM64 PE |
|---|---|---|
| x64 | 851,237.5 ns、1,416 KiB | 837,411 ns、1,368 KiB |
| ARM64 | 1,130,980.5 ns、1,332 KiB | 1,152,276.5 ns、1,276 KiB |

各組ともインタープリターで実行。対象の日本語版実機と Linux ベアメタルの実測は未検証。

### 端末名、セッションの列挙、接続状態

手元の x64 Linux で `tools/host x86_64 && timeout 40 tests/terminal-services`。[wtslist](../tests/wtslist/SHA256SUMS) は x64 と ARM64 の各 PE でローカル、リモート待機、リモート接続中を検査した。PID、トークンの照会、WTS の番号が一致し、構造体中の A/W の名前、状態、件数、解放単位、引数エラーを確認した。ウィンドウを作らない 2 プロセスでも接続状態の変化が見えた。Windows 側では他者のセッションを列挙しない。[wtsremote](../tests/wtsremote/SHA256SUMS) は自身について結果の整合性、エラー番号、数値フィールドのバイト数だけを出力する。再生成は `tools/abi-probe wtsremote wtslist`。

[Windows 11 ARM64 25H2 26200.10251 en-US の 92b5f42f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52927808734/job/163863016648) で wtsself が 4 通りとも 4 バイトを返し、番号が PEB と一致した。以後は参照試験でもこの出力を照合する。同じジョブで lanecrc と lanestring はそれぞれ 2,944 バイト一致、終了値 0。

### RDP の 32 ビット色

2026-12-31、手元の Linux x86-64、Node.js 24.21.0。`tests/rdp/planar.cjs` で差分の全 65,536 組、横幅 1～1,024、長い繰り返しの境界、受信側の不正な長さを試験。画面 1,024 × 432 と 1,024 × 768 で通常と Fast-Path、圧縮ヘッダーの有無、アルファ面の有無を組み合わせた各 8 通りを別実装で復号した。操作欄、右下の差分更新、非圧縮も一致。`tests/rdp-session` と `tests/service-sessions --rdp` では非公開の Unix ソケットで 24、32、アルファ省略の 32 ビットの順に同じセッションに接続し、自作 x64 / ARM64 の画面を保存済み SHA-256 と照合した。Microsoft の RDP クライアントは未検証。

`tools/host && tools/unit && tests/device-meter && tools/rdp-node verify` の後、`build/rdp-node/node --no-global-search-paths --no-addons tests/rdp/regions.cjs --meter` で機器画面の同じ 6 回の差分を測定。Fast-Path、短縮ヘッダー、TLS より前の画像更新だけを計数。帯の高さが違うため転送画素数も変わる。回線の遅延や圧縮処理の CPU 使用量はこの表からは分からない。

| 色と圧縮 | 矩形 | 転送画素 | バイト |
| --- | ---: | ---: | ---: |
| 24 ビット、非圧縮 | 29 | 38,624 | 116,494 |
| 24 ビット、RLE | 29 | 38,624 | 22,666 |
| 32 ビット、非圧縮 | 38 | 30,864 | 124,240 |
| 32 ビット、RLE、アルファあり | 38 | 30,864 | 23,707 |
| 32 ビット、RLE、アルファ省略 | 38 | 30,864 | 22,802 |

### WTSIsRemoteSession の返却サイズ

[284b5a77 の Server 2025 x64 26100.34034 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52933989641/job/163883460634) で [wtsremote](../tests/wtsremote/SHA256SUMS) を実行。ANSI、Unicode とも接続状態 4、プロトコル 2、リモート判定 1 バイト。返却値の真偽だけでは最初の 4 バイト実装と区別できないため、[wtslist](../tests/wtslist/client.c) は幅を先に検査してから 1 バイトだけを読む。比較用 Windows でも A、W の成功とこの幅を照合する。対象の Windows 11 日本語版の値は未検証。

手元の x86-64 Linux で `2037e68f` のランタイムは変更後の wtslist の x64、ARM64 とも終了値 27（サイズ不一致）。修正後は `tools/host x86_64 && timeout 55 tests/terminal-services` が成功。両 PE で wtsremote の全出力が上記の比較記録と一致し、wtslist はローカル、接続待ち、接続中に成功。`tools/host aarch64` はクロスビルド。

### 仮想画面の表示設定

2026-12-31。`tools/host x86_64 && timeout 50 tests/display-modes && timeout 130 tests/monitor` を手元の Linux x86-64 で実行。仮想画面は 160×96、161×97、1024×384、1024×720、1366×768、1920×1080 の 6 種類、作業領域を 160×96 に固定した。全 12 組で [modeshape](../tests/modeshape/SHA256SUMS) の 14 項目が一致。[modetest](../tests/modetest/SHA256SUMS) は画面設定の出力と入力検証、モニターとアダプターの区別、解放済み DC、失敗時の書き込みなしを検査。従来の端の描画、復元、1、2、4 プロセスと書き込み制限の試験も成功。ARM64 は `tools/host aarch64` のクロスビルド。参照用 Windows は環境に応じて機器数や解像度が異なるため、比較には modeshape の真偽値だけを残す。試験 PE の生成は `tools/abi-probe modeshape modetest`。

### 32 ビット RDP のパッケージ

`2037e68f` で `tools/rdp-node verify && tests/rdp-package`。Linux x86-64 で 20 設定、6 個の自作 MSI、両 ISA の自作 DLL、ホスト別 ELF、接続ファイルと再起動を検査し、3 個の配布アーカイブを SHA-256 で照合した。端末状態の返却幅の修正は後続の `0cfed80b`。

仮想画面試験の初版 [af905115](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52937178884) では Linux 2 ジョブが `tests/scaled.c` のコンパイルで停止。単独の GDI 試験にはウィンドウ列挙のヘッダーが含まれず、表示形式の定数が見えなかった。手元でも再現し、宣言を共通の `src/surface.h` に移動した。既定の 1×1 と選択後の 3×2 のビットマップで表示機器の能力を検査。x64 の scaled、surfaces、classunit は成功し、scaled は ARM64 へのクロスビルドも確認した。

### ビットマップの行転送

2026-12-31、手元の Linux x86-64 で `tools/host x86_64 && tests/bitmap-rows && tests/display-modes && tests/blitting`。自作の [dibcopy](../tests/dibcopy/SHA256SUMS) の x64、ARM64 で各 320 通り。横幅 1～5、行数 4、入力・DIB セクション・出力それぞれの 24 / 32 ビットと上下の向きの組み合わせを検査。画素の外側、単色画像、重複と範囲外、選択中と削除済みの扱いも検査した。既存の 2 プロセスでの描画はどちらの起動順でも 30,720 画素一致。ARM64 ホスト向けは `tools/host aarch64` のクロスビルド。

[dibrows](../tests/dibrows/SHA256SUMS) は 3×4 のデバイス依存画像と向きの異なる DIB セクション 2 個を作り、属性と読み書きの結果を各 27 項目出力する。両 ISA で手元の [出力](../tests/dibrows/runtime.txt) と一致。再生成は `tools/abi-probe dibrows dibcopy`。Windows との比較はこの段階では未検証。

[2037e68f の Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52935572121/job/163888818716) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52935572121/job/163888818984) は RDP 32 ビット色の試験を通過。2 種類の解像度で各 8 画面が一致し、両 ISA の自作サービスは各 3 回の接続を受け取った。[0cfed80b の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52936316742/job/163891257494) で wtsremote の全出力を照合した。これらは仮想環境での確認。

### 画像配列からの直接描画

2026-12-31、手元の Linux x86-64。`tools/host x86_64 && tests/bitmap-paint && tests/bitmap-rows && tests/blitting && tests/display-modes && tests/monitor`。自作の [dibpanel](../tests/dibpanel/SHA256SUMS) は 7×5 の画像をウィンドウの左上より外から 168×100 に拡大。32×32 の更新対象外と、右端の 3 行分の部分更新を含めて [独立した検査](../tests/bitmap-paint) が x64、ARM64 の起動順を入れ替えた 2 回とも 30,720 画素に一致した。[dibscale](../tests/dibscale/SHA256SUMS) は 24 / 32 ビット、正負の高さで 25 項目ずつ戻り値と画素を観測。手元の両 PE の出力は一致。描画の単体試験はワーカーの画素予算を 2 ページに制限し、両ページが使用中のまま転送した。`tools/host aarch64` はクロスビルド。生成は `tools/abi-probe dibscale dibpanel modebytes`。

### 表示設定のサイズ比較

Server 2025 x64 の [af905115](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52937178884/job/163894119622) と [5a6b5875](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52937845901/job/163896354244) で modeshape の 7 番目のみ 0。ANSI と Unicode の両方で dmSize が入力と同じという仮定は成立しなかった。ほかの 13 項目は 1。どちらのサイズがどう異なるかを計測する [modebytes](../tests/modebytes/client.c) を追加した。前者のジョブは別の qceof が 2 回とも即時 EOF で非同期完了を確認できず失敗。後者のジョブは同じ PE の非同期完了と 96 語の一致を確認して成功。試験の合格条件は据え置いた。

### 全画面の機器情報と私有画像

2026-12-31。Linux x86-64 の手元で `tools/host x86_64 && tests/display-modes` を実行。6 通りの仮想画面寸法で [dcself](../tests/dcself/SHA256SUMS) を x64 と ARM64 の順に実行し、各回でデスクトップの 2 経路と CreateDC / CreateIC の A・W、各 14 項目が [期待値](../tests/dcself/runtime.txt) と一致。文字寸法には `--font build/fonts/IB16.ibf` が必要。Windows 比較では画面を読み書きせず関係式だけを記録する。

[dcguard](../tests/dcguard/SHA256SUMS) は仮想画面に限定して、画素の照会・変更・双方向コピー、他スレッドからの解放、ハンドル失効、8 個の上限、互換画像の読み書きを検査。両 PE とも `guarded88`、終了 0。作り直す場合は新しい作業ツリーで `tools/abi-probe dcself dcguard dibband` を 1 度実行する。顧客間の隔離とリモート端末の実機での画面操作はこの試験では判定しない。

### 部分転送での Windows 比較と再現

[2c66ccb2 の Windows Server 2025 x64 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52938439189/job/163898329557) と手元の Linux x86-64 で同一の [dibrows x64](../tests/dibrows/SHA256SUMS) を比較。旧実装では、上から並べた配列で 1 行を差し替えた後の画素が `1934`、Windows で `1294`。上から並べる読み出しの開始を 3 にして 2 行要求すると、いずれも戻り値は 1 行で、その値が 1 と 4、または 4 と 1 で食い違っていた。開始番号を下端から数える修正後に [3 種類 × 27 項目](../tests/dibrows/runtime.txt) が一致した。ARM64 PE は同じ Linux で同値。Windows ARM64 との照合は別。

`tools/host && tests/bitmap-rows` に [dibband](../tests/dibband/SHA256SUMS) を追加。5 行のすべての連続区間 15 通りに対し、24 / 32 ビット × 高さの正負で読み書き、戻り値、前後の番兵を照合する。負の高さで旧実装の不一致ビット列は 24 / 32 ビットとも読み書き各 32111。修正後は両 ISA で全区間の不一致が 0。日本語 Windows 11 26H2 の実機評価は未検証。

### 画面設定と部分描画での追加観測

[8bd5f20d の Windows Server 2025 x64 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52939678707/job/163902466135) で [modebytes](../tests/modebytes/SHA256SUMS) の既定機器の現在値を通常 API で読むと `dmSize` が A 124 / W 188、機器名付き Ex では現在値、保存値、番号 0 の全てで 156 / 220。`dmFields` は番号 0 が `0x007c0080`、他は `0x207c00a0`。その時点の実装は一律 156 / 220 と `0x207c00a0` だった。[modesize](../tests/modesize/SHA256SUMS) で引数、関数、要求サイズを独立に変え、末尾 32 バイトの変更を 8 ビットで記録する。各区間には両 API の成否、サイズ、変更マスクが入る。

同ジョブで [dibscale](../tests/dibscale/SHA256SUMS) を比較。5×4 画像から高さ 2 を切り出して拡大したとき、Windows の戻り値は両方の並びで 4、旧実装は 2。負の高さのとき、切り出し先頭の試料は Windows で 12、旧実装で 2。開始 1、1 行の部分転送では Windows が上から 3 行目、旧実装が 2 行目を変更した。[dibcut](../tests/dibcut/SHA256SUMS) で縦 5 行の切り出し、等倍、拡大と帯転送を独立に観測する。`modesize` と `dibcut` の初期出力は手元の実装の比較基準であり、Windows との一致は別途評価する。

[b0aa90ce の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52941156352/job/163907441546) でも同じ `modebytes` と `dibscale` の出力を確認。同一 x64 PE の `dcself` は 84 項目、`dibrows` は 81 項目、`dibband` は 16 個の不一致マスクが手元の Linux x86-64 と一致。`dibband` のマスクは Windows でも全て 0 だった。

### ループバックの転送結果をアプリから照会

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/network-services`。自作 [ifmeter](../tests/ifmeter/SHA256SUMS) の x64・ARM64 を単独実行し、さらに 2 種類のクライアント PE と 2 種類のサービス PE の全 4 組で終了 0。空データグラムを含め 4 件 17 バイトを送信、受信キューに 3 件 10 バイト、宛先のない 1 件を破棄。受信時の先読み、ソケット解放、統計なし指定、異なる時点の表を並べた確認、128 回の確保・解放、前後の番兵も検査した。[ifshape](../tests/ifshape/SHA256SUMS) は 127.0.0.1 に対応するインターフェイスだけを選んで識別子同士の関係を返す。ログに識別子や回線の統計を出さない。

`tests/netloop.c` で、異なる 2 つのセッション状態、キュー上限超過、ストリームの送信待ちと部分送信の計上を検査した。実際の外部通信、VPN、顧客間隔離全体、物理 ARM64 は未検証。`tools/host aarch64` はクロスビルドのみ。新しい作業ツリーで試験 PE を生成する場合は `tools/abi-probe ifmeter ifshape dibcut modesize` を各設定 1 回実行する。

### IPv4 と IPv6 の設定、名前の往復

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/network-services && tests/system-services`。両 PE を単独起動し、ネットワークサービス用 PE を起動した 4 組でも [ipfamily](../tests/ipfamily/SHA256SUMS)、[ipdefaults](../tests/ipdefaults/SHA256SUMS)、[ifname](../tests/ifname/SHA256SUMS)、[ifbounds](../tests/ifbounds/SHA256SUMS) が終了 0。IPv4 / IPv6 の 2 行を個別取得とバイト単位で照合し、無効なファミリー、機器番号、LUID と LUID 優先の扱いを検査。機器名は A / W とも終端 1 文字分が不足する入力でバッファーを変更せずエラー 8、ちょうど収まる長さで往復できた。自作 MSI のサービス試験で別 ISA からの再読込も成功した。

再生成は新規作業ツリーで `tools/abi-probe ipfamily ipdefaults ifname ifbounds` を 1 回。`tools/host aarch64` はクロスビルド。Windows 比較には初期化内容とループバックの関係式だけを記録する `ipdefaults` と `ifname` を用意した。Windows 日本語版での結果は未検証。

### 通信モニターと 2 セッション

2026-12-31。手元の Linux x86-64 で `tools/host && tests/folio-ui traffic && tests/traffic-sessions` と [RDP 用起動試験](../tests/rdp/launch.cjs) の `--src traffic` が成功。自作 [traffic](../tests/traffic/SHA256SUMS) の両 PE は同一デスクトップ上で x64・ARM64 の順、逆の順ともに同じ [画面](../tests/traffic/frames.sha256) を描いた。RDP はプロジェクトの比較クライアントで確認。Windows 標準 mstsc からの操作は別途検証を要する。

| 項目 | 観測 |
|---|---|
| 起動 | 2 個のウィンドウ、各 2 ソケット、送受信量ゼロ |
| 操作 | x64 から IPv4 で 24 B、ARM64 から IPv6 で 1,024 B、x64 から IPv4 で 256 B。両端で全体 1,304 B |
| 切断・再接続 | 3 件の履歴を保ち、右から IPv4 で 24 B 追加。両方で全体 1,328 B、破棄 0 件 |
| 保存・再読込 | 履歴に永続化機能なし。2 セッションのボリュームは終了後もそれぞれ初期状態とバイト単位で一致 |
| 再起動 | 履歴と通信量が消え、再度 24 B を送受信できた |
| 同時利用 | 2 セッションの計 4 プロセスが同じ名前のイベントと同じ番号の仮想ポートを利用 |
| 隔離 | 一方の送信と終了が他方の通信量、履歴、稼働を変えなかった。試験した範囲に限る |

### Windows との追加照合

[2c66ccb2 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52938439189) で [Linux 352 件](console-2c66ccb2-linux.tsv) と [Windows 104 件](console-2c66ccb2-windows.tsv) を取得。同じ PE と入力の 208 組で標準出力と終了値が一致。再検査は `tests/console-records`、集計は `tools/console-summary "$(git rev-parse 2c66ccb2)" docs/console-2c66ccb2-{linux,windows}.tsv`。いずれも仮想ランナーで、物理ホスト、日本語 Windows 11 26H2 は未検証。

| Linux ホスト | PE | 実行方式 | 試行 | 時間中央値 ns | CPU 中央値 µs | 最大 RSS KiB |
|---|---|---|---:|---:|---:|---:|
| x86-64 | x64 | 自作インタープリター | 88 | 748246.5 | 819.5 | 1544 |
| x86-64 | ARM64 | 自作インタープリター | 88 | 729175.5 | 797 | 1480 |
| ARM64 | x64 | 自作インタープリター | 88 | 1191553.5 | 1276.5 | 1532 |
| ARM64 | ARM64 | 自作インタープリター | 88 | 1191181.5 | 1277.5 | 1532 |

[Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52938439189/job/163898329612) の `dibrows` は修正後の 81 項目、`wtsremote` は 1 バイト幅の真偽値と一致。`modeshape` のサイズ条件は Server x64 と同じく不一致。[2e74aa29](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52942690675/job/163912580496) と [f4e9c741](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52944455363/job/163918458179) の Server 2025 x64 で `ifshape` の値が一致し、`dibcut` と `modesize` の差は同じ形で再現。後者のジョブでは `ifname` の 12 項目も一致した。`ipdefaults` は IF 取得の関係式が一致した一方、初期化時にゼロ 30 バイトと 0xff 138 バイト。手元では全 168 バイトがゼロなので [ipinit](../tests/ipinit/SHA256SUMS) で各位置の比較を追加した。

### 表示モードの出力範囲とビットマップの部分転送

2026-12-31。[Windows Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52944455363/job/163918458179) の `modeshape`、`modebytes`、`modesize`、`dibscale`、`dibcut` の全出力に手元の Linux x64 上の x64 / ARM64 PE が修正後に一致。`modesize` と `dibcut` は [前回](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52942690675/job/163912580496) とも同じ。日本語版 26H2 の確認は未了。

`tools/host && tests/display-modes && tests/bitmap-paint && tests/bitmap-rows` で再現する。画面サイズ 6 種の A / W、短い領域と拡張領域、末尾の番兵、上向きと下向きの画像を検査した。`dibedge` は両 PE の切り出し・クリップ 24 例で戻り値と画素を記録。追加の単体試験では帯が要求範囲に重ならないときに描画先が変わらないことも確認した。Linux ARM64 用本体は手元ではクロスビルドまで。

`8590312f` の [両 Linux ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52947474320) は手順書内の一時ディレクトリー設定の検査で中断。通信モニターの例の先頭に環境設定と失敗時の終了を加え、`tests/workspace-env` で再検査した。

### IP 設定の初期化と 2 顧客の通信モニター

2026-12-31。[Windows Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52947474320/job/163928534103) にて `ipinit` の異なる 2 種類の埋め値に対する 168 バイトを比較。ゼロ 30 バイトと 0xff 138 バイトの位置が一致。`ipdefaults` と `ifname` は [前回](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52944455363/job/163918458179) とも同じ。手元の Linux x86-64 の両 ISA の PE で `tools/host && tests/network-services && tests/system-services` が通過。Linux ARM64 版は手元ではクロスビルド。別の [Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52936316742/job/163891257299) で `wtsremote` の 9 組も一致。

`tools/oci && tools/unit --dirunit && tests/pod-traffic`。OCI 索引と ConfigMap を使う [配備手順](deploy.md#通信モニターの切断と再起動)。ホスト選択 3 通り、状態 3 通り、プロセス順 2 通りでコマンド、PE、制限を検査した。手元の Linux x86-64 で `any` の初回と再起動を 2 セッション同時実行した。事前に `tools/rdp-node fetch` を済ませた環境の `tests/pod-traffic --rdp` と既存の `tests/pod-inventory --rdp` も通過。

| 項目 | 手元での確認結果 |
|---|---|
| 起動・操作 | 各セッションで x64 と ARM64 の両 PE が起動し、IPv4 と IPv6 で受信側が内容を検査 |
| 切断・再接続 | 東の 1,304 B と西の 24 B が別々に復元。続けて各画面から送信し、東 1,328 B、西 1,048 B を確認 |
| 保存・再読込 | 通信履歴は保存しない。前後で保存領域の SHA-256 が一致しファイル数ゼロ |
| 再起動 | 同じ PVC を模した領域で起動順を逆にし、双方がゼロから再開 |
| 同時利用・顧客境界 | 同じポートとイベント名を使う 2 組の表示が独立。相手の識別子での再開は両方向で拒否、領域は不変 |
| 未検証 | Kubernetes 実機の NetworkPolicy、マウント、リソース制限、任意の顧客コードの安全性 |

最初の終了検査ではフォルダーが 1 件残るメモ帳用の条件を使ってしまった。保存を行わない通信モニターでは `NoFiles` としてファイル数ゼロと未更新を検証した。

### 通信モニターでの連続転送

2026-12-31。手元の Linux x86-64 で [計測手順](rdp.md#通信モニターの応答時間と同時起動) を実施。`tests/folio-ui traffic` は x64 先行と ARM64 先行で 32 枚ずつ一致した。`tests/rdp-records --traffic` は RDP の計測 15 行と操作 224 回分の件数、応答時間の順序、受信量、プロセス数、再接続を検査した。初回計測は OCI ビルドと同時のため性能表には使わない。通信はセッション内に限る。

### RDP 版、OCI 版と通信モニターの測定記録

2026-12-31。`495fcfdb` は [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52948429132/job/163931760987) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52948429132/job/163931761603) の CI が通過。手元で `tests/rdp-package` は 21 種の起動設定、MSI 6 本、両方の DLL、Linux 両 ELF、Windows 用設定と、手元のホストでの起動と再開を確認した。

`6bf2a7d1` の `tools/oci` の索引は通常版 `58c11b7c8e7f6defc6da158c3aac9010a03c492665763a6b5011ac2586acb834`、試験版 `3b909f509636ad9c1097b6b2d49b3f117b0121065e2023b6f82627101211a8f3`。両ホスト向けレイヤーの LICENSE と THIRD_PARTY_NOTICES を照合した。両版から取り出した x64 の実行ファイルは一致。手元で `tests/pod-matrix` は x64 と ARM64 各 88 件が一致、`tests/pod-traffic` は直接接続と `--rdp` の両方式で通過。クラスタへの適用は未検証。

`f5e56e2c` の [手元の 15 行](traffic-f5e56e2c-local.tsv) は上の OCI 検査終了後に [通信モニターの手順](rdp.md#通信モニターの応答時間と同時起動) で再計測。起動は全画面表示、再接続は最終画面復元まで。RSS は操作後の合計。手元の Linux x64 では PSS を取得できなかった。各 0.5 秒の待機と切断中に観測した CPU 差分はすべて 0 tick（100 Hz）。長時間の CPU 使用率は未測定。

| 同時セッション | 起動 ms | 操作回数 | 中央値 ms | p95 ms | 再接続 ms | 操作中の CPU 合計秒 | RSS KiB |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2699.6 | 32 | 37.57 | 42.21 | 211.9 | 1.59 | 195360 |
| 2 | 3034.8 | 64 | 42.13 | 58.94 | 281.6 | 2.68 | 389896 |
| 4 | 4931.3 | 128 | 71.76 | 117.80 | 489.0 | 3.88 | 791988 |

### UDP 統計、待受表と画像の帯

2026-12-31。手元の Linux x64 で `tools/host && tests/network-services && tests/system-services && tests/traffic-sessions` が通過。各自作 PE を単独起動し、ネットワークサービスのホスト PE と組み合わせて照合した。`udpstate` は受信 8、宛先なし 1、受信キュー満杯 1、送信 10 の IPv4 と、長さゼロを 1 件送受信した IPv6 を区別した。表はサイズ不足、バッファ末尾、並べ替え、TCP の除外、接続後と終了後を検査。`udpfields` は書き込み範囲と戻り値を記録する。ホストの実際の待受先やカウンター値は出力しない。

[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52948429132/job/163931761414) の `dibedge` は重ならない帯の 2 例で両 PE の戻り値が異なった。修正後に 24 例すべての戻り値と画素が一致。`tests/bitmap-paint && tests/bitmap-rows && tests/display-modes` は手元の両 PE で通過。`dibgap` は追加の 48 例を記録。[Windows 11 ARM64 25H2 26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52939678707/job/163902466028) の `modeshape`、`modebytes`、`dibrows`、`dibscale` も現在の期待値と一致。Linux ARM64 版は手元ではクロスビルド。日本語版 26H2、実機は未検証。

### 通信モニターの自動測定

`f5e56e2c` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52950345144/job/163938179655) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52950345144/job/163938179988) から [30 行](traffic-f5e56e2c-ci.tsv) を採録。各ホストで 1・2・4 セッションを同時に起動し、入力から検査済みの画面まで 32・64・128 件を計測。x64 の中央値は順に 3.51・5.43・9.30 ms、ARM64 は 3.66・5.38・7.90 ms。4 セッションの 95 パーセンタイルは 11.74 / 10.31 ms、操作中の RSS 合計は 391820 / 376748 KiB。両ホストで接続待機・切断中の約 0.5 秒ずつは 100 Hz の CPU 時計で増分 0。共有分を含む RSS で、PSS は未測定。仮想ホスト内のループバック接続であり、物理機や外部回線の値は未検証。`tests/rdp-records --traffic` は採録時の完全なコミット ID とホストに対して手元と CI の両記録を検査する。

### 自作 MSI のファイル複製と削除

2026-12-31。手元の Linux x64 で `tools/host x86_64 && tests/install-duplicates` を実行。初回は最適化なしでは通ったが通常ビルドで固定長の作業領域が収まらず中断。32 MiB の上限を変えず、必要な PE・スタック・カタログの確保後に 1 MiB から 4 KiB まで半減して再試行するよう修正した。元ファイル合計が確保量を越えれば `duplicate-workspace` で中断する。修正後は通常の -O2 と診断用 -O0 で、自作の x64 / ARM64 の媒体・呼出元と x64 / ARM64 のインストーラーサービスを組み合わせた各 4 通りが通過。

`tests/msicopies/PACKAGES.sha256` と `tests/msiclash/PACKAGES.sha256` で媒体を固定。宛先が衝突した場合は 1603、保存領域全体の SHA-256 は不変。正常時は元と別名と別フォルダーの計 3 ファイルを独立プロセスから再読込し、元の PE とバイト数・SHA-256 が一致。保存・開き直し後に製品を削除し、複製が消え、利用者の文書が残ることを確認した。`tests/{remove-application,install-application,install-shortcuts,install-fresh,install-selected-client}` の既存試験も通過。`tools/host aarch64` はクロスビルドのみ。物理 ARM64 と対象の日本語版 Windows での照合は未検証。

### 圧縮データの分割、UDP と画像の境界の照合

2026-12-31、手元の Linux x64。`tools/unit` に含まれる `mszip` を単独でも実行。5 ファイル、4 ブロックの自作 CAB で、各ファイルの除外・導入のみ・導入と複製の 243 通りすべてのバイト、要求順序を逆にした場合、ぴったりの容量、出力拒否、途中までの再読込と範囲外を検証。`tests/install-cabinet`、`tests/install-selected-client`、`tests/install-duplicates`、`tests/remove-application` も通過した。

[Windows 11 25H2 英語版 ARM64 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52941156352/job/163907441576) の `dcself`、`dibrows`、`dibband` は保存済みの実行結果と一致。[Windows Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52951662404/job/163942560098) の同一 SHA-256 の PE では `udpfields` の 4 / 14 件と `dibgap` の 2 / 48 件に戻り値の差があった。修正後は全件一致し、`dibedge` の 24 件、`ipinit` の 2 件とも一致。日本語版 Windows 11 26H2 での比較は未検証。

同じ Linux x64 上で `tools/host x86_64` の後に `tests/bitmap-paint`、`tests/bitmap-rows`、`tests/display-modes`、`tests/network-services` を実行。新規の `udpaf` 32 件、`dibjoin` 72 件は両ゲストともローカルの期待値に一致。既存の 2 画面の転送も順序ごとに 30720 画素が一致。`tools/host aarch64` はクロスビルドのみ。

### インストール先を変更してサービスを再起動

2026-12-31、Linux x64。`tools/host x86_64 && tests/install-target`。クリーンな作業領域で試験データから作り直す場合は、`tools/msicost-probe --targets`、`tools/msiselectdll-probe --targets`、`tools/author-msi --target-dll` を各 1 回。通常の試験はリポジトリ内の PE と DLL を検算して再利用する。

- `msitarget` は 2 ISA と通常・追加検査の組合せで `0,31/0,31/0,31/267,31/0,31` に一致。各組の後半はルート・子の照会、プロパティ、書式展開、元データの場所がすべて一致したビット列。子のパス長超過、子と同名の既存ファイル、異なるドライブ、相対指定で変更が残らないことも確認した。
- `msitargetdll` は x64 と ARM64 の自作サービスをそれぞれ `Chosen` と `表 ソ` に導入。元の GuestApp が作られていないこと、サービス PE・ローカルキャッシュ・選択した文書の SHA-256 を両 ISA から再照会。取消時は 1602、保存領域全体のハッシュは不変。成功後は逆の ISA のコントローラーから別プロセスで起動して状態 4、停止後は状態 1 を確認した。
- `tools/host aarch64` はクロスビルドのみ。実機と目標の日本語版 Windows 11 26H2 は未検証。Windows 比較には `msitarget` の照会専用モードだけを使う。

[335876d2 の Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52953610707/job/163948998155) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52953610707/job/163948998495) で `tests/install-duplicates` の全組が成功。仮想環境の CI 記録で、物理マシンの合否とは分けている。

[acda891a の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52954798387/job/163952965239) で `dibjoin` は 72 / 72 件、`dibgap` は 48 / 48 件、`dibedge` は 24 / 24 件、`udpfields` は 14 / 14 件が一致。`udpaf` では上位ビットを持つ family の 12 / 32 件に差が見つかったため、低位 16 ビットでの判定と、両アドレス種別で異なる入力・送信・待受数の照合を追加した。

修正後の `tests/network-services` と `tests/install-target` は Linux x64 で通過した。`udpaf` の 32 件、`dibjoin` の 72 件を含む 6 組の出力を両 ISA 間で再照合し、Server 2025 の同じ x64 PE の出力とも全件一致した。[Windows 11 ARM64、英語版 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52949738948/job/163936159395) では `ipinit` の 2 件と `dibedge` の 24 件の一致を先行確認した。

### 機能と部品を別に選択する試験

2026-12-31。`tools/host x86_64 && tests/installer-components` が Linux x64 で成功。新規に生成する場合は `tools/msicost-probe --components` を 1 回。`tests/msicomponent/runtime.txt` の 17 組は手元の両 PE で一致したローカル期待値。Windows 上は未照合。状態の組は設定結果と、機能の要求・部品の導入状態・部品の要求を各 1 加算した桁、条件式の真偽を組み合わせた数値。容量の組は結果と出力バッファ値。

さらに 2 種類の読み取り専用媒体 × 2 ISA × 2 ISA の読み手で検査。共有しない場合の子単独は 8 セクター、親の部品も使う場合は 16。親子を含む計算は両方 16 セクター。追加部品を除外したときの予定量は 8。選択を繰り返した後も各媒体は入力と同一。`tools/host aarch64` はクロスビルドのみ。`systems` 単体試験の欠番検査では新規に対応した 54 を有効な番号として照合し、未対応の 59 についてエラー 127 を確認した。

### 導入対象の機能と部品を別々に指定

2026-12-31。`tools/host && tests/install-target --components`。手元の Linux x86-64、外部通信禁止、両 ISA の自作 PE。試験 DLL が `Extras` と、その配下の `Addendum` に異なる要求を出した。保存後のボリュームを x64 と ARM64 の両方の PE から読み取った結果は以下のとおり。

|DLL の選択|Extras の登録状態|Addendum の照会|キーの場所|実ファイル|列挙部品数|
|---|---:|---:|---|---|---:|
|機能を選び部品を除外|3|1607|不明 (-1)|エラー 2|2|
|機能を選ばず部品を導入|2|3|`C:\Inchiki\GuestApp\Note.txt`|11 バイト、原文と同じ SHA-256|3|

4 回の新規導入でサービス PE とキャッシュ MSI の内容も照合し、別 ISA から起動状態 4 と停止状態 1 を確認した。DLL がキャンセルした 4 回は 1602。除外した部品に削除対象がある `RemoveFiles` と `RemoveFolders` の計 4 回は各処理で 50。8 回とも保存前後のボリュームの SHA-256 は同一だった。修正前の部品除外時は対象のない `RemoveShortcuts` で 50 となっていた。この組合せの Windows 実機試験は未実施。

別途 [94664ecb の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52957152596/job/163960833415) で `msitarget` の 5 組が `0,31/0,31/0,31/267,31/0,31` となり、導入先・子・プロパティ・書式展開・読み込み元の照合結果が一致。UDP 46 組と部分描画 120 組も一致した。[Windows 11 ARM64 の別計測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52951662404/job/163942559434) は `udpfields` 14 組と `dibgap` 48 組が 94664ecb の期待値と一致した。

### RDP の差分比較量

2026-12-31。Linux x86-64 で `tests/rdp-check` 内の `tests/rdp/regions.cjs` を 1024×384 と 1024×720 で実行。16、24、32 ビット色、通常送信と高速送信について更新範囲を使う場合と全域を比較する場合で送信バイト列を突き合わせた。コピーだけの画面、同じ色の再指定、行をまたぐ変更、途中の画面を省いた場合、全体再送を含む 84 組が一致した。既存の独立した受信側による復元も 96 遷移が一致。

24 ビット色で隣り合う 2 画素を変えたとき、`Buffer.compare` の比較対象として指定した長さの合計は 384 行で 1,193,616 から 288 バイト、720 行で 2,225,808 から 288 バイトになった。重複を含み、CPU が実際に読んだ長さ、回線の通信量、経過時間には換算できない。管理番号画面の 6 遷移は 24 ビット RLE が合計 22,666 バイト、32 ビット RLE が 23,707 バイトと従来と同一だった。

### 変更範囲を使った再送と MSI の属性

2026-12-31。`22071c4c` で `tools/rdp-profile --traffic` を再実行した。[手元の Linux x86-64 の 15 件](traffic-22071c4c-local.tsv) で 1、2、4 セッションの操作中央値は 37.52、50.98、64.14 ms。RSS のプロセス合計は操作後 191,240、397,248、780,452 KiB。共有分の重複を含み、PSS は取得できなかった。接続中の待機と切断時はそれぞれ約 0.5 秒で 0 tick。外部回線、長時間の負荷、実機の性能は未測定。従来の入力と同じ 32 操作あたり 468,713 バイト。時間の変化は一様でなく、改善率は判断しない。手元の `tests/rdp-check` は最初の実行に設けた 215 秒を超え、上限を延ばした再実行で 21 種類すべてを通過。

`tools/host && tests/installer-components`。両 PE で機能属性の 12 組を照会。機能未検出は 1606、変更時期が範囲外なら 1627。開き直したセッションでは元の属性 1 を確認した。自作媒体 2 種 × 作成側 2 ISA × 読み手 2 ISA の 8 組で、矛盾する指定と未対応の指定を拒否し、媒体を変更しなかった。`msidiskreq` 追加時点では `InstallValidate` 単体を未実装とし、通常は 1626、制限付きは 5。比較結果が得られるまでは実装上の観測値として扱う。

### MSI の部品除外と空き容量の境界

2026-12-31。`tests/installer-components` と `tests/install-target --components`。手元の Linux x86-64 で両 PE の `msicomponent` 17 組が Windows Server 2025 x64 および英語版 Windows 11 25H2 ARM64 の観測と一致。`b5e01918` の両 Windows ジョブはこの後、別の `msiattrset` で終了値 28 になった。導入前状態と処理予定を一括で判定したため、今回から両方の値に 8 を加えて別々に記録する。照合前にこのジョブを合格とは扱わない。

`msispacelimit` は手元の 64、128、1024 KiB の仮想ボリュームで 2 種類の媒体、両方の作成 ISA と両方の読み手を組み合わせた 24 通り。1 ファイルに対して空き 4,095 バイト、2 ファイルに対して 8,191 バイトでは 1603、各 1 バイト増やすと成功。共有部品は一度だけ計上した。直接の除外または条件が偽の場合は 4,096 バイトで収まり、再検証しても媒体、対象フォルダー、残量に変化なし。これは自作の小さな試験専用で、他のインストーラーのエラーの根拠には使わない。

選択用の自作 DLL を更新し、機能と部品の選択が逆の場合も保存後の状態、反対 ISA からのサービス起動、キャンセル、削除指定の拒否を再確認した。日本語版 26H2 の実機比較は残っている。

### Windows 比較試験の切り分けと CI の応答時間

2026-12-31。`8c37e6fd` の `msicomponent` は両 Windows ジョブで 17 組が一致。続く `msiattrset` は [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52962437429/job/163978311489) でハンドル解放と削除を一括判定した 14、[Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52962437429/job/163978311742) で 20 秒超過。原因は未確定。修正後はハンドル解放エラーに 10000、削除エラーに 20000 を加算して区別する。`tests/installer-components` で手元の両 PE は属性の再計算と開き直しに成功した。`msispaceapi`、`msifault` の追加時点で、未対応の関数の名前解決では 127 を確認。容量列挙とエラー記録の一致は未確認。

`22071c4c` の [x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52960037163/job/163970373441) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52960037163/job/163970373056) の Linux CI が完了。[通信モニター 30 件](traffic-22071c4c-ci.tsv) を `tools/rdp-records --traffic saved-ci "$(git rev-parse 22071c4c)" < docs/traffic-22071c4c-ci.tsv` で再検算できる。1、2、4 セッションの応答中央値は順に x64 が 6.56、9.89、15.49 ms、ARM64 が 4.93、6.90、11.29 ms。いずれも `f5e56e2c` の別ジョブより長い。異なる仮想マシンでの全体時間から、特定の処理の効果は断定しない。

2026-12-31。`a50e3cfe` の [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52963713920/job/163982551499) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52963713920/job/163982551835) で `msidiskreq`（24 対）、`msispaceapi`（76 項目）、`msifault`（56 項目）がそれぞれ終了 0。同じ数値列を試験ディレクトリの `observed.txt` に収録。`MsiEnumComponentCostsW/A` と `MsiVerifyDiskSpace` の序数は 221、220、142。`msiattrset` は両方で同じ 11 対を出力したが、ハンドルを閉じてから自作ファイルを削除する際のエラー 32 で終了 20032、両ジョブとも失敗。原因は未特定。手元では親が回収する分岐と通常起動の両方で、両 PE の出力を比較する。

2026-12-31。手元の Linux x86-64 で `tools/rdp-compare` 導入時の試験。私設の画面ストリーム 385,264 バイト、RDP 87 パケット 944,478 バイトが両方式で一致。24 組の 1 更新あたりの経過時間の中央値は全幅 / 変更範囲で、復号 701.18 / 701.28、変換 2,137.25 / 1,793.68、両処理 2,598.22 / 2,426.58 µs。両処理で 24 組中 23 組が短縮。両処理の CPU 中央値は両方 2,500 µs。単一の計測から利用者の応答時間や消費 CPU の低下は判断できない。

2026-12-31。`tests/installer-components` で手元 Linux x64 の両ゲストが `msidiskreq`、`msispaceapi` の参照値 24 対、76 項目に一致。`msispacelimit` は自作 MSI 2 種 × 作成 ISA 2 × 読取 ISA 2 × 64 / 128 / 1024 KiB の 24 組で合格。4,095 / 4,096 と 8,191 / 8,192 バイトの境界、再検証、選択変更、部品ごとの単位、短いバッファ、無効な引数、破棄後のハンドルを確認。初回の検査で `OMITDOC` の対象を取り違えていたので、作成元に従い `Documents` 8 単位、`Addendum` 0 単位とした。`tests/installer-linkage`、`tests/installer-inspect`、`tests/systems.c` も手元で合格。Linux ARM64 はクロスビルド済み。

2026-12-31。手元 Linux x64 上の両ゲストで `tests/msifault` の 14 呼び出し、56 項目が `a50e3cfe` の両 Windows 参照機と一致。`tests/msifaultstate` は A 版から W 版への引数の保持、2 レコードの同時保持、別スレッドでの取得、データベースのクローズ後の取得、64 ハンドル・256 フィールドでの割当失敗後の再使用を検査。両 PE で `2,73,62,256,2235`、終了 0。`tests/compound.c` で自作 DLL 用の記録分離と取得後の解放を検査。`tests/systems.c`、`tests/installer-components`、`tests/installer-linkage`、`tests/installer-inspect` も合格。Linux ARM64 はクロスビルド済み。

2026-12-31。`31a96a18` の [Windows Server 2025 x64、英語版 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52964723307/job/163985916727) で `msiattrset` が終了 0、返却された自作 MSI の SHA-256 は `9a663ab815e04e9e073ab4dde05b049eac3ab10605f271b9e5a4f94173a9da6a`。照合と後片付けに成功。数値は [観測値](../tests/msiattrset/observed.txt) に保存。以前の後片付け失敗時と同じ 11 対。手元の [出力](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/c222aa4be844c80fecce1b15eed484326abd47eb/tests/msiattrset/runtime.txt) と初期化前の設定、初期化後の属性、最終選択が異なる。`msidiskreq`、`msispaceapi`、`msifault` は前回と同じ。追加した `msiattrphase` の 10 条件は、手元 Linux x64 上の x64 と ARM64、各 2 通りの後片付けで出力一致。`MsiGetFeatureValidStatesW/A` は名前の検索で 127。Windows での個別条件は比較待ち。

`ae87013a` の手元 Linux x64 で `tests/install-target --components` を再実行。選択 2 種 × ゲスト ISA 2 種の 4 組でキャンセル後の復元、配置したファイルとキャッシュ、反対の ISA からの再起動に合格。

2026-12-31。`31a96a18` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52964723307/job/163985916689) と [ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52964723307/job/163985916356) の VM で、[同一入力の 288 記録](traffic-replay-31a96a18-ci.tsv) と [操作を含む 30 記録](traffic-31a96a18-ci.tsv) を検査した。1 更新あたりの経過時間の 24 組の中央値（µs）。

| CPU | 比較方法 | 復号 | RDP 変換 | 両処理 | 両処理の CPU 時間 |
|---|---|---:|---:|---:|---:|
| x64 | 全幅 | 132.48 | 458.44 | 546.00 | 549.42 |
| x64 | 行の変更範囲 | 142.68 | 367.20 | 484.51 | 488.58 |
| ARM64 | 全幅 | 247.17 | 815.08 | 1,028.16 | 1,032.02 |
| ARM64 | 行の変更範囲 | 268.54 | 653.30 | 915.15 | 919.98 |

両 CPU とも両処理の経過時間が 24 組すべてで短縮。対話試験は 1、2、4 セッションで入力応答の中央値が x64 3.59 / 5.83 / 9.70 ms、ARM64 5.03 / 7.17 / 11.63 ms。切断中の各約 0.5 秒の CPU 増分は 0 tick。固定の物理ホストを使う比較は未実施。

短い画素列と RGB 直接圧縮を加えた開発中の手元 Linux x64 で、変更前 `02b93278` のソースと変更後を同一プロセス、同じ入力で交互に測定。復号と変換を合わせた 24 組の経過時間の中央値は 2,442.28 / 1,314.67 µs、CPU 中央値は 2,500 / 1,250 µs。旧版と新版の全パケット、540 個の矩形の圧縮結果、`tests/rdp/regions.cjs --meter` の復元結果が一致。`tests/pod-traffic --rdp` で 2 セッションの別コード・別ボリュームを拒否し、再接続と ISA を入れ替えた再起動に成功。ローカルでの Pod 構成の試験に限る。

自作 RDP 試験 `tests/rdp-check` の全工程が手元 Linux x64 で終了 0。20 種類の起動構成で再起動を確認。`tests/rdp-replay` は保存済みの計測値と実ログから作った TSV の一致に加え、9 種類の欠落・混入・変形を拒否した。

## Windows Runtime の基本操作

2026-12-31。手元 Linux x86_64、`tests/com-apartments`。`tests/winstring` の x64 と ARM64 は両方ともインタープリターで終了 0。日本語、途中の NUL、富士山の絵文字、所有元の寿命、複製、比較、結合、部分文字列と範囲外、確定、600 回の確保と破棄、STA と MTA の別スレッドからの読み取りを検査した。`tools/unit` の arena と systems で API セットのロードと解放、終端異常、確保上限、確定後の書き込みと解放後の読み出しの拒否を個別確認。再生成する場合は空の build で `tools/abi-probe winstring`。配布済みの同一 PE と `tests/winstring/SHA256SUMS` を両ホストで使用する。対象の日本語 Windows 11 実機は未検証。

補助比較のジョブ 163991737277 は `cliprepeat` の 96 項目のうち 2 項目で、クリップボードを閉じた後に別のウィンドウを示す値を返した。`tests/cliprepeat/foreign-window.txt` にその全項目を保存。Windows Server x64 に限ってこの記録と完全一致した場合に既存の回数上限内で別プロセスを試す。合格判定は元の比較値 96 項目を維持する。

## 機能の選択可能状態と照会順序

2026-12-31。補助比較の Windows Server 2025 x64、英語版 26100.34034 で [02b93278](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52967299772/job/163994429797) と [55c1425a](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52968453685/job/163998257125) の `msiattrphase` 10 ケース × 28 項目が一致。各 [実測](../tests/msiattrphase/observed.txt) で W/A の序数は 62/61、マスクはともに 14、不明な機能で 1606、出力 702 のまま、レコード 2711。実測のない版に一般化しない。

手元の Linux x64 で `tools/host x86_64 && tests/installer-components && tests/com-apartments`。両 ISA の PE が通過。`msiattrphase` の [互換側](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/c222aa4be844c80fecce1b15eed484326abd47eb/tests/msiattrphase/runtime.txt) は 260/280 項目一致。全ケースで最終選択が Windows では機能 2、構成要素 -1、互換側では両方 3（記録上はそれぞれ 8 を加算）。`msiattrset` でも最初の情報取得に続く初期化前の設定が 1627 となる差が残る。`msivalid` の 10 条件は Linux x64 上で両 PE の 310 項目が一致。マウント専用の追加試験は 2 種の MSI × 作成側 2 ISA × 読む側 2 ISA、状態マスク 8 と 12、無効な引数と閉じたハンドルを検査。再生成時は `tools/msicost-probe --valid`。ARM64 ホスト用のビルドも成功。ターゲットの日本語 Windows 11 実機では未検証。

## RDP の変更範囲を追跡する費用

`55c1425a` の [Linux x86_64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52968453685/job/163998256762) と [Linux aarch64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52968453685/job/163998256983) の仮想ランナー。`tests/rdp-replay` で [セッション 30 件](traffic-55c1425a-ci.tsv) と [再生 288 件](traffic-replay-55c1425a-ci.tsv) を再検査する。入力応答は 1、2、4 セッション時の順、処理時間は同じ入力で全画面探索から範囲追跡に変えたときの 24 組の中央値。復号と圧縮の合計は独立した測定。

| ホスト | 応答 p50 ms | 応答 p95 ms | 復号 µs | 復号と圧縮 µs | 復号と圧縮の CPU µs |
|---|---|---|---|---|---|
| x64 | 3.54 / 5.77 / 9.65 | 4.46 / 7.27 / 12.69 | 55.62 → 61.62 | 339.32 → 277.42 | 342.53 → 282.59 |
| ARM64 | 4.99 / 7.00 / 11.56 | 5.89 / 8.76 / 15.00 | 113.56 → 125.99 | 637.58 → 513.42 | 641.47 → 517.22 |

復号単体は両方で増加、合計は x64 で 23 組、ARM64 で 24 組短縮した。通信モニター専用の自作画面 32 更新、同一ランナー内の比較。実機や外部ネットワーク経由の値は未測定。

`17fbee5c` の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52970599953/job/164005348449) では `aptcom` が終了 0、`winstring` が終了 12。部分文字列の末尾、範囲外、長さのオーバーフロー、解放を一緒に判定しており該当条件を特定できない。改訂版では範囲の 9 条件で各 HRESULT と出力変更を別に記録し、0 文字の事前確保を含む計 21 項目を [互換側](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/c222aa4be844c80fecce1b15eed484326abd47eb/tests/winstring/runtime.txt) で固定した。アドレスの値は出力しない。手元の両 PE は一致。比較機の再測定で各値を確認する。

## 置換と端からの削除

2026-12-31。手元 Linux x64 で `tests/com-apartments` の `winreplace` 両 PE が終了 0。API セットのインポート、両端からの削除、繰り返す文字、重なる候補、途中のゼロの置換、サロゲート対、参照元の寿命、空の検索文字列の拒否を検査。再生成時は `tools/abi-probe winreplace`。単体試験の arena で独立した逐次照合と 4,096 組を比較し、境界の目印、65,536 文字の繰り返し、展開後の長さ超過と割り当て不足も検査。nls、systems、`tests/installer-inspect`、`tests/installer-components` も成功。ARM64 用ランタイムはクロスビルド済み。`17fbee5c` の [英語版 Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52970599953/job/164005348444) は旧 `winstring` で x64 と同じ終了 12。

## WinRT のバイトバッファ

2026-12-31。手元 Linux x64、`tools/host x86_64 && tests/com-apartments`。`winbuffer` 両 PE で容量 19、論理長 6 のバッファを生成し、複数のインターフェイスで IUnknown が同一であることと、ゲストの別スレッドで更新したバイトを読み戻せることを確認。通常と `--args private` の 4 回とも終了 0、[記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/f93590b785a780f9d9ea39ed27e2134d53c376fe/tests/winbuffer/runtime.txt)は 27 項目一致。後者はランタイム専用で、初期化前、未知のクラス、2 MiB の容量要求、同時 127 個とファクトリで合計 256 インターフェイス、解放後の 8 KiB × 300 回の再利用を検査。再生成時は `tools/abi-probe winbuffer`。Windows 比較と ARM64 ホスト実行は結果待ち。

同じ実装で `tests/ole-values`、`tests/shell-state`、`tests/stream-io`、`tests/install-shortcuts`、`tests/installer-components` が成功。日本語ファイルの再読込、同時読み取り、再起動後のショートカットの名前と CP932 を検査した。ARM64 用ランタイムはクロスビルド済み。

## 文字列境界と Installer の初期選択を再照合

2026-12-31。`17fbee5c` で [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52970599953/job/164005348107) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52970599953/job/164005348410) の CI は両 PE で成功。旧版の `winstring` は比較用 Windows で終了 12。`c222aa4b` の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52971861251/job/164009561652) の出力と手元の修正後の Linux x64 で次の通り。参照ログの PE ハッシュ、終了 0、個数、ケース順を検査した。ARM64 PE の欄は x64 参照の数値との照合。

| 自作 PE | 手元の x64 PE | 手元の ARM64 PE | 確認内容 |
|---|---|---|---|
| [winstring](../tests/winstring/observed.txt) | 21/21 | 21/21 | 範囲外と桁あふれの優先順位、長さ 0 の事前確保 |
| [msiattrset](../tests/msiattrset/observed.txt) | 22/22 | 22/22 | 初期化前後の設定、情報、最終選択 |
| [msiattrphase](../tests/msiattrphase/observed.txt) | 280/280 | 280/280 | 10 条件、両序数、機能と構成要素、直前のエラー |
| [msivalid](../tests/msivalid/observed.txt) | 310/310 | 310/310 | 照会順序を変えた 10 条件と省略位置 |

前回の差を許容する比較を廃止し、`tests/installer-components` は実測の全項目と照合する。`msiattrset` は [Windows 11 ARM64 の前回の参照](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52964723307/job/163985916825) も同じ出力。手元で `tests/com-apartments`、`tests/guard-reload`、`tests/installer-choice`、`tests/install-cost-phase`、`tests/install-choice-dll`、`tests/install-target`、`tests/install-shortcuts` が成功。再生成時は `tools/abi-probe winempty`。追加の `winempty` は両 PE で同じ 21 項目、Windows 参照待ち。以上はいずれも対象の日本語版 26H2 実機と分けた結果。

## WinRT の値とインターフェイスの比較

2026-12-31。`a5dabdf0` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52973495188/job/164014952534) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52973495188/job/164014953048) で `winbuffer` の両 PE が通った。[Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52973495188/job/164014952871) で同一 SHA-256 の x64 PE が終了 0。公開インターフェイス一覧を示す 3 項目に差がある。ファクトリの件数と分類は Windows が 3 と 35、手元が 2 と 3。バッファの分類は 36 と 12。残る 24 項目は一致した。未識別の IID を憶測で追加せず、[winmeta](../tests/winmeta/client.c) で公開一覧をバイト順に出力し、列挙されたすべての IID を問い合わせ直す。

手元の Linux x86-64 で `tools/host x86_64 && tests/com-apartments` を実行。両方の自作インタープリターで [winproperty](../tests/winproperty/SHA256SUMS) は 17 個の数値・構造体などと、埋め込み NUL のある文字列を元の型で取り出せた。引数の幅、後続バイト、呼び出し元の参照の解放も検査。空値、既存オブジェクト、異なる型の取得を含む [41 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/2d59047c324b6e48082d77dbdf8bf91d610b3451/tests/winproperty/runtime.txt) は両 PE とも同じで終了 0。`winmeta` の [出力](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/2d59047c324b6e48082d77dbdf8bf91d610b3451/tests/winmeta/runtime.txt) も一致。ここでの比較対象は手元の両 PE。新規 2 件の Windows 参照、物理 ARM64、対象の日本語版は未検証。ARM64 ホスト向けはクロスビルドまで。`tests/guard-reload`、`tests/ole-values`、単体試験 systems、arena、nls も成功。

## 文字列の再測定と配列の寿命

2026-12-31。`96806a00` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52975029623/job/164020046100)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52975029623/job/164020046250) と [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52975029623/job/164020046155) は成功。Windows の `winstring`、`msiattrset`、`msiattrphase`、`msivalid` の x64 PE はそれぞれの SHA-256 と終了コードを確認し、633 項目が前節と一致した。追加の `winempty` では 3、21 番目の戻り値を修正し、手元で両 PE とも [21 項目](../tests/winempty/observed.txt) が Windows Server と一致。`tools/oci` の通常版と試験版の index.json も手元と両 Linux CI で一致した。

| OCI | SHA-256 |
|---|---|
| 通常版 | `58f6f2da431c3947bcac18352533589153fa52940896a016a3ee77df4d7ae110` |
| 試験版 | `85fbff63182f3ffa5ea30de3e97d49922767940a425a898f544e6fc316937a71` |

`2d59047c` の [Windows Server x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52976897883/job/164026273811) で `winmeta` が 8 で終了。UInt32 に対する IsNumericScalar の HRESULT、値、後続 3 バイトの一括判定のいずれかに差がある。原因はこの時点では未確定。`winmeta`、`winproperty`、`winarray` の末尾に検査した型、HRESULT が非ゼロの型、真偽値が異なる型、後続が異なる型の 4 ビットマスクと、最後の HRESULT・4 バイトの生値を出力するよう変更した。個々の試験は独立に記録し、Windows でも異常終了と出力形式違反は最終的に失敗にする。

手元の Linux x86-64、`tools/host x86_64 && tests/com-apartments`。両 PE は終了 0。配列 19 種類で入力と 2 回分の取得結果を独立に変更・解放した。`--args private` では 600 要素の途中で文字列の確保に失敗させ、その後 320 要素を取得して個別に解放。さらに 2 つの要素が同じオブジェクトを参照する配列を容量まで入れ子にして解放し、3 回繰り返した。`tests/arena.c` では内部配列を読む命令と書く命令にそれぞれアクセス違反が届くことを確認。`tests/stream-io`、`tests/guard-reload`、`tests/ole-values` と単体試験 arena、systems、nls にも成功。ARM64 ホスト版はクロスビルドと ELF 検査まで。再生成には清浄なツリーで `tools/abi-probe winarray winmeta winproperty` を使う。変更後の Windows 比較は未検証。

## 両 Windows の型判定と Linux の 4 通り

2026-12-31。`2d59047c` では [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52976897883/job/164026273519) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52976897883/job/164026273940) の両方で `tests/com-apartments` の両 PE が成功。[Windows 11 ARM64 25H2、26200.10251、en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52976897883/job/164026273841) も `winstring` と Installer の 633 項目は同じだったが、続く `winmeta` は Windows Server x64 と同じく 8 で終了。この版の Windows ジョブは両方とも不合格。

手元の Linux x86-64 上では `tools/host x86_64 && tests/com-apartments`。追加の [winref](../tests/winref/SHA256SUMS) は両 PE とも終了 0。Int32、Rect、String と各配列について別の型を拒否し、IUnknown の同一性を維持して元の参照を解放後も取得できた。ゲストに書いた GUID は本体の定数表とは独立している。[winnum](../tests/winnum/client.c) は 9 種類を相互に取得する 81 組と、整数の境界、丸め、無限大、非数、Char16、Boolean、文字列など 29 件。1 件ごとに HRESULT、64 ビット出力領域の下位・上位 32 ビット、末尾に型判定の 6 項目を記録。両 PE は同じ 336 項目になり、初回の内訳は成功 10、未実装 94、型不一致 6。数値の変換に合格した扱いにはしない。ホスト ARM64 はクロスビルド。追加 2 件の Windows 参照と日本語ビルドは未検証。

`96806a00` を別に展開して `tests/traffic-sessions`、`tests/pod-traffic` と `tests/pod-traffic --rdp` も成功した。2 つの作業領域で同じ名前のイベントとポートを使う自作 PE の組を同時に動かした。切断前後でカウンターは別々に変わり、保存領域は不変。相手の接続コードと保存領域を拒否し、保存領域の再開時に CPU の組を入れ替えても成功した。Pod 設定から取り出したコマンドを手元で実行した結果で、Kubernetes や外部からの隔離試験は残る。

## WinRT の数値、クラス名とバッファの寿命

2026-12-31。英語版 Windows Server 2025 x64 24H2、26100.34034 の [f93590b7](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52978495816/job/164031554513) と [b02da5e8](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52979973979/job/164036462699) で SHA-256 と終了 0 を確認した。手元の Linux x86-64 では `tools/host x86_64 && tests/com-apartments` で x64 と ARM64 の両 PE を解釈実行。各行で参照記録と一致した。ARM64 PE は別ハッシュで、ここで照合した Windows の記録は x64 版に限る。

| 試験 | 比較した項目数 | 確認内容 |
|---|---:|---|
| [winproperty](../tests/winproperty/observed.txt) | 47 | 空の値、null の Inspectable、フラグの書き込み幅 |
| [winarray](../tests/winarray/observed.txt) | 23 | 空の配列、値と文字列の複製 |
| [winmeta](../tests/winmeta/observed.txt) | 32 | インターフェイスの順序、弱い参照の有無、クラス名の比較 |
| [winref](../tests/winref/observed.txt) | 16 | Int32 の単体と配列の型名、異なる型の照会 |
| [winnum](../tests/winnum/observed-x86_64.txt) | 336 | 数値 9 型の相互取得と境界値。110 件の戻り値と出力 8 バイト、フラグ 6 項目 |

`winnum` は成功 39 件、オーバーフロー 65 件、型不一致 6 件。初版の変換では 25 件の戻り値が異なり、失敗時の書き込みを含めると 71 件で相違した。精度を失う変換と失敗時の初期化を修正した。[単体試験](../tests/numberbox.c) は 8 ビット、16 ビットの全入力、32 ビット、64 ビットの境界付近の整数を 7 種の整数に変換し（重複を含め 930,048 回）、128 ビット演算で別に計算した結果と照合。浮動小数点の精度、非数、無限大とゲストの状態保存も両命令セットの設定で確認。

[winmemory](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/53598df985d181246c3d47d6579b2dad1ed00103/tests/winmemory/runtime.txt) の 28 項目と [winweak](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/53598df985d181246c3d47d6579b2dad1ed00103/tests/winweak/runtime.txt) の 17 項目は手元の両 PE で一致。共有した内容の変更、独立したコピー、二重の Close、弱い参照が 600 回の再割り当て中に別の値を指さないことを確認。`winbuffer` は以前の x64 PE の Windows 記録 27 項目に一致し、実装固有の上限試験を更新した。新しい PE の Windows 実行、日本語の対象ビルドと物理機は未検証。`b02da5e8` の [Linux x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52979973979/job/164036462780) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52979973979/job/164036462399) の CI は両方成功した。

## MemoryBuffer の通知、解除と解放

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/com-apartments`。[winclose](../tests/winclose/SHA256SUMS) は実装前の両 PE とも登録時に終了 30。追加後は両方が終了 0 となり [38 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/ad054319118412b6d47da106086da975686f8ab9/tests/winclose/runtime.txt) が一致した。親を閉じる前に解除した 2 番は呼ばれず、通知時に送信元の一致、ゲストのスレッド、保持中の参照と内容を確認した。実装固有の [winrevoke](../tests/winrevoke/client.c) は登録枠を使い切った後の回復と古い登録番号の無効化を確認。通知中の解除と最後の参照の解放を交互に計 100 回試し、開始前後に 256 枠ずつ利用できた。こちらは参照 Windows の合否に含めない。通知順の Windows 照合は未実施。

## WinRT の終了状態とスレッド名

2026-12-31。`53598df9` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52984225357/job/164050610147) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52984225357/job/164050610527) は成功した。[英語版 Windows Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52984225357/job/164050610483) は後続の一時ファイル削除で失敗した。それより前に SHA-256 と終了 0 を確認できた PE ごとに比較した。削除失敗は別の記録試験で、保持していたプロセスは特定していない。共有違反の再試行と、開いている間は削除できず解放後は削除できることを検査する試験を追加した。

手元の Linux x86-64 で `tools/host x86_64 && tests/com-apartments && tests/thread-copies && tests/lookup-faults`。[winweak](../tests/winweak/observed.txt) 17 項目、[winbuffer](../tests/winbuffer/observed.txt) 27 項目は一致。[winmemory](../tests/winmemory/observed.txt) は 7 項目の差を修正後、両 PE で 28 項目すべてが x64 の Windows 記録と一致した。閉じた参照の容量とポインター取得は成功して 0 と null を返す。親を閉じても新しい参照とコピーの作成は成功。閉じる前のコピーは容量 19 で内容も複製され、長さは 0 だった。[winagain](../tests/winagain/observed.txt) は閉じた後に得た参照、容量 0 とコピー先の状態まで 79 項目を追加で記録した。

[threadnames](../tests/threadnames/SHA256SUMS) は実装前の両 PE で GetThreadDescription のインポートに失敗し終了 255。実装後は両方が終了 0、[36 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/b3e7c956d374e8378679b0c9e282440d8d3f76b5/tests/threadnames/runtime.txt) が一致。作成停止中の設定、日本語と補助文字、読み書き別の権限、終了後の別ハンドルと独立したコピーを確認。[単体試験](../tests/localwait.c) ではメモリ上限 16 バイトでの失敗・回復、32,766 コード単位の保存、1 単位長い場合の拒否と解放を確認。新しい 2 本の Windows 比較、物理機と日本語版は未検証。

## 両 CPU のコンソールと Windows の通知順

2026-12-31。`96806a00` の [4 ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52975029623) が成功。[Linux の 352 件](console-96806a00-linux.tsv) と [Windows の 104 件](console-96806a00-windows.tsv) を `tools/console-summary "$(git rev-parse 96806a00)" docs/console-96806a00-{linux,windows}.tsv` で検査。`tools/ci-log 52975029623` を `tools/compare` で照合し、208 組が一致した。時刻は起動を含むコンソール 1 回分。ピーク RSS は各組の最大。両 Linux は CI の仮想環境、Windows は英語版の補助比較。

| Linux | PE | 件数 | 時間の中央値 (ms) | CPU 時間の中央値 (µs) | ピーク RSS (KiB) |
|---|---|---:|---:|---:|---:|
| x86-64 | x64 | 88 | 1.150 | 1270 | 1384 |
| x86-64 | ARM64 | 88 | 1.116 | 1245.5 | 1336 |
| ARM64 | x64 | 88 | 1.198 | 1276 | 1528 |
| ARM64 | ARM64 | 88 | 1.186 | 1268.5 | 1472 |

`a5dabdf0` の旧版 winbuffer は [英語版 Windows 11 ARM64 25H2、26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52973495188/job/164014953022) と [英語版 Server 2025 x64、26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52973495188/job/164014952871) の両方で終了 0。ハッシュを照合した同じ各 PE を手元で実行し 27 項目が一致した。

[ad054319 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52986888323/job/164059499418) と [b3e7c956 の同環境](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52988500222/job/164064869372) は成功。参照を閉じる順序を変更したところ [winclose](../tests/winclose/observed.txt) の 38 項目が手元の両 PE で一致。親だけを閉じても通知されず、各参照の Close または最終解放で通知され、元のデータは読み取れなかった。各通知の呼び出し中には送信元と登録側が生存していた。自作の再入試験には最終解放中に送信元を保持し直す場合も追加。さらに [winagain](../tests/winagain/observed.txt) 79 項目、[threadnames](../tests/threadnames/observed.txt) は HRESULT の修正後に 36 項目が一致。一時ファイルの共有違反試験を含む参照ジョブも完了した。

`tools/host x86_64 && tests/thread-copies && tests/com-apartments`。同じプロセスで [OpenThread](../tests/threadopen/client.c) を呼ぶ両 PE は実装前にインポートで終了 255、実装後は終了 0 で [26 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/9f91b669cea249c7190a18e89ad805b240cacad4/tests/threadopen/runtime.txt) が一致。元のハンドルを閉じた後も再開、待機、終了値 67 の取得ができた。待機権限なしの待機は失敗。Windows での新規 PE、日本語の対象版とベアメタルは未検証。

## スタックの復帰と Windows での比較

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tools/unit && tests/thread-stacks && tests/thread-copies && tests/com-apartments && tests/lookup-faults`。単体試験 73 組が完了。`tools/host aarch64` はクロスビルド。両 CPU のベアメタルと Windows 11 26H2 日本語は未検証。

- [stackrequest](../tests/stackrequest/client.c) は保証量の設定、減量、範囲外、子スレッドとの独立性を確認した。実装前はインポート解決時に終了 255、実装後の両 PE は終了 0、[83 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/2f9ab65352f6d334e524ae7c9e40bd15cc905177/tests/stackrequest/runtime.txt) が一致。[stacktrap](../tests/stacktrap/client.c) は復帰処理の実装後、メインと別途 128 KiB を予約した子で各 2 回、両 PE 合計 8 回の例外を処理した。Windows での例外復帰は未検証。
- [9f91b669 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52990917613/job/164073045594) は要求権限ゼロの OpenThread が失敗し、最終エラーは 5。修正後の両 PE で [26 項目](../tests/threadopen/observed.txt) が一致。同コミットの両 Linux CI は `96806a00` の TSV の一覧登録漏れで停止。登録後に `tests/console-records` が手元で完了した。
- `b02da5e8` の [Windows 11 ARM64 25H2](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52979973979/job/164036462885) と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52979973979/job/164036462699) の英語版で winnum の SHA-256 と終了 0 を確認。[ARM64](../tests/winnum/observed-aarch64.txt) は成功 42、範囲外 62、型不一致 6。[x64](../tests/winnum/observed-x86_64.txt) はそれぞれ 39、65、6。両者で異なったのは Int64 と UInt64 の最大値から Double への取得、Double の 2 の 64 乗から UInt64 への取得。手元で各 336 項目が対応する Windows と一致した。追加の [winround](../tests/winround/client.c) は上限の前後など 41 例を記録。Windows 参照は未検証。

## 仮想スレッド別の時刻と CPU 使用量

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/thread-copies && tests/process-access && tests/many-waiters && tests/native-clock`。ARM64 向けは `tools/host aarch64` まで実行。

- [threadtime](../tests/threadtime/client.c) の両 PE は `2f9ab653` で GetThreadTimes 未解決のため終了 255。実装後は終了 0 で疑似・実・照会専用ハンドル、作成時刻、終了後の安定性、権限とエラーの [47 項目](../tests/threadtime/observed.txt) が一致。
- [threadburn](../tests/threadburn/client.c) を `build/inchiki --startup-slices 8 tests/threadburn/x86_64.exe` と `aarch64.exe` で各 12 回実行。24 回とも計算したスレッドの CPU 時間が増え、停止・終了中の対象は変わらなかった。切り替えのない場合と、サンプルが一時的に下がった場合の差分も単体試験で検査。Windows での新規比較、物理ホストと日本語対象版は未検証。

## Windows での再照合とコンソールの領域操作

2026-12-31。`2f9ab653` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52994880678/job/164086394544) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52994880678/job/164086394522) は CI の仮想環境で、両 PE の反復スタック例外、数値、スレッド、過去の計測記録の検査が成功。[Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52994880678/job/164086394818) では [winround](../tests/winround/observed-x86_64.txt) 129 項目が一致。`SetThreadStackGuarantee` への過大要求は失敗時にも変更前の値を返した。修正後、手元の両 PE は [stackrequest](../tests/stackrequest/observed.txt) の 83 項目と一致。

[53598df9 の Windows 11 ARM64 25H2 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52984225357/job/164050610733) は成功。WinRT のバッファ、弱い参照、型付きの値など 8 本でハッシュ、終了 0、計 526 項目を照合した。いずれも英語版での補助比較。

手元の Linux x86-64 で `tools/host x86_64 && tests/console-screen && tests/thread-stacks && tests/com-apartments`。実装前の [screenarea](../tests/screenarea/client.c) は FillConsoleOutputAttribute、[screenshift](../tests/screenshift/client.c) は ScrollConsoleScreenBufferW の未解決で終了 255。実装後は両 PE とも終了 0。非アクティブ画面で [74 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/df76026a6ade1890f3eb446eb9d68063b587c810/tests/screenarea/runtime.txt) と [6 通りの移動後の文字と色](../tests/screenshift/observed.txt) が一致。単体試験では切り取り 3,375 通りと行の折り返しをまたぐ移動 165 通りを別の計算で検査した。新規コンソール PE の Windows 参照、日本語対象版、ベアメタルは未検証。

## 文字コード、タイトルと画面外の領域

2026-12-31。[Server 2025 x64 のスレッド時刻](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52996798716/job/164092812932) は [47 項目](../tests/threadtime/observed.txt) が一致。[同 OS の領域試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52998135534/job/164097269631) で移動 6 通り、スタックの保証量 83 項目、数値 129 項目も一致。screenarea は 74 項目中 73 項目が一致。右下の外から読むと戻り値は Windows が 0、手元が 1。エラー番号と矩形の各辺を切り分けるため [screenedge](../tests/screenedge/client.c) で読み書き 7 通りずつを追加した。

手元の Linux x86-64 で `tools/host x86_64 && tests/console-screen && tests/thread-copies`。実装前は FillConsoleOutputCharacterA と GetConsoleOriginalTitleA の未解決で終了 255。実装後は両 PE が終了 0。[screenbytes](../tests/screenbytes/client.c) で「日本ｱZ」を [932](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/e55642ad4e0b4a09acd5cf39520d9d3c66e1b322/tests/screenbytes/runtime-932.txt) と [65001](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/e55642ad4e0b4a09acd5cf39520d9d3c66e1b322/tests/screenbytes/runtime-65001.txt) で読み書きし各 72 項目を検査した。`build/inchiki --process-args 1 inchiki-utf8 --session tests/screenbytes/{x86_64,aarch64}.exe` と指定を 2 に変えた場合の両方で、書き込んだ 6 バイトと 10 バイトを同時に記録。[consoletitle](../tests/consoletitle/client.c) は「受信箱」「発送先」、起動時の値、切り詰め、失敗後の値、参加者を入れ替えて検査した。Linux ARM64 向けはクロスビルドまで。追加試験の Windows での照合は未完了。

`df76026a` の配布物を別の作業ツリーで作成。`tools/rdp-package`、`tools/oci` と `tests/traffic-sessions`、`tests/pod-traffic`、`tests/pod-traffic --rdp` を手元で検査した。同時 2 セッションの再接続と再起動、PE の入れ替え、別セッションの接続コードと保存領域の拒否は成功。Kubernetes 実機と顧客間の隔離全体は未検証。

## キャレットと画面転送

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/caret-screen`。[caret](../tests/caret/client.c) の x64・ARM64 は実装前は CreateCaret 未解決で終了 255。実装後は両方が終了 0 となり [155 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/f0a1f4e4052422fe1b49f3b4221211e30ee17b0a/tests/caret/runtime.txt) が一致。新規 API の Windows 参照は未完了。

[caretframe](../tests/caretframe/client.c) の x64 と ARM64 を同時に起動。指定順を交換し、`--workspace`、`--workspace-rows`、`--workspace-720-rows` で各 22 フレーム、計 132 フレームを [外部の検査プログラム](../tests/caret-rgb.c) で照合した。ウィンドウごとに 80 × 44 画素を検査。通常色、反転、上下左右の切り取り、非表示、置き換え、破棄後の表示を確認した。単体試験では別のウィンドウからの更新を拒否。親を停止したときの消し忘れを修正し、復帰後の再表示も確認した。

[Windows 11 ARM64 25H2 26200.10251 英語版](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52986888323/job/164059499571) で winclose、winmemory、winweak、winbuffer、winnum、winarray、winref、winmeta、winproperty、winempty、winstring の 11 本のハッシュと終了 0 を確認。出力 606 項目は手元の試験記録に一致した。`df76026a` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52998135534/job/164097269697) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52998135534/job/164097269687) はともに成功。OCI の index.json は通常版 `fcde3f5bd1db34ffbfa68ecfad467faa32991818a2fec022e1c3762d159c2af7`、試験版 `8a52b37627d5051913c21eac38a2b6823502d110098b8d05df3bd3bef406c527` で手元と一致。これらの CI はすべて仮想環境で、日本語対象版と物理ホストは未検証。

## 親子の描画、文字数とセル数

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/caret-screen && tests/console-screen`。[caretchild](../tests/caretchild/client.c) は実装前は両 PE とも最初の子に対する作成が失敗。修正後は [140 項目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/blob/eff6cf218717ffb977ec32e630604b778d3d8d17/tests/caretchild/runtime.txt) が一致。`build/inchiki --args inchiki-frames --process-args 2 inchiki-frames --workspace-rows tests/caretchild/{x86_64,aarch64}.exe` の両プロセスで二段の子を移動、非表示、再表示し、子と親の破棄後も検査した。2 順序と 3 種類の転送で子の 120 フレーム、従来の最上位の 132 フレームを確認した。

`e55642ad` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53000675914/job/164105786594)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53000675914/job/164105787123) は成功。[Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53000675914/job/164105787023) と手元の差を修正後、[screenarea](../tests/screenarea/observed.txt) 74 項目、[screenedge](../tests/screenedge/observed.txt) 98 項目、[screenbytes の UTF-8](../tests/screenbytes/observed-65001.txt) 72 項目が一致。例えば「日本ｱZ」は 6 セルで文字の読み出しは 4 文字。属性は 6 セル分を取得した。出力コードページ 932 の読み出し、[screenrange](../tests/screenrange/client.c) の短い領域 7 通りと子の試験は Windows 未照合。日本語対象版、Linux 実機は未検証。

2026-12-31。手元の Linux x86-64 で `tools/host x86_64 && tests/key-input && tests/ime-query && tests/caret-screen`。新規 API 追加前は [keyconvert](../tests/keyconvert/client.c)、[keywhere](../tests/keywhere/client.c) の両 PE が 255 で停止。追加後は 127 項目と配列依存の 21 項目で両 PE の出力が一致。[keyround](../tests/keyround/client.c) は印字可能な ASCII 95 文字と Ctrl＋英字 26 通りでキー・文字変換とメッセージを確認し、別スレッドのキーとキャレット状態を検査。ARM64 ホスト版はクロスビルド。日本語 Windows 11 と実機は未検証。

`f0a1f4e4` の [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53002238027/job/164111044048) と [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53002238027/job/164111044200) は成功。[Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53002238027/job/164111043926) ではキャレット破棄後にも最後の位置が残り、表示の重複要求も成功した。この挙動をキューに反映し、手元で [155 項目](../tests/caret/observed.txt) が一致。

`2f9ab653` の [英語 Windows 11 ARM64 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52994880678/job/164086394095) は threadnames、winround、stackrequest、threadopen の出力が一致した後、RDP 接続の検査で失敗した。TLS 1.2 側で TCP 到達記録が残らず原因は未確定。補助試験で子プロセスの起動、標準入力、終了を別々に記録するよう変更した。手元の `tests/rdp/observer.cjs --self` では TLS 1.2 と 1.3 の合成入力を確認。標準クライアントでのデスクトップ操作は未検証。

2026-12-31。`80d39271` の Linux x86-64 で単体試験 73 件を通過。`eff6cf21` の [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53003715307/job/164116033348) と照合し、[子のキャレット](../tests/caretchild/observed.txt) 140 項目は一致。screenrange は範囲外に全角文字の片側があるときの出力に差があった。修正後、手元で `tests/console-screen` の x64、ARM64 両 PE が [UTF-8 の 113 項目](../tests/screenrange/observed-65001.txt) と一致。CP932 の 113 項目は手元の両 PE 間で一致、Windows 未照合。

`tests/key-input` で [keypairs](../tests/keypairs/client.c) の 24 か所のスキャン位置とキー、通常と Shift の変換を記録した。`build/inchiki --keyboard 106 tests/keypairs/aarch64.exe` は実装前は 255 で停止。実装後は両 PE で [101](../tests/keypairs/runtime-101.txt) と [106](../tests/keypairs/runtime-106.txt) の計 2 設定それぞれ 98 項目、keyround の 95 文字と Ctrl＋英字 26 通りも合格。重複と不正指定を拒否。`tests/rdp/frames.cjs` でリモート入力側の数字と記号を同じ記録に照合。仮想キーを割り当てていない位置と 101 での追加キー 0x56 は照合対象外。日本語版での実測とベアメタルは未検証。

`eff6cf21` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53003715307/job/164116033306) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53003715307/job/164116033124) はともに成功。仮想環境の結果。

2026-12-31。`df132f9e` の手元で `tests/rdp-check` も完走。自作クライアントで保存・再起動・再接続を含む。`80d39271` の [英語 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53005699146/job/164122719197) で [keyconvert](../tests/keyconvert/observed.txt) を比較。ToAscii の上位バイトと ToUnicode の残り領域を修正後、手元の Linux x86-64 上の両 PE が 127 項目で一致。keywhere は 21 項目中 3 項目が言語設定により異なる（英語 0409 と日本語 0411）。[keyextent](../tests/keyextent/client.c) は 1、3、6 単位の領域とキー解放時の出力を別に検査する。

`tools/host x86_64 && tests/caret-screen && tests/key-input`。[editcaret](../tests/editcaret/client.c) は実装前はフォーカスを取得しても所有者が空。修正後は [146 項目](../tests/editcaret/runtime.txt) が両 PE 間で一致。[editbeam](../tests/editbeam/client.c) は単一行と複数行で実際の画素、二重非表示、復元、破棄を確認。ARM64 PE の窓は x=550 に置くため、既定の小さい画面では画素照会が失敗した。`--monitor 1024x768 --font fonts/IB16.ibf` の単独実行と `--font fonts/IB16.ibf --workspace-rows` の両起動順で成功。`tests/native-entrypoints` の EDIT 2 グループ、`tests/multiline-edit`、`tests/common-dialog`、`tests/ime-query` も手元で成功。日本語版と物理 ARM64 は未検証。

2026-12-31。`80d39271` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53005699146/job/164122719206)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53005699146/job/164122718843)、`df132f9e` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53006862677/job/164126619932)、[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53006862677/job/164126620186) の CI は成功。後者の [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53006862677/job/164126619633) の keypairs と手元の 101 キーは 98 項目中、言語 ID と位置 0x73 の仮想キーが異なる。英語環境の 0xc1 を日本語 106 キーの「ろ」には適用していない。

`tools/host x86_64 && tests/ime-query`。手元の Linux x86-64 で [imwrite](../tests/imwrite/client.c) が両 PE とも ImmSetCompositionStringA の未対応で 255、修正後は 0。読み「にほん」と表示「日本」、候補リスト、取消、無効な入力と上限を確認。[imappend](../tests/imappend/client.c) は WM_IME_COMPOSITION、[imcharacter](../tests/imcharacter/client.c) は WM_IME_CHAR が未対応で 255。修正後は 0。両起動順で「にほ」に N を追加して「日本」、読みを削って再入力し「今日は天気」、末尾の N は確定時に「ん」になった。[imlimit](../tests/imlimit/client.c) で通知キューが 1 枠だけ空いているときに候補の状態が保たれること、別スレッドによる変更が失敗することを確認。[imansi](../tests/imansi/client.c) で「日」を 0x93fa の 1 通知、通常の文字入力では 0x93 と 0xfa の 2 通知として確認した。自作 IME の試験で、日本語 Windows 11 の参照結果は未取得。

2026-12-31。`tools/host x86_64 && tests/ime-query && tests/key-input && tests/caret-screen`。手元の Linux x86-64 では [imclause](../tests/imclause/client.c) が修正前は両 PE で終了 13、修正後は 0。「今日は天気」の変換対象を「天気」に移し、先頭に戻して読みを「きょ／うは／てんき」に変更。表示が「きょうは天気」に変わり、CP932 の位置を指定して「今日は天気」に復帰した。2 バイトの途中、不均一な属性、2 境界の同時変更、読みと表示の矛盾は拒否された。

`0b9dc919` の [Windows Server 2025 x64 英語版](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53008481440/job/164132087954) と比較した。[keyextent](../tests/keyextent/observed.txt) の 60 項目は出力末尾の修正後に両 PE と一致。新しい [keyround](../tests/keyround/client.c) は旧実装の終了 13 から 0 になった。[editcaret](../tests/editcaret/client.c) は 146 項目中 145 件一致。フォーカス解除後の縦座標に差があり、[editorigin](../tests/editorigin/client.c) に高さと枠の有無を分けた観測を追加。日本語版 Windows 11 での照合は未実施。

2026-12-31。[df76026a の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52998135534) の 4 ジョブが完了。[Linux の 352 件](console-df76026a-linux.tsv) と [Windows の 104 件](console-df76026a-windows.tsv) を `tools/console-summary df76026a6ade1890f3eb446eb9d68063b587c810 docs/console-df76026a-{linux,windows}.tsv` で再検査。Linux の各セルは 88 件、標準出力と終了コードの対照は 208 組一致。CI 仮想ホストの各プロセスの経過時間中央値と最大 RSS を示す。

| Linux ホスト | Windows PE | 経過時間中央値 ms | 最大 RSS KiB |
|---|---|---:|---:|
| x86-64 | AMD64 | 1.076240 | 1628 |
| x86-64 | ARM64 | 1.049430 | 1628 |
| ARM64 | AMD64 | 1.272986 | 1496 |
| ARM64 | ARM64 | 1.264029 | 1472 |

実行方式は全件自作インタープリター。Windows の補助対照は英語版 Server 2025 x64 と Windows 11 ARM64 25H2。物理ホストの記録と日本語版 26H2 の結果はない。

`tools/host x86_64 && tests/ime-query && tests/caret-screen`。手元の Linux x86-64 で [imfull](../tests/imfull/client.c) が両 PE とも終了 9、投稿上限の変更後は 0。64 文字の順序、空き不足時に文字が一部だけ届かないこと、再試行を確認。[imform](../tests/imform/client.c) は未対応の ImmGetCandidateWindow で 255 から 0。位置の取得・更新、未実装のモードと通知枠不足のエラーを確認した。[impaint](../tests/impaint/client.c) は位置未反映で 12、描画の実装後は 0。単一行・複数行で変換位置、候補の選択色、除外領域の上下への移動、非表示、カタカナへの確定を確認。別々の起動と両 PE 同居の両順序で成功した。

[bdf2459a の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53010084195/job/164137447436) は [imcharacter](../tests/imcharacter/observed.txt) の lParam 4 項目が異なった。修正後は 33 項目一致し、両 PE で更新した imansi も終了 5 から 0。[07245ac4 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53011224343/job/164141278006) でも同じ参照値。editorigin では単一行の枠なしの縦位置は高さによらず 0、枠ありは 2。行の配置、左右の余白と枠の差を切り分けるため [editpadbox](../tests/editpadbox/client.c) を追加した。

`07245ac4` の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53011224343/job/164141278301) は成功。[Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53011224343/job/164141277677) は RDP で付箋の spread 画面を待っている間に接続が終了。手元の x86-64 では `tests/rdp-check` 内の sticky 単独起動を 15 回通過。次に前の窓を選択した時点の比較を追加し、元の連続操作も残して 5 回成功。失敗時の最終画面を自作試験画像のハッシュと照合するようにした。原因未確定。

### 単一行 EDIT の参照値と画面の回帰試験

[a7b0ea0d の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53014731031/job/164152985050)（26100.34034、英語）で取得した editcaret 146、editorigin 84、editpadbox 120 項目を PE の SHA-256 と終了値付きで確認した。手元の Linux x86-64 で `tools/host x86_64 && tests/caret-screen && tests/ime-query` を実行。変更後は x64、ARM64 の各 PE とも計 350 項目一致。新しい editascii の 95 項目はランタイムの回帰値として別に扱う。

[bdf2459a の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53010084195/job/164137446951)（25H2、26200.10251、英語）でも editcaret 146 項目、imcharacter 33 項目を照合。日本語版の対象ビルドは未検証。a7b0ea0d の [Linux x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53014731031/job/164152984704) と [Linux ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53014731031/job/164152985189) は付箋の RDP 再試験を含め成功。前回のタイムアウト原因は未確定。

手元で変更前後の PPM を画素単位に比較。19 ファイルで重複を除く 369 画面中 358 画面、別に文机 11 画面中 8 画面で差があり、差分はすべて該当する EDIT 内に収まる。文机の 2 種類の起動経路で同一の結果を確認。初回の RDP 通し試験では文机の起動後に時間切れ。旧画面ハッシュと文字の旧座標を参照する検査を修正した。

- 文机では `tests/rdp/launch.cjs` の変換用 5 画面も旧画像と比較し、入力欄外と文字の送り位置（上へ 8 画素）を確認した。直接入力の「日本語」と変換確定が同じハッシュになった。
- 自作 MSI のメモ帳は通常版、アイコン付き版、Pod 用、再起動後の 5 ファイル 59 件を別に確認した。重複を除く 37 画面中 29 画面で差があり、5 個の入力欄の外に変化はなかった。`tests/install-application-ui` と `--icon`、`tests/pod-paper` と `--notebook` で両 ISA の起動、保存、再起動を確認。後者では 2 顧客の同時実行と別セッションへの接続拒否を確認。Pod 用の検証はローカルで構成を再現したもので、Kubernetes 実機での結果はない。
- 変更した期待値で、採取用の変更を含まない 33 通りの UI 試験を再実行し成功。`tools/profile` の `--inkpad`、`--worklog`、`--kanban`、`tools/rdp-profile` の引数なし、`--desk720`、`--notebook` も各 1・2 セッションで実行。旧画面と照合した `--notebook` は時間切れ、更新後に完走した。

共通ダイアログでさらに [共有日記](../tests/journal/frames.sha256) の `save` が旧表示と一致せず、ファイル名欄を使う 4 ファイル 61 件を再検査。55 件の新旧画像について画素ごとに比較し、変化した 36 件の差分は文書欄・ファイル名欄・所有者の入力欄のいずれかに限定された。ほかの 6 件（共有日記の初期表示 4 件と再読込後 2 件）は従来の SHA-256 と一致した。再現は `tests/common-dialog`、`tests/owned-document`、`tests/owned-document --journal`、`tests/fileselect-ui`、`tests/rdp-check`。

### キー名、テンキー、配列の省略時

手元の Linux x86-64 で `tools/host x86_64 && tests/key-input && tests/ime-query && tests/caret-screen`。101 と 106 の各配列で x64 と ARM64 の自作 PE を実行。キー名 72 件（UTF-16 の各単位を 16 進 4 桁で記録）、Backspace の容量 0～11 の 96 項目、テンキー等 24 位置の 144 項目が、各配列内で同じ出力。F1～F24 の逆変換、出力境界、未対応のキーでの失敗も確認した。特殊キー名、切り詰めとエラー値は暫定のランタイム値。ARM64 Linux 用 ELF はクロスビルドのみ。

[df132f9e の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53006862677/job/164126619633) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53006862677/job/164126619910) の英語版では、[keypairs](../tests/keypairs/client.c) の位置 `0x73` は仮想キー 193、文字なし。修正前の 101 は仮想キー 0。修正中に明示指定と既定値で出力がずれたため、引数解析後に指定なしを 101 に確定し両方で試験した。修正後、101 の 98 項目のうち 97 項目が両参照と一致し、言語 ID は参照 1033、仮想環境 1041。106 は別の位置対応を保つ。[0b9dc919 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53008481440/job/164132088118) で editcaret 146 項目、keyextent 60 項目の PE ハッシュ・出力・終了値も照合した。

`91aa6f81` の手元での `tests/rdp-check` は 24 回の再起動確認を含めて完走。文書とファイル選択の追加 4 試験も通過。配布物と OCI の SHA-256 を照合後に `tests/traffic-sessions`、`tests/pod-traffic`、`tests/pod-traffic --rdp` を実行。2 セッションのカウンター、再接続、別セッション用のコードと保存領域の拒否、再起動後の ISA 入れ替えを確認した。物理ノード間、Kubernetes クラスター、対外ネットワークは未検証。

### 大型 PE の再試験とホスト ELF の比較

手元の Linux x86-64（gVisor）で `91aa6f81` の `tools/check` は `tests/large-image` で停止。`40b80985` の `-O2` でも `tools/large-exe --args private tests/serviceimage/{ISA}.exe` の領域確保が両 ISA で失敗（ENOMEM、終了 255）。同一ソースで `-Os` に変えると `tests/large-image`、`tests/run-paged`、`tests/inspect-paged` が通った。変更後の通常ビルドでも `tests/large-image` と `tests/run-paged` を再実行した。Linux ARM64 向けはこの手元ではクロスビルドのみ。

`40b80985` の [144 回の記録](host-40b80985.tsv)。`tools/unit` の後に今回追加した `tests/host-compare >host.tsv` を実行。比較するコミットの作業ツリーで実行し、過去版にはこのスクリプトだけを持ち込む。既存の自作 PE をインタープリターで各条件 12 回、毎回実行順を入れ替え、入力、標準出力、終了コードを照合した。ホスト ELF は 2,652,064 バイトから 1,943,456 バイトに縮小。表はプロセス生成から終了までの時間、ピーク RSS、CPU 時間それぞれの中央値。各欄の左が `-O2`、右が `-Os`。並行作業と CPU 時間の計測粒度の影響がある。継続操作中のレイテンシーや全般的な高速化は未確認。

| 自作 PE | ゲスト | 経過 ms | ピーク KiB | CPU ms |
|---|---|---:|---:|---:|
| pe（Z を 128 個） | x64 | 23.80 → 20.15 | 9816 → 9288 | 30 → 25 |
| pe（同上） | ARM64 | 22.33 → 20.38 | 9986 → 9410 | 30 → 25 |
| pixelmix | x64 | 28.06 → 26.97 | 9918 → 8992 | 30 → 30 |
| pixelmix | ARM64 | 22.90 → 21.24 | 10488 → 9488 | 30 → 25 |
| lanemath | x64 | 28.94 → 24.45 | 10244 → 9256 | 30 → 30 |
| lanemath | ARM64 | 20.30 → 19.59 | 9900 → 9146 | 30 → 30 |

### 英語版でのキー名と文字境界

- [91aa6f81 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53022655401/job/164179396612)（26100.34034）で `editascii` の 95 文字の送りが一致。奇数幅の 18 文字で中央の直前の座標が異なり、丸めを修正して観測値に一致した。
- [40b80985 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53024577006/job/164185794675) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53024577006/job/164185794757)（25H2、26200.10251）で `keylabels` の 72 件が両者間で一致、終了 0。3 件の差を反映した。両ジョブとも続く旧 `keycaps` は出力先の検査で終了 3、詳細未確定。新版では正の容量での戻り値、エラー、先頭・末尾の値と F13～F24 の戻り値を記録する。容量ゼロを含む書き込み範囲の自己検査は `keyround` に残した。
- 手元で `tests/key-input`、`tests/caret-screen`、`tests/ime-query`、`tests/multiline-edit`、`tests/common-dialog`、`tests/owned-document`、`tests/japanese` が通った。参照値は最新日本語版 Windows 11 では未検証。

### 日本語入力を複数のウィンドウで使う

手元の Linux x86-64 で `tools/host x86_64 && tests/ime-query` を実行。x64 と ARM64 は共にインタープリターを使用した。`tools/host aarch64` はクロスビルドのみ。

- `imlinks` は親、子 2 個、孫、途中で追加した子の関係を 39 項目で記録。両 ISA で一致した。Windows 側は `tests/reference.ps1` で独立に採取する。英語版で IME コンテキストを作れない場合は有無の 2 項目だけを記録して区別する。日本語版の値は未検証。
- `imcontexts` は「字」と「文」を別の欄で同時に変換し、一方を取り消した後の他方の内容、変換位置、変換モード、通知先と順序を照合。取得途中の再関連付け、破棄後の識別子、参照の上限、別スレッドの拒否、子孫の一括変更の取り消しも確認した。
- `imroutes` の初版は固定デスクトップに 80×44 のウィンドウを指定して終了 3。自作アプリの寸法を既定の 160×96 に直した。1 台のデスクトップで同時にキー入力を送り、最初の欄の未確定の N をフォーカス移動で取り消し、次の欄に直接入力してからカタカナ変換を有効化。最終値「かあ」と「bカ」を両プロセスが検査する。左右を入れ替えて各 12 回、計 24 回通過。画面の画素は別途 `impaint` で検証した。
- `tests/caret-screen`、`tests/key-input`、`tests/focus-queues`、`tests/notepad`、`tests/multiline-edit`、`tests/mouse-activation`、`tests/common-dialog`、`tests/owned-document`、`tests/clipboard-formats`、`tests/japanese`、`tests/large-image` も通過。

旧 `91aa6f81` を手元で大型 PE 試験の次から再開すると `tests/runtime-libs` でも領域確保が失敗（終了 255）。`8aa148a1` の別作業ツリーと入力関連付けの変更後の双方で `tests/runtime-libs`、`tests/delay-imports`、`tests/process-libs`、`tests/large-image` が通った。`8aa148a1` の Linux 両 ISA と Windows 接続用アーカイブ、通常・試験用 OCI のハッシュを照合。`tests/traffic-sessions`、`tests/pod-traffic`、`tests/pod-traffic --rdp` で 2 セッションの独立したカウンター、再接続と他方のコード・領域の拒否を確認した。実機 Kubernetes は未検証。

### IME の列挙、無効化とキーボードの追加比較

- 手元の Linux x86-64 で `tools/host x86_64 && tests/ime-query && tests/key-input`。x64 と ARM64 の両 PE で `imenum` 28 項目、`imactive` 14 イベント、`imthread` の入れ子のコールバック、途中での削除と再作成、別スレッド・プロセス全体・終了済みスレッドの指定を検査した。`imdisable` は 6 条件（明示 ID、呼出元、プロセス全体、使用中、WM_NCCREATE、WM_CREATE）で両 ISA とも通過した。通知の比較前の `runtime.txt` は自作ランタイムの回帰試験用。
- 同じビルドで `tests/caret-screen`、`tests/large-image`、`tests/runtime-libs`、`tests/common-dialog`、`tests/owned-document`、`tests/focus-queues`、`tests/mouse-activation`、`tests/multiline-edit`、`tests/notepad`、`tests/clipboard-formats`、`tests/japanese` が完走した。手元の `tools/host aarch64` はクロスビルド。
- [8aa148a1 の英語版 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53026466723/job/164192077651)（26100.34034）で `keycaps` 112 項目、`keylabels` 72 項目、`editascii` 95 文字が一致。`keyextra` 144 項目のうち VK_SNAPSHOT からスキャンコードへの 2 通りだけ差があり、101 配列の MapVirtualKey 系の変換を 0x54 に修正した。入力の E0 37 とその逆引き、未比較の 106 配列は維持した。正の容量で測った範囲の一致であり、旧検査の終了 3 の原因は未確定。
- `8aa148a1` の [Ubuntu 24.04 x86-64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53026466723/job/164192077814) と [Ubuntu 24.04 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53026466723/job/164192077379) は成功。物理ノードは未検証。手元の `tools/cell` も 88 + 88 件を照合した。x64 PE の経過中央値 23,791,541 ns、最大ピーク RSS 10,992 KiB、ARM64 PE は 21,132,413 ns、11,136 KiB。
- [c68ed9e0 の英語版 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53028422646/job/164198568535)（26100.34034）の `imlinks` は親自身の 14、20、26 番目の値が各 2（独自 HIMC）。試作は各 1（既定 HIMC）だった。対象に親を含め、子孫の事前検査と新規ウィンドウの既定設定は保持した。`IACE_DEFAULT` と組み合わせて全体を戻した直後も照合する。同じジョブで `keyextra` の 144 項目も修正値と一致した。
- 親も含めた再試験で手元の両 ISA が 39 項目すべてに一致した。照合用スクリプトの引用符の誤りを修正し、`bash -n tests/ime-query` と `tests/ime-query`、`tests/key-input`、`tests/caret-screen`、`tests/focus-queues`、`tests/common-dialog`、`tests/owned-document`、`tests/large-image`、`tests/runtime-libs` の再実行が成功。

### 348aff14 での比較と IME 通知の再試験

- [Ubuntu x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53031219578/job/164207847446) と [Ubuntu ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53031219578/job/164207847153) で各列の同一 PE を実行。`tools/ci-log 53031219578` の記録を `tools/compare` で照合。Linux 各セル 88 件、Windows 参照各 52 件、対応する 208 組の出力と終了値が一致。CI の仮想環境。物理ノードでは未検証。
- [Windows 11 25H2 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53031219578/job/164207847603)（26200.10251）と [Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53031219578/job/164207847531)（26100.34034）はともに en-US。`imactive` の [30 項目](../tests/imactive/observed.txt)、`imenum` の [28 項目](../tests/imenum/observed.txt) が両環境で一致。変更前の互換実装は通知 0 回、Windows は有効化と解除各 5 回。参照値に個別の HWND やスレッド番号は含まない。
- 修正後、手元の Linux x86-64 で `tools/host x86_64 && tests/ime-query`。両 PE が `imactive` の全項目に一致。`imenum` は識別子 1 での戻り値とコールバックの回数、集合、順の 4 項目が相違し、残り 24 項目は一致。`imscope` と `imredirect` は試作の期待値を区別した。4 試験 × 2 ISA × 16 回の結果が安定。`tests/key-input`、`tests/focus-queues`、`tests/caret-screen`、`tests/notepad`、`tests/mouse-activation`、`tests/japanese` も通過。ARM64 向け Linux 本体はここではクロスビルドと ELF 検査のみ。日本語版 26H2 の参照実行は未検証。

### 大容量 MSI の継続試験と境界検査（2027-01-01）

- `8aa148a1` の手元の Linux x86-64（gVisor）で `tools/check` 実行中、自作 `tests/install-coupled` が拒否を期待するケースで終了 137。単独でも再現。コピーの変更だけ、または提出領域の拡大だけではキャッシュ付き反復中の 137 が残った。成功時にも仲介 CPU が 970 ms に達する試行を観測。失敗の直接原因は未確定。外部製品への適用試験は行っていない。
- 変更後は `tools/host x86_64`、`tools/unit` で作る `deploy` と `measure` を使い、`tests/install-coupled --measure` と `tests/install-coupled --measure --cache-start`。5 役の自作 PE、他方の ISA の相手、停止と再起動、164 MiB のキャッシュ全バイト、CRC、製品とサービス照合を含む。統合版 ELF `9a92e566db7b89492aa367be7fdbbb18d7a5a3f65a66ed1aaf8b257f468ed009` で通常とキャッシュ付き各 1 周に加え、両経路 × 両 ISA × 3 回の反復を通過。反復 12 件の仲介 CPU は 570〜870 ms。計測の離散化と環境の負荷があり、上限内での完了を保証しない。
- `coupled-record` はタブ区切りでコミット、ホスト ISA、ゲスト ISA、方式、MSI・遅延 EXE・サービス・標準出力各 SHA-256、終了値、CLI 経過 ns、最大 RSS KiB、CPU µs、仲介 CPU ns、ランタイム SHA-256。最後の照合まで通った場合に出力する。時間の対象は導入コマンド。初期状態の作成と検査は除く。RSS は wait4 の最大値で全プロセス同時の合計ではない。
- `tests/bytecopy.c` は両端に未マップ領域を設け、0〜128 バイト、32 通りの位置、0〜33 バイトずらした重なりの両方向、境界から 64 KiB までの長さを検査。手元の x86-64 は `-O0`、`-Os`、`-O2` で実行、ARM64 は同設定のクロスビルドと ELF 監査。`tests/isolation`、`tests/large-image`、`tests/runtime-libs`、`tests/run-paged`、`tests/ime-query`、`tests/install-scheduled`、`tests/install-start-peers`、`tests/install-cost-phase`、`tests/install-quiet` も成功した。実クラスタでの顧客隔離は未検証。

### ビット操作と可変シフトの試験（2027-01-01）

- 手元の Linux x86-64（gVisor）。旧実装が停止した ANDN、SSHL、UMULH を [bitops](../tests/bitops.c) に含めた。CPUID の上限超過を返す試験は機能追加直後に終了 30 となり、拡張葉の上限を超える場合も同じ副葉を参照するよう直した。`tools/unit` の bits、bitops、cpu、packed を個別実行し、予約形式 6 件の拒否、アドレス境界の読み取り失敗時の宛先保持、同一宛先、XZR、GS、RIP 相対を確認。BMI の 106,496 操作はホストの命令と比較。可変シフトの 76 形式 × 256 移動量 × 9 試料は独立した逐次計算と比較。ARM64 のホスト命令との比較は別の試験。
- `tools/host x86_64 && tests/pixels` で [lanebmi](../tests/lanebmi) と [laneshift](../tests/laneshift) を実行できる。各組で片方の ISA は直接命令、他方は C の等価演算。固定 1 件と PE 生成後の無作為 16 件を両 PE に共通で与える。追加で各組 65 入力（固定 1、無作為 64）を実行し、計 260 回とも独立した AWK の出力 2,944 バイトと一致、終了 0。ARM64 ホスト向け ELF は手元ではクロスビルドのみ。Windows 参照の x64 が BMI1 または BMI2 を欠く場合、lanebmi の終了 77・出力なしは未検証として区別する。

### IME の列挙と再入の追試（2027-01-01）

- [0f6b2639 の英語版 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53097776636/job/164423573537) と [5c839a12 の同じ参照試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53101320873/job/164434746264) で、各試験の PE のハッシュ、終了 0、観測値が一致。[imscope](../tests/imscope/observed.txt) は 1 を指定すると 2 回とも FALSE、コールバックなし、最終エラー 42 のまま。0xffffffff では別スレッドが生存中に 5 件、終了後は 3 件。[imredirect](../tests/imredirect/observed.txt) で従来欠けたのは再入後の解除通知と WM_SETFOCUS 各 1 件だった。
- 手元の Linux x86-64 で `tools/host x86_64 && tests/ime-query`。修正後の x64・ARM64 両 PE は imenum 28 項目、imscope 45 項目、imredirect 36 イベントと件数を含めて全項目一致。異なるスレッドのコンテキストの操作は拒否。imlife の 56 項目と imdrop の 32 イベントは試作での値。日本語版 Windows 11 の結果は未検証。
- imlife、imdrop、imredirect、imenum、imscope、imthread の各 PE を ISA ごとに 16 回反復（計 192 回）。先の結果と同じ。`tests/focus-queues`、`tests/mouse-activation`、`tests/caret-screen`、`tests/key-input`、`tests/multiline-edit`、`tests/common-dialog` も通過。共通ダイアログ経由のファイル操作は両向きの ISA の組で再起動後に UTF-16 の再読込まで検査した。

### 両 Linux CI と手元の再計測（2027-01-01）

実行環境は手元の x86-64 Linux（gVisor）、GitHub Actions の Ubuntu 24.04 VM。物理 Kubernetes と日本語版 Windows 11 26H2 は引き続き未検証。全 Linux セルで自作インタープリターを使用。各列の PE は同一 SHA-256。

[5c839a12 の 12 行](coupled-5c839a12.tsv) は `tools/host && tools/unit` の後で `tests/install-coupled --measure` と `tests/install-coupled --measure --cache-start` を実行した値。自作 MSI と承認した実行ファイルの組を固定。各行はコマンド 1 回の経過ミリ秒と最大 RSS KiB で、同時プロセスの合計メモリや製品全体の性能ではない。全 12 回の出力は `paged 144VDRLPSX`、終了 0。

| Linux 環境 | 通常 x64 | 通常 ARM64 | キャッシュあり x64 | キャッシュあり ARM64 |
|---|---:|---:|---:|---:|
| 手元 x86-64 | 2,101.5 / 32,328 | 2,058.2 / 32,448 | 3,205.6 / 32,680 | 3,839.1 / 32,164 |
| [x86-64 VM、EPYC 7763](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53101320873/job/164434746000) | 514.6 / 28,284 | 515.6 / 28,144 | 958.5 / 28,288 | 1,013.9 / 28,112 |
| [ARM64 VM、0x41 / 0xd84](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53101320873/job/164434746270) | 565.6 / 28,344 | 546.4 / 28,416 | 1,267.9 / 28,288 | 1,255.6 / 28,288 |

[照合](../tests/coupled-records) は MSI、実行する遅延 EXE とサービス、出力、ランタイムの SHA-256 を突合する。コミット、ホスト、ゲスト、ジョブ、方式の誤りや重複・欠落でも拒否。ログの CPU 時間欄は CLI が µs、仲介が ns。

[c714b1dd の 66 行](vectors-c714b1dd.tsv) は `tests/pixels --measure` の固定入力。11 組 × 2 ISA × 3 環境。`tests/vector-records` が PE・入力・出力と試験の組を再検査する。

- [x86-64 VM、EPYC 7763](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53103001945/job/164439942414) では BMI1/2 の 106,496 操作、[ARM64 VM、0x41 / 0xd49](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53103001945/job/164439942223) では AdvSIMD 73,728 操作と FPSR.QC がゲストの結果と一致。両ホストで lanebmi と laneshift の両 PE が各 17 入力を完走した。
- [英語版 Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53103001945/job/164439942447) でも同じ 2 本の x64 PE の固定入力で 2,944 バイトが全て一致、終了 0。

### IME と非同期読み取りの比較（2027-01-01）

[444a7bc2 の補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53103962648/job/164442905525) は Server 2025 x64 26100.34034 en-US、NTFS。ジョブ全体は exerrors の差で失敗。ここから個別に PE ハッシュと生の値を確認した。

- [imlife](../tests/imlife/observed.txt) では主スレッドの最初の 3 回と別スレッドの最初の 1 回にも既定の入力コンテキストがあった。[imdrop](../tests/imdrop/observed.txt) では以前の子窓が閉じたときの第 16 語が 2003。手元 Linux x86-64 の修正後、両 ISA で各 8 回、imlife・imdrop・imenum・imscope・imredirect の計 80 回が一致。
- [同じ x64 PE の完了通知](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53103001945/job/164439942447) は 25 語、上記ジョブの [即時エラー](../tests/exerrors/immediate.txt) は 18 語。後者ではコールバックを経ず 38 を返し、宛先の 85、位置 0、長さ 3 は維持。どちらも 96 語全体で照合する。手元では両 ISA で各 4 回、完了通知の記録に一致。日本語版 Windows 11 の実測は未検証。

### 論理フォント（2027-01-01）

- 手元 Linux x86-64 で `tools/host x86_64 && tests/font-check` を実行。両 ISA の [fontapi](../tests/fontapi) で直接・間接、ANSI・Unicode、選択、削除、メトリックの 76 項目が同じ。補助 Windows では、この数値列だけを採取する。日本語版 Windows 11 の値は未検証。
- [fontmap](../tests/fontmap) が全画素の色を検査してから返した 192 × 144 の画像を [独立の計算](../tests/fontpaint/expected.awk) と比較。27,648 画素すべて一致。色番号列の SHA-256 は `421ffe1d4f59b48ae5e2a2a2bea3d9e9767343a7769dcb5665307ed4d429d655`。[fontpaint](../tests/fontpaint) では生出力が 61,440 バイトで止まり、先頭 15,360 画素の一致、IPC 上限の診断と終了 255 を確認。
- [fontwindow](../tests/fontwindow) を x64 と ARM64 で同時に描画。左右を入れ替えて 6 回ずつ、12 画面で各 30,720 画素の RGB が一致。実機、リモート経由の表示、性能、他顧客からの隔離はこの試験の判定対象外。
- `tests/bitmaps`、`tests/bitmap-paint`、`tests/bitmap-rows`、`tests/caret-screen`、`tests/ime-query` と scaled、surfaces、drawlist、classunit の単体試験を通過。ARM64 用ランタイムはクロスビルドと ELF 検査まで実施。

### 変換中の書体と確定後の編集（2027-01-01）

- 854ce5d6 は [imfont](../tests/imfont) の両 ISA で ImmGetCompositionFontA が未対応と診断し終了 255。修正後は手元の Linux x86-64 で同じ PE が終了 0。設定前、同値の再設定、送信時点、通知内の再取得、別 HIMC の値を含む [42 項目](../tests/imfont/runtime.txt) は両者で一致。補助 Windows と日本語版 Windows 11 の比較は未検証。
- [imfontjp](../tests/imfontjp) で日本語の CP932 と UTF-16、短い不正列、設定元の変更、入れ子の通知、HIMC の差し替えと再使用を検査。[imfontedit](../tests/imfontedit) は単一行、複数行、伏せ字で、設定中の 24 → 18 画素と確定後の 16 画素、送り幅、強制位置、領域の端と表示色を照合。`tests/ime-query` の後にも両 ISA と混在画面の両順を 4 回ずつ反復して一致。
- `tests/font-check`、`tests/focus-queues`、`tests/caret-screen`、`tests/multiline-edit`、`tests/key-input`、単体試験 scaled、surfaces、drawlist、classunit も通過。Linux ARM64 用はクロスビルドと静的 ELF 検査。物理ホストの測定には含めない。

### 日本語の文字幅と追加の比較（2027-01-01）

- 手元 Linux x86-64 の `tools/host x86_64 && tests/font-check` で両 ISA の [fontfit](../tests/fontfit) は 74 項目が一致。[fontfitjp](../tests/fontfitjp) で「A日本B」の高さ 16、17、64 の各文字列を幅 0 から全長 + 1 まで計 176 通り検査。CP932 の 512 バイトの行は全幅 4,096 画素、幅 4,095 に 510 バイトが収まる。UTF-16 補助文字の途中では切らず、未収録字形の表示を診断。末端の不完全な文字の失敗時には出力を維持する。
- [fontwidth](../tests/fontwidth) は 1、16、17、64 画素の書体で単精度と整数の幅を比較し、署名の 24 バイト、256 個の一括取得、引数エラーも検査した。`tests/ime-query`、`tests/display-modes`、`tests/bitmap-paint`、`tests/bitmap-rows`、`tests/caret-screen` と単体試験 scaled、surfaces、drawlist、classunit が通過。ARM64 ホストはクロスビルドと ELF 検査。
- 854ce5d6 の [Linux x86-64 VM](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53107094620/job/164452622954)・[ARM64 VM](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53107094620/job/164452623211) とも、両 PE の 27,648 画素、上限停止と混在画面の両順が一致。[Server 2025 x64 26100.34034 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53107094620/job/164452623193) では [fontapi の記録](../tests/fontapi/server.txt) の第 75 項目だけが手元と異なった。GetTextFaceA の必要数と実際の戻り値の関係を [fontface](../tests/fontface) で 6 容量、両文字形式に分けて比較する。手元の 98 項目を先に保存し、Windows の値は未確定。
- [444a7bc2 の Windows 11 ARM64 25H2 26200.10251 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53103962648/job/164442905970) では、imlife 56、imdrop 33、imenum 28、imscope 45、imredirect 37 項目が 506cc3f0 の修正後の値と一致。日本語版 26H2 および物理ホストでの測定は未検証。

### 描画先の保存と復元（2027-01-01）

- 手元 Linux x86-64 で `tools/host x86_64 && tests/dc-state`。変更前 2c208295 は両 ISA とも RestoreDC の未対応を診断して終了 255。変更後の [dcsave](../tests/dcsave) は正負の保存番号、画像の内容、ブラシ原点、選択したオブジェクト等の [37 項目](../tests/dcsave/runtime.txt) が一致。
- [dcstack](../tests/dcstack) は 2 つの DC で合計 64 段の上限に達し、片方だけの復元、破棄、作成スレッド終了後に再度 64 段まで保存。範囲外の番号、古いハンドル、まだ保存されているビットマップの別 DC への選択を拒否。[dcpaint](../tests/dcpaint) は更新対象から外した矩形を保ち、デスクトップ情報用 DC への描画を拒否した。左右の ISA を交替し両順で 30,720 画素を比較。さらに全試験を 8 回繰り返して一致。
- font-check、ime-query、bitmaps、display-modes、bitmap-paint、bitmap-rows、caret-screen と単体試験 scaled、surfaces、drawlist、classunit、groupdesk を通過。ARM64 ホスト用はクロスビルドと ELF 検査。Windows 参照環境と物理ホストの一致は未検証。

### 作業日誌を含む 6 種類のデスクトップ計測（2027-01-01）

[5c839a12 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53101320873) と同じ版の手元の `tools/check` は成功。集計ツールの変更をこの版に適用し、`tools/ci-log 53101320873 | tools/collect` と `tools/summary build/report` でコンソール 632 件とデスクトップ 180 件を照合。作業日誌の行だけを以下に示す。接続・切断待機の CPU などは `worklog-profile-{local,ci}.tsv` に保存する。RSS は操作時の標本で、PSS は取得できず空欄。すべて Linux の開発環境または仮想ランナーでの値。物理ホスト、外部回線、顧客アプリの値は未測定。

| 環境 | 同時数 | 起動 ms | RSS / PSS KiB | 操作 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 74.670 | 34544 /  | 23.512 / 55.747 | 2.322 |
| 手元 x86-64 | 2 | 82.084 | 75256 /  | 28.073 / 64.732 | 4.078 |
| CI x86-64 | 1 | 13.556 | 11888 /  | 3.555 / 4.630 | 0.493 |
| CI x86-64 | 2 | 16.936 | 23856 /  | 5.359 / 6.363 | 0.916 |
| CI ARM64 | 1 | 8.914 | 11904 /  | 2.093 / 2.470 | 0.489 |
| CI ARM64 | 2 | 10.169 | 23808 /  | 2.833 / 3.675 | 0.894 |

`tests/profile-records` は履歴の読み取り、再接続より前の順序の入れ替え、混在したコミットやジョブ、片側と両側の表の欠落、列やハッシュの欠落を検査。合成した負例は試験ディレクトリ内だけに置く。

### 書体名の返却長と変換中の書体の初期値（2027-01-01）

[2c208295 の Windows Server 2025 x64 26100.34034 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53109243950/job/164459243083) は補助比較。x64 版 PE の SHA-256 と終了 0 を照合した。

- [fontface](../tests/fontface/server.txt) は必要量と容量 0、1、2、必要量より 1 少ない、同じ、1 多い時の比較。修正前は 98 項目のうち A の 13 項目、[fontapi](../tests/fontapi/server.txt) は 76 項目中 1 項目が相違。手元の Linux x86-64 で修正後の両 ISA とも一致。[fontfit](../tests/fontfit/runtime.txt) の 74 項目も一致。
- [imfont](../tests/imfont/server.txt) は未設定の既定コンテキストへの W と A、新規コンテキストへの W の 3 呼び出しが成功。手元ではこの 3 項目が不一致で、残り 39 項目は一致。初期値が書き込まれたかを区別するため [imfontinit](../tests/imfontinit) で両コンテキストの 50 項目を追加。実際の OS 書体名は出力しない。
- `tools/host x86_64` の後で `tests/font-check`、`tests/ime-query`、`tests/dc-state`、bitmaps、display-modes、bitmap-paint、bitmap-rows、caret-screen を通過。Linux ARM64 用はクロスビルドと ELF 検査。追加の初期値試験の Windows 側、日本語版 Windows 11 と物理ホストは未検証。

### 描画の現在位置（2027-01-01）

- 7852a0bf で [textorigin](../tests/textorigin) は両 ISA とも GetCurrentPositionEx の未対応を診断して終了 255。API 接続後に初期ビットマップへの描画失敗も再現した。手元 Linux x86-64 で修正後の `tools/host x86_64 && tests/font-check` は、現在位置・描画結果と文字幅の関係など 111 項目を両 ISA で確認。[textedge](../tests/textedge) で不正な CP932、座標の両端、未対応方向、破棄後のハンドル、失敗時の位置を検査。
- [textplace](../tests/textplace) は拡大した書体、CP932 と UTF-16、右下・中央・基線の位置合わせ、復元後に描画列を反映する操作を含む。両起動順の画面各 30,720 画素が [IB16 からの独立計算](../tests/fontpaint/expected.awk) と一致。
- [surfaces](../tests/surfaces.c) は初期画素を変更し、他 DC の不変、復元後の保持、作成者終了後の再利用時の初期化を確認。単体 scaled、drawlist、classunit、groupdesk と bitmaps、dc-state、blitting、display-modes、bitmap-paint、bitmap-rows、caret-screen、ime-query を通過。Linux ARM64 用はクロスビルドと ELF 検査。物理ホストと Windows 上の同一 PE は未検証。

### 文字間隔と矩形の描画（2027-01-01）

- c5ff11b7 は [textspace](../tests/textspace) の両 ISA で ExtTextOutA の未対応を診断し終了 255。手元 Linux x86-64 の `tools/host x86_64 && tests/font-check` で修正後の 54 項目が両 ISA で一致。
- [textgap](../tests/textgap) は CP932 と UTF-16 の「A日本B」を 2 軸の指定で配置し、個別に描いた 96 × 72 画素と比較。入力が描画先と重なる時の読み取り順序、文字列不正・桁溢れなどで画素と現在位置が不変なことも検査。[textrun](../tests/textrun) は負の字間と別々の矩形を使い、x64 と ARM64 の同時起動を両順で検査。各 30,720 画素が一致。
- [f49db4a6 の比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53110228928/job/164462286998) で [dcsave](../tests/dcsave/runtime.txt) の 37 項目が Windows Server 2025 x64 26100.34034 en-US と一致。手元の [5c839a12](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/5c839a1233ccbe2e90b2166d2a0a55c226e83550) は `tools/check` と RDP 検査 8 本を完走。`tests/rdp-package` は 21 種類の設定、6 MSI、2 DLL と両 Linux ELF、接続設定、起動と再開を検査した。
- bitmaps、dc-state、blitting、display-modes、bitmap-paint、bitmap-rows、caret-screen、ime-query を通過。Linux ARM64 用はクロスビルドと ELF 検査。ExtTextOut の Windows 比較、物理ホスト上の動作は未検証。

### コントロールで共有する書体と IME の未設定時（2027-01-01）

- [7852a0bf の Windows Server 2025 x64 26100.34034 en-US](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53111561580/job/164466455381) は初期状態で A/W どちらも書体を取得し、番兵を保持。手元の Linux x86-64 上で両 ISA の [imfont](../tests/imfont/server.txt) 42 項目が修正後に一致。[imfontinit](../tests/imfontinit) は 50 項目中、文字セット 0 と 128 の比較 8 項目だけが異なる。新しい imfontjp は旧版 64396f88 の両 ISA で終了 3、修正後は 0。
- [c5ff11b7 の補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53112309944/job/164468762979) で [textorigin](../tests/textorigin/runtime.txt) の 111 項目が一致。TA_UPDATECP と右揃え、中央揃え、座標復元を含む。日本語版 Windows 11 と物理ホストでの結果は未検証。
- `tools/host x86_64 && tests/control-font`。手元の [ctrlfont](../tests/ctrlfont) は BUTTON と STATIC で A/W 間のハンドルの引き継ぎ、切替、NULL 復帰を確認。EDIT、LISTBOX、COMBOBOX の非 NULL 指定は後続課題。[ctrltype](../tests/ctrltype) は 64 回の再割当、削除拒否、破棄と入れ子の再描画を検査。[ctrlpaint](../tests/ctrlpaint) は標準と拡大を左右上下で交換し、両起動順で 30,720 画素が一致。
- tests/native-entrypoints のうち標準コントロール、ダイアログ、A/W の転送など 209 本を両 ISA で照合。ime-query、font-check、dc-state、bitmaps、caret-screen、multiline-edit と単体 surfaces、scaled、drawlist、classunit、listunit、editunit、groupdesk に合格。ARM64 ホスト用はクロスビルドと ELF 検査。

### 一覧と選択欄の書体（2027-01-01）

- [64396f88 の補助照合](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53113108297/job/164471237996) では、Windows Server 2025 x64 と [textspace](../tests/textspace/runtime.txt) の縦横送り、クリップなど 54 項目、[textorigin](../tests/textorigin/runtime.txt) の配置 111 項目が一致。日本語版 Windows 11 は未検証。
- `tools/host x86_64 && tests/control-font`。手元の Linux x86-64 で [rowfont](../tests/rowfont) の両 ISA は修正前 71fce302 から 48 項目中 22 項目が変化。既定行高 16 から 24 への変更、11 の明示指定、再設定と NULL 復帰を確認。[rowhit](../tests/rowhit) は選択を保った表示位置調整と、意図的に画面外へ動かした時の先頭位置、行の両端、DC 使用中の拒否、削除と破棄を検査した。
- [rowpaint](../tests/rowpaint) は x64 と ARM64 を同時に起動。左右を入れ替えた両順で一覧、選択行、コンボボックス計 30,720 画素が一致。ctrlpaint を合わせると各順で 61,440 画素。標準コントロール、ダイアログなど既存 209 本ずつ、ime-query、font-check、dc-state、bitmaps、caret-screen、multiline-edit と単体 7 本にも合格。ARM64 ホスト用はクロスビルドと ELF 検査。物理 2 機の試験と日本語版 Windows 11 との比較、EDIT の書体切替が残る。

### 入力欄の書体と確定位置（2027-01-01）

- `tools/host x86_64 && tests/edit-font && tests/control-font`。Linux x86-64 で、[editfont](../tests/editfont) の 33 項目中 12 項目が 9eb3b4b8 では不一致。変更後に単一行・複数行の双方で GDI の幅、高さ、選択保持と元の書体への復帰が両 ISA で一致した。Windows の参照結果は別に収集する。
- [editfit](../tests/editfit) が SendMessageA 経由の横移動で終了 15 を再現。EM_LINESCROLL を転送し、両方向の移動、行の折り返し、タブ、右揃え、余白、取り消しと伏せ字を確認した。[editpaint](../tests/editpaint) では同じ画面に両 ISA を起動、左右を交換し、各 30,720 画素が一致。[editcompose](../tests/editcompose) は x64 の伏せ字と ARM64 の複数行で「にほん」の変換中・確定後の字幅、下線とキャレットを検査した。
- 既存の標準コントロールなど 209 本ずつ、ime-query、font-check、dc-state、bitmaps、caret-screen、multiline-edit、単体 7 本に合格。単体試験では従来どおり未収録文字の代替表示の診断あり。ARM64 ホスト用はクロスビルドと ELF 検査。日本語版 Windows 11 と物理 2 機は未検証。

### 機能の使用回数と最終利用日（2027-01-01）

- [9eb3b4b8 の Windows Server 2025 x64 での補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53115342729/job/164478230484) は [rowfont の 48 項目](../tests/rowfont/runtime.txt) が一致。[71fce302 の補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53114095237/job/164474309466) は EDIT を含む新しい [ctrlfont](../tests/ctrlfont/runtime.txt) の 56 項目と一致。日本語版 Windows 11 は未検証。
- 手元の Linux x86-64 で `tools/host x86_64 && tests/install-usage`。自作 msiclients を x64、ARM64 の順にそれぞれ別領域へ導入して媒体を取り外す。両 ISA の [更新用 PE](../tests/msiuse) と [読取用 PE](../tests/msiusage) で、未使用、別 ISA の 4 回、両 ISA 同時の 8 回追加後の 12 回を各再起動後に確認。読み取り専用、同一製品の別スコープのハッシュは不変。旧 c99f77e8 で作った保存領域 2 件も同じ推移。これらは自作プログラムによる利用履歴の検査に限る。
- [単体試験](../tests/productusage.h) で閏日と日本時間 0 時、2107 年末、回数の上限、無効な記録を検証。install-clients、install-product、install-assignment、install-application、install-choice-dll と `tools/unit` の measure を作成後の install-cache（媒体を外して再読込 8 回）に合格。ARM64 ホスト用はクロスビルドと ELF 検査。実機 2 台と Windows の登録済み製品の利用履歴との一致は未検証。

### MSI コンポーネント取得と番号指定、入力欄の追加比較（2027-01-01）

- [f35673a3 の Linux CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53117640960) は x64 と ARM64 の両方で systems が終了 254。名前での利用試験だけでは検出できなかった msi.dll の番号登録漏れを修正。新しい 2 関数と合わせて [systems](../tests/systems.c) で 147 件、最大番号 294、8 件の名前・番号対応と空き 105 を検査した。
- Linux x86-64 で `tools/host x86_64 && tests/installer-inspect && tests/remove-application && tests/install-selected-client && tests/install-usage`。自作 MSI 2 種の各 3 設定で [取得](../tests/msiprovide) と [同一プロセス内のフォルダー削除・再作成](../tests/msiprovidelive) を x64・ARM64 で検査。読取専用では不変。書込可能な領域では別 ISA の起動をまたいで Main の利用回数が 5、8 と推移。自動修復、登録済みの実製品、物理ホスト 2 台は未検証。
- [c99f77e8 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53116208287/job/164480958465) と editfont の差は 33 件中 2 件。単一行と複数行で WM_SETFONT に NULL を渡した後の 3 文字目の位置が、Windows では初期値と異なる。初期値、独自書体、SYSTEM_FONT、明示余白と解除を分ける [editreset](../tests/editreset) を追加。`tests/edit-font` で手元の両 ISA の 168 項目が一致した。差の解消と日本語版 Windows 11 での照合は未確認。

### 文書の上書き、バックアップ、別 ISA からの復元（2027-01-01）

- 手元の Linux x86-64 で `tools/host x86_64 && tests/file-identity && tests/watch-pairs`。初回は ReplaceDisk のデータを受信した後に仲介要求の振り分けで停止。明示的に通常のファイル操作と保存に接続し、[filechange](../tests/filechange) が A/W、既存バックアップの置換、共有違反、ファイル不在など 9 ケース各 5 項目で両 ISA 一致。各組はエラー、既存ハンドル、結果、一時ファイル、バックアップ。後ろ 4 欄の 4 桁は内容、ID、作成、書込の由来で、1 が元の文書、2 が一時、3 が旧バックアップ。短い値は未取得またはエラー。開いたままバックアップを省略したケースは 50。
- [filevisit](../tests/filevisit) は読取専用、共有違反、同名、未対応フラグで 3 ファイルを維持し、成功後に別プロセスで再読込。保存側と復元側それぞれ 2 ISA の全 4 通りで往復した。[watch](../tests/watch.c) では仲介側の不正長、ACL、使用中のイメージ、保護対象の拒否と 2 回の名前変更通知を検査。通常の通知ペアは起動順ごとに 4 セッション、各 12 周合格。
- file-positions、file-ranges、file-hints、large-files、dirunit、systems、contents、objects、boundary、volumeimage に合格。ARM64 ホスト用はクロスビルドと ELF 検査。物理 2 機、日本語版 Windows 11、クラスタ上の永続領域を使った復旧は未検証。

### 製品の登録区分と利用履歴の照会（2027-01-01）

- [dd62916d の比較 CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53120317312) は 4 ジョブ成功。合計計算は Linux 352 件、補助 Windows 104 件を検証し、対応する 208 組が一致。Linux の各 88 試行で経過時間中央値と最大 RSS は x64 ホストから x64 が 0.739 ms、1164 KiB、ARM64 が 0.726 ms、1120 KiB、ARM64 ホストから x64 が 1.231 ms、1248 KiB、ARM64 が 1.228 ms、1216 KiB。GitHub 仮想マシンでの計測。
- 同じ CI の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53120317312/job/164493848472) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53120317312/job/164493848109) は [未登録製品](../tests/msiuseinit) の照会が 1605 で一致。Linux x86-64 で同一の自作 PE を使い、修正前の 1603 から両 ISA で 1605 へ変化し、出力の保持を含め 6 項目が両比較先に一致した。
- `tools/host x86_64 && tests/install-usage && tests/installer-inspect`。空の登録領域、製品登録後、別 ID での照会、A/W の 4 バイト出力、ユーザー単位の照会と長さ不足を検査。両 ISA の製品を逆側の ISA から読み、マシン単位の登録でコンテキスト 4、管理対象 1、AssignmentType 1 を確認。読取専用領域のハッシュは不変。systems と deploy にも合格。管理対象の実製品、物理 2 機と日本語版 Windows 11 は未検証。

### 開いた文書の世代を別プロセスから更新（2027-01-01）

- dd62916d の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53120317312/job/164493848472) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53120317312/job/164493848109) で [filechange](../tests/filechange) の 45 項目が一致。Linux 側の差は 31、33、34 番で、旧文書を共有したままバックアップなしで置換するケース。修正後は手元の x64 と ARM64 の両 PE で 45 項目一致。filechange と msiuseinit は補助 Windows 側でも形式と値を照合する。
- Linux x86-64 で `tools/host x86_64 && tests/file-generations && tests/file-identity && tests/watch-pairs`。書き手・読み手の 4 通りを同時に実行し、起動順を交換して保存領域を再利用した。各試行では実行直前の 384 バイトを 3 世代×8 回に分け、読み手が旧ファイルを保持したまま 2 回置換。現行文書と親を移動・削除後に旧ハンドルからも内容と ID を確認した。計 8 組すべてで入力と出力が一致。スコープ間の完全な隔離と実機 2 台での動作は未検証。
- [watch](../tests/watch.c) で 2 プロセスの旧ハンドル、旧世代への書込み、削除取消の拒否、最終クローズでの容量解放、置換後のファイルへの誤通知がないことを検査した。objects、contents、boundary、volumeimage、removeunit、deploy と dirunit にも合格。
- 同じ補助比較で [editreset](../tests/editreset) は 168 項目中 16 件が Linux 側と異なった。書体変更後の原点と左右の余白に関係するため、[editfontmargins](../tests/editfontmargins) に単一行・複数行で 4 書体の 120 項目を追加。`tests/edit-font` で両 PE の結果が一致。Windows との数値照合は次段階。

### 2 スレッドの丸めモードとベクトル（2027-01-01）

- [fpimage](../tests/fpimage) を a5be319e の Linux x86-64 で実行すると、AMD64 は FXSAVE64（RVA 0x112c）で 255、ARM64 は全 12 項目で 1、終了値 0。変更後 `tools/host x86_64 && tests/reals` で両 PE が 12 項目で 1、終了値 0。親と子で異なる丸めモードを設定し、状態フラグ、ベクトル前後半のパターン、待機後と復帰後の制御を検査した。比較用 Windows での初回照合は未検証。
- [floatops](../tests/floatops.c) で REX.W の有無、TOP の巡回、例外フラグ消去、AX 以外の保持、未対応の制御値、非整列と後半ページの権限違反を確認。arena で実際の配置順が逆の 2 ページをまたぐ保存・取消・再読込、localwait で入れ子の APC を試験。cpu、ieee、numberbox、boundary、parallel も通過。物理 ARM64 では未検証。

### x87 の整数・浮動小数点変換（2027-01-01）

- Linux x86-64、63a8be8f で [fpstack](../tests/fpstack) の AMD64 版は FLD（RVA 0x1044）で終了 255。ARM64 版は FCVT 系で 42 項目一致。変更後は同一 PE で両 ISA とも 42 項目が一致、終了 0。再現は `tools/host x86_64 && tests/reals`。Windows 比較と物理 ARM64 は未検証。
- [floatops](../tests/floatops.c) の [変換試験](../tests/extended.h) は 4 丸めモード×（境界値 12 件＋生成値 4096 件）。Linux x86-64 の CPU で倍精度から単精度、倍精度から符号付き 64 ビット整数、同整数から倍精度への 49,296 回の変換結果と例外フラグ、C1 が一致。両ホスト共通の検査は 80 ビット経由の往復、マスク時のスタック過不足、FXCH、FFREE と不正な格納先での TOP 保持を含む。
- [2679bb79 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53133120195/job/164533885994) は [msimanagedinit](../tests/msimanagedinit) の 2・4 番で出力先に差があった。未登録製品を照会した 1605 は一致。値を直接確認するため、[msielevated](../tests/msielevated) に 3 種類の初期値、A/W と前後の番兵を追加した。`tests/install-usage` で比較できる。

### x87 の四則演算と大小比較（2027-01-01）

- Linux x86-64、[fparith](../tests/fparith) は 178af750 で AMD64 版が FIADD（RVA 0x102e）で終了 255、ARM64 版は 48 項目一致。変更後 `tools/host x86_64 && tests/reals` で両 PE が 8 組×6 項目で一致、終了 0。演算はゲスト内で行う。対象の日本語版 Windows と物理 ARM64 は未検証。
- [演算の単体試験](../tests/extmath.h) は 3 精度×4 丸め方向の各組で 4 演算×（12×12 境界組＋2048 生成組）、さらに最小正規化数付近を各 16 組。修正前は最初の 105,216 件で 8 件のフラグ差があり、境界を増やした。修正後 105,408 件で 80 ビット値、例外と C1 が手元の x64 CPU と一致。単精度への格納で同様の差を再現し、変換試験も 49,368 件に拡大して一致。ARM64 向けの floatops のクロスビルドを確認。実 x87 との比較は x64 ホストの単体試験だけで行う。

### 日本語を含む字形の幅（2027-01-01）

- dbca85e2 の Linux x86-64 で [fontabc](../tests/fontabc) の AMD64 版は GetCharABCWidthsA の未対応インポートで 255。変更後 `tools/host x86_64 && tests/font-check`。半角 95 文字、「日」「本」と欠落時の既定文字の 98 件×6 条件、588 組の幅を [別の検査処理](../tests/fontabc/expected.awk) が IB16 から算出。x64 と ARM64 は各 7,056 バイトが一致。高さ 1〜64、太字、斜体、下線・取消線、CP932、バッファ前後と不正範囲での出力保持を確認した。描画の既存 6 画面も各 30,720 画素一致。
- [fontabcinit](../tests/fontabcinit) は既定の書体と高さ 24 の指定で 34 項目を観測。両 PE の出力は一致。Windows での結果と対象ビルドでの入力欄の余白は未検証。systems、boundary が通過した。

### コピー進捗の通知（2027-01-01）

- Linux x86-64 の 715434d3 で [copyflow](../tests/copyflow) 両 PE は CopyFileExA の未対応インポートで終了 255。変更後は 12,289 バイト×8 条件が既存の IPC 予算に達し、読み出し（0x34）で診断終了。上限は維持し、[copybrief](../tests/copybrief) の 8,193 バイト設定で A/W 通常終了、取消、途中保存、通知停止、取消変数の事前・事後指定、既存ファイルの計 8 条件×10 項目が両 ISA で一致した。再現は `tools/host x86_64 && tests/copy-progress`。Windows での比較と物理 ARM64 での実行は未検証。
- [contents](../tests/contents.c) で先頭 4 KiB 後の中止と削除、完了前の確定拒否、別クライアントによる継続拒否を検査。file-identity、file-generations、file-ranges、file-positions、watch-pairs、reals を再実行し通過。Linux ARM64 向けランタイムはクロスビルドと監査まで。
- 補助 Windows Server 2025 の [63a8be8f](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53135301041) で fpimage 12 項目、[178af750](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53136050189/job/164543014665) で fpstack 42 項目が一致した。msielevated は未登録製品について A/W とも 3 初期値すべてでエラー 1605、出力は 0。ARM64 の照合を待つ。

### 途中保存の再読込と別プロセスからの照合（2027-01-01）

- Linux x86-64、0a0258e1 の実行ファイルで `tools/host x86_64 && tests/copy-volumes` に相当する試験を初回と追加 12 回実行。書き手と読み手が x64、ARM64 の全 4 組を同時起動し、組ごとにビルド後生成した 8,193 バイトを使用。取り消しで削除、停止で 4,096 バイトを保持、通知から開始した別コピーと 13 バイトの既存ファイルへの上書きで全文保持。更新時刻と上書き先の ID は書き手で確認した。
- 毎回、スコープ不一致は終了 255、標準出力なし。正しいスコープで読み手、書き手の順に読取専用で再起動し、各回の出力が入力と一致した。3 回の検査ごとにボリュームの SHA-256 が不変。物理 ARM64、実 Windows、顧客間の隔離全体は未検証。
- [dbca85e2 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53136801676/job/164545388988) の fparith は四則演算・比較など 48 項目一致。

### CopyFile2 の通知と結果（2027-01-01）

- Linux x86-64 の ef054e95 で [copyevents](../tests/copyevents) は AMD64 版・ARM64 版とも未対応インポート CopyFile2 で終了 255。変更後 `tools/host x86_64 && tests/copy-progress && tests/copy-volumes`。同一 PE で通知の引数、チャンクとストリームの開始・完了、実データ、取消、途中保存、通知停止、取消変数、既存拒否、コピー元なし、引数サイズ、拡張指定なしの 10 条件×10 項目が両 ISA で一致した。実 Windows の結果と物理 ARM64 は未検証。
- contents でコピー先のアクセス制御リストを維持する指定と、不正な指定の拒否、空ファイルを検査。objects、watch、volumeimage、systems、boundary と file-identity、file-generations、file-ranges、file-positions、watch-pairs、reals も通過。ARM64 Linux 用はクロスビルドと ELF 監査を確認。
- [715434d3 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53137333218/job/164547053696) で [fontabcinit](../tests/fontabcinit) は既定の書体でも整数 ABC 幅の A/W 両方に成功。互換側のエラー 50 と差がある。選択書体の相違があるため幅そのものの一致と、API が成功するかは分けて扱う。

### 拡張指定での作成とファイルの引き渡し（2027-01-01）

- Linux x86-64 の 9b611866 で [filehandoff](../tests/filehandoff)、[createedge](../tests/createedge) の両 ISA はいずれも未対応インポート CreateFile2 で終了 255。変更後 `tools/host x86_64 && tests/file-hints`。前者は削除共有なしで 32、許可時は移動後も同じ ID・内容、既存の移動先の置換、継承、読み取り専用と隠し・システム属性、子ファイルを持つフォルダーの移動など 32 項目が両 PE で一致。後者は未対応の指定による作成・移動の副作用がないことを確認。物理 ARM64、対象 Windows との比較は未検証。
- contents、watch、volumeimage、objects、handletable、systems、boundary と copy-progress、copy-volumes、file-identity、file-generations、file-ranges、file-positions、watch-pairs、reals が通過。ARM64 Linux 用のクロスビルドと ELF 監査を実施。
- `tests/service-query && tests/system-services` で自作の MSI クライアントとサービスの 4 組が配置、別 ISA での再読込、ロールバック、スコープの試験を通過。新規セッションで Tailscale は x64、ARM64 からの照会がともに `open-error 1060`。製品の再導入は行っていない。

### IB16 の整数幅（2027-01-01）

- Linux x86-64、a73c1c56 で [fontabcstock](../tests/fontabcstock) は 7 個の標準フォントすべてで整数 ABC の A/W がエラー 50。整数と単精度を合わせた [fontabc](../tests/fontabc) 新版は両 PE が終了 8。変更後 `tools/host x86_64 && tests/font-check` で同一 PE が終了 0。標準フォント 7 種類×95 文字で A/W の一致と 3 要素の合計を検査。IB16 の 6 条件では整数 588 件、単精度 588 件、各 ISA 14,112 バイトを [独立した画素走査](../tests/fontabc/expected.awk) と照合した。既存の 6 画面も各 30,720 画素一致。systems、boundary とファイル、サービスの回帰試験が通過。ARM64 Linux はクロスビルドと監査まで。対象の日本語版 Windows と物理 ARM64 での検証は残る。
- 補助 Windows Server 2025 の [0a0258e1](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53138604848/job/164551050526) では exerrors のファイル末尾が 2 回とも即時に返り完了通知を検証できず失敗。[ef054e95](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53138920471/job/164551993672) では同じ SHA-256 の PE で完了経路が一致した。後者の copybrief は 80 項目中 29・30（開始時 STOP で残った長さと内容）、53・54（取消変数を事前設定した場合の通知）に差がある。

### 一時ファイルの削除とハンドル寿命（2027-01-01）

- Linux x86-64、2b05b103 で [autoremove](../tests/autoremove) は両 PE が CreateFile の 0x04000000 で終了 255、[ntretire](../tests/ntretire) は 3 件すべて 0xc00000bb。変更後 `tools/host x86_64 && tests/file-hints` で同じ PE の Win32 33 項目、NT 13 項目が各 ISA で一致。元のハンドルのクローズ、複製のクローズ、独立した読み手の最後のクローズを区別。NT の削除待ち 0xc0000056、最終解放後の 0xc0000034 を確認した。実 Windows との比較と物理 ARM64 は未検証。
- [contents](../tests/contents.c) は削除権なし・読み取り専用指定・マッピングとの併用を拒否。初回は試験が同期オブジェクト用の権限指定をファイルに付けて複製できなかった。エラー 50 と参照数の保持を検査し、通常の複製指定で所有プロセス終了時に別の読み手が残ることを確認。handletable、objects、volumeimage、watch、mapping、systems、boundary、コピー・ファイル・サービスの回帰試験が通過。両ホスト向けランタイムをビルドし ELF を監査した。

### 開いたままの一時ファイルと日誌の復元（2027-01-01）

- Linux x86-64、973da211 の実行ファイルで `tools/host x86_64 && tests/file-retire` 相当を初回と追加 10 回実行。毎回、書き手と読み手の ISA 全 4 組を別スコープで並行起動し、組ごとに異なるビルド後生成の 144 バイトを渡した。各 8 回の改名と最終クローズ、保存中とプロセス終了後の 2 状態で別の検査 PE による読取専用の起動に成功。日誌 128 バイトは原本と一致し、残り 16 バイトの一時ファイルは復元されなかった。読取前後で各ボリュームの SHA-256 は不変。手元での物理 ARM64 と対象の日本語版 Windows は未検証。
- [9b611866 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53139576454/job/164554034675) の copyevents は 100 項目中 11 項目に差。中止後の完了通知と転送量、残ったファイル、事前の取消指定、既存ファイルと未存在のコピー元での通知を追加確認する。copybrief の差は ef054e95 と同じ 4 項目。

### コピー元と先の失敗の区別（2027-01-01）

- Linux x86-64、e525f946 で [copyphases](../tests/copyphases) はコピー元なし、既存拒否、読み取り専用、共有違反の 4 条件で失敗通知 0 回。変更後 `tools/host x86_64 && tests/copy-progress` で同一 PE が 4 条件各 1 回通知。44 項目と [copystart](../tests/copystart) 72 項目が両 PE で一致。contents、watch、handletable、objects、systems、boundary とファイル・サービスの回帰試験が通過。ARM64 Linux 用はクロスビルドと監査まで。
- [a73c1c56 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53140126701/job/164555759140) と同一 SHA-256 で filehandoff 32 項目一致。copybrief は 80 項目中の差が 4 から 2（29・30）に、copyevents は 100 項目中 11 から 5（17・27〜29・47）に減少した。後者のエラー通知を受けたことを示す値は Windows と同じく 0。通知の内訳についての比較、対象の日本語版 Windows と物理 ARM64 は未検証。

### 拡張削除指定での名前の再利用（2027-01-01）

- Linux x86-64 の a56e5769 で [disposefile](../tests/disposefile) は両 PE で Win32 が 50、NT が 0xc00000bb。変更後 `tools/host x86_64 && tests/file-hints` で Win32 と NT の各 30 項目が両 ISA で一致した。通常削除と POSIX 削除、複製を閉じる前後、別の読み手が残っている間の同名ファイル作成と ID、新旧データの区別、削除の取消、権限・バッファ不足・読み取り専用属性を検査。対象 Windows、物理 ARM64 は未検証。
- contents で属性変更権限なしの削除拒否、別のハンドルによる取消、最後の参照を解放する前後の容量と ID を検査。handletable、objects、volumeimage、watch、mapping、systems、boundary、ファイル、サービスの回帰試験が通過。Linux ARM64 向けビルドと監査を確認。
- [2b05b103 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53140599456/job/164557247364) の fontabcstock は既定の 7 種類で A/W とも整数幅の照会に成功し、各 95 文字で A/W と合計幅の検査に通過。77 項目中、番号 12 と 17 の A の黒画素部分の幅、17 の TrueType フラグの計 3 項目に差。自作書体は変更していない。

### 共有中の名前変更と 2 プロセスの読み分け（2027-01-01）

- Linux x86-64。変更前は [renameopen](../tests/renameopen) の Win32 クラス 22 は 50、NT クラス 65 の POSIX 置換は 0xc00000bb。更新側 [publishversions](../tests/publishversions) は両 PE で終了 3。変更後は `tools/host x86_64 && tests/file-hints && tests/file-generations` で、既存名、通常置換、共有中の置換、読み取り専用、属性無視について Win32 と NT の計 100 項目が両 ISA で期待値と一致。
- 既存の streamview を変更せず、同一・異種 ISA の 4 組を並行実行。起動順を入れ替え、各組とも 16 バイトの未知データを 3 世代 × 8 回照合。既存の ReplaceFileW の組も同じ試験を通過。dirunit で削除共有の拒否、イメージ保持、未対応フラグによる失敗時の名前も検査。従来の名前変更 5 種、コピー、範囲、位置、通知、サービスの回帰試験と Linux 両 ISA ビルド・監査が通過。物理 ARM64 と対象 Windows は未検証。
- [973da211 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53141377407/job/164559680102) で autoremove 33 項目、ntretire 13 項目が同一 SHA-256 の x64 PE で一致。拡張指定の比較は別に扱う。

### Windows Installer の未登録製品（2027-01-01）

- [a5be319e の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53133733764/job/164535809232)（英語版 25H2、26200.10251）と [178af750 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53136050189/job/164543014665) の同一列の SHA-256 と終了 0 を確認。両環境で msimanagedinit は 1605 の際に A/W とも管理状態の初期値を保持せず、AssignmentType の文字と長さを保持した。Server の msielevated は 3 初期値 × A/W の全 6 件で 0 を書き、両側の番兵を保持した。後者の ARM64 比較と対象の日本語版はこの時点で未検証。
- Linux x86-64 の変更前は A/W とも元の値を保持。変更後は `tools/host x86_64 && tests/install-usage` で両 PE が空の環境と別製品を登録済みの読み取り専用環境で 0 を返し、該当する端末単位の登録では 1 を返した。戻り値、隣接するワード、個別の製品属性、再起動後の利用回数、別の保存領域のハッシュも検査した。
- install-clients、install-selected-client、install-product、install-application、install-start、install-tenants、service-query、system-services、file-generations が通過。Linux ARM64 向けはビルドと監査まで。実製品の導入は試していない。

### CopyFile2 の失敗時に判明している長さ（2027-01-01）

- [a56e5769、補助 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53142353808/job/164562753807) の copyphases は既存拒否と読み取り専用でストリーム番号 1、ストリーム長とファイル長は 9 を返した。手元の Linux x86-64 で `tools/host x86_64 && tests/copy-progress` を実行。44 項目の差は両 PE とも 6 件から 0 件に減った。Windows との SHA-256 照合は x64 列。対象の日本語版と物理 ARM64 は未検証。
- 追加した copyphaseedge は空、1、17、1021 バイト、コピー元の共有拒否と既存のコピー先が重なる場合の計 40 項目を両 PE で照合。従来は 5 条件とも既存名エラーで長さは 0。変更後は先頭 4 条件の長さとストリーム番号が一致し、最後は共有違反で番号・長さとも 0。すべてコピー先の元の 2 バイトが変化しないことを確認。こちらの Windows 比較は未検証。
- contents で拒否時のハンドルと長さを検査。ファイルとサービスの回帰試験、Linux 両 ISA 向けのビルドと監査が通過。コピー開始時に観測される長さ、停止時の後処理、進行通知の回数の差は別途扱う。

### コピーの先行確保、停止と読戻し（2027-01-01）

- [a56e5769、補助 Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53142353808/job/164562753807) の copybrief 80、copyevents 100、copystart 72、copyphases 44 項目を照合。Linux x86-64 の両 PE で計 296 項目が一致。比較用 PE の SHA-256 の一致は x64 列。copyflow は IPC 上限で停止する従来の試験を維持した。追加の copystride は 0〜400,001 バイト、2 API、72 項目が両 PE で一致。こちらの Windows 比較は未検証。
- `tools/host x86_64 && tests/copy-progress && tests/copy-volumes`。4 保存領域を同時に作成。131,073 バイトのストリームで通常、取消、64 KiB 転送後の停止、進行通知内での再入を検査。停止と完了で先頭 8,193 バイトの未知入力、境界の直前と直後、末尾の印を確認。読み取り専用で両 ISA から再度開き、別のスコープを拒否し、原本のハッシュが不変であることを確認した。
- contents で同じ長さの既存ファイルを置換した場合にも過去のバイトが残らないこと、コピー中に書き換えられた場合の停止、空ファイルと容量不足を検査。ファイル・サービス・インストールの回帰試験と Linux 両 ISA のビルド・監査が通過。日本語版 Windows 11 26H2 と物理 ARM64 は未検証。
- [178af750 の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53136050189/job/164543014654)（英語版 25H2）で msielevated の 12 項目も補助 x64 と一致。fpstack は 42 項目、[63a8be8f の fpimage](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53135301041/job/164540716552) は 12 項目が同一 PE の実行結果と一致した。

### 読み手が残る名前変更での失敗値（2027-01-01）

- [4e3d7f58 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53144253175/job/164568715046) で同一 SHA-256 の x64 PE を比較。disposefile は 60 項目、copyphases は変更後の 44 項目が一致。renameopen の 100 項目では削除を共有した読者が残る通常置換の 2 項目が異なった。
- 手元の Linux x86-64 で `tools/host x86_64 && tests/file-hints && tests/file-generations`。変更後は両 PE で renameopen の 100 項目が一致。追加の renamepolicy は Win32 と NT、旧情報クラス・拡張クラス・POSIX 指定、3 種の共有で計 72 項目を検査。上書き時のエラー、既存 ID、旧名と新名を区別した。こちらの Windows 比較は未検証。
- 既存の名前変更 5 種と dirunit、ファイル、サービスの回帰試験と Linux 両 ISA のビルド・監査が通過。対象の日本語版と物理 ARM64 は未検証。

### リモートの作業日誌で貼り付ける行がずれる現象（2027-01-01）

- Linux x86-64 の手元環境で、RDP 再接続後の 3 行目への貼り付けが時折 13 行目に入った。計測用ビルドで、前面切替許可の満了後に押下が失われ、解放だけが届く事例を確認。全ての切断の原因を特定したわけではない。
- `tools/host x86_64 && tests/mouse-activation`。自作 PE が WM_MOUSEACTIVATE 内で 180 ms 待つ。変更前 bd9c643e では左右各 x64 / ARM64 の 4 組で押下を失い、変更後は同一 PE の全組で 1 回目の押下、2 回目の破棄、解放 2 回を確認。前面切替は拒否され、元の窓にキーが届いた。既存 4 戻り値の試験も通過。
- `tests/appdesk-ui` の通常、`--tall`、`--links` と、`build/rdp-node/node --no-global-search-paths --no-addons tests/rdp/launch.cjs --source desk720` の連続 5 回が成功。表示中の 3 行目の日付と最終行、保存、再接続、再起動を照合した。ゲストや画面の期待値は変更していない。物理 ARM64、日本語 Windows の参照、顧客隔離の検証は別途必要。

### 自動削除と名前の再利用（2027-01-01）

- 手元の Linux x86-64 で `tools/host x86_64 && tests/file-hints && tests/file-retire && tests/file-generations`。同一 SHA-256 の自作 closeflags を変更前 8355d56e と変更後で両 ISA 実行。変更前は拡張指定をすべて拒否。変更後は Win32 と NT 各 8 パターン計 160 項目を照合。元のハンドルを閉じても複製が残る間は新規オープン可能で、最後の複製を閉じた後、POSIX 指定なら同名の新ファイルを作れた。旧ハンドルから読み取る値も確認。参照 Windows は未検証。
- contents 単体試験で終了処理時の最後の複製、権限不足、無効なフラグ、旧ファイルの使用量とスロット再利用を検査。両 ELF の監査、watch・scm・volumeimage、ファイル通知・共有・マッピング・設定保存・サービスの回帰試験が通過。実 ARM64 ホストと日本語版 Windows の判定は保留。

### コピーの大きさ別の観測（2027-01-01）

- [575654c6 の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53146551777/job/164575972580) で x64 PE の SHA-256 を照合。copyphaseedge 40、copyevents 100、copyphases 44、copybrief 80、copystart 72 項目が一致。copystride は 65,537 / 131,073 / 400,001 バイトで通知回数・バイト数・停止時の残存に差があった。
- 手元の Linux x86-64 で `tools/host x86_64 && tests/copy-progress && tests/copy-volumes`。変更後は両 ISA とも copystride の全 72 項目が補助 x64 の値に一致。新規の copyceiling は 524,288 バイトを転送し、転送単位の完了が変更前の 8 回から 1 回になった。最後の 2 バイトも照合。こちらの参照 Windows は未検証。
- 自作の書き手と読み手を入れ替えた独立ボリューム 4 組で、開始前 STOP のゼロ埋め、最終転送直後の STOP と CANCEL の宛先消去、入れ子の転送、時刻、ファイル ID、読取専用再起動と異なるスコープの拒否を確認。手元は Linux x86-64、物理 ARM64 と対象の日本語版 Windows 11 は未検証。

### 読取専用のサービス DACL（2027-01-01）

- 変更前 6e1571aa の Linux x86-64 で自作 scdacl を実行し、両 ISA とも QueryServiceObjectSecurity の未対応インポートで停止した。同一 PE を実装後に `tools/host x86_64 && tests/install-permissions` で検証。`--package-tree`、`--listed-product`、`--inherited-product` もそれぞれ両 CPU の MSI に対し x64、ARM64 の検査アプリで実行した。
- 返された記述子は 92 バイト。DACL 72 バイト内の 3 個の許可 ACE について順序、SID、マスクを照合。出力先 91 バイトで書込みなし、余分な領域への書込みなし、閉じたハンドル、権限不足、監査情報、検査専用モードの拒否と照会前後のボリューム SHA-256 を確認した。実行中レコードと保存済みレコードの境界は scm 単体試験で検査。
- サービスの設定・列挙・通知・一時停止・再開、MSI、セキュリティ、負の PE 試験が通過。手元の両ホスト向け ELF はビルドと監査。実 ARM64、対象 Windows、外部製品は未検証。既存のサービス照会で Tailscale は引き続き 1060。

### 通常置換と POSIX 置換のエラーの区別（2027-01-01）

- [8355d56e の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53148108260/job/164580874031) で x64 PE の SHA-256 を照合。renameopen は 100 項目、disposefile は 60 項目が一致。renamepolicy は通常置換の拒否時に共有モード 3 と 0 で計 8 項目が異なった。POSIX 指定の拒否は共有違反のまま一致した。
- 手元の Linux x86-64 で `tools/host x86_64 && tests/file-hints && tests/file-generations`。既存の renamepolicy の 72 項目は変更後に両 ISA で上記観測と一致。追加の movereaders は MoveFileExW / A と MoveFileWithProgressW、元と先のどちらを開くか、3 種の共有条件を分け、結果・通知回数・旧ハンドルのデータ・移動元と移動先の状態を計 90 項目検査した。パス指定の参照結果、対象の日本語版、実 ARM64 ホストは未検証。

### 複製で自動削除を解除した場合の再読込（2027-01-01）

- [6e1571aa の補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53149521137/job/164585304568) と同一 SHA-256 の x64 PE で比較。copystride 72 項目、copyceiling 12 項目は一致。closeflags は 160 項目中 24 項目で異なった。DELETE なしの ON_CLOSE 後にファイルが残ることと、通常のファイルでの解除結果の違いである。
- 手元の Linux x86-64 で `tools/host x86_64 && tests/file-hints && tests/file-retire`。修正後は closeflags の両 ISA で 160 項目が上記補助の値と一致。自作 closekeep の変更前ホストでは復元試験が失敗。変更後は書き手と読み手各 2 ISA の 4 組を同時に実行し、解除前は存在せず、解除後とプロセス終了後は同じ 128 バイトを復元できた。読取専用の検査で保存データのハッシュも不変だった。
- contents と watch の単体試験が通過。別々に自動削除付きで開いてから複製を通して片方だけを解除し、二重解除と別のオープンの寿命も検査した。物理 ARM64 と対象の日本語版 Windows 11 は未検証。
- dirunit に以前の通常置換の期待値 32 が残っていた。上記の補助 Windows と renamepolicy の結果を基に通常の拒否を 5、POSIX の共有違反を 32 と区別する。共有モード 0 と 3、置換失敗後の両ファイルの参照先を検査した。

### サービス名とハンドルによるアクセス許可の照合（2027-01-01）

- Linux x86-64 で e038fe5d は自作 scsecinfo の両 PE とも GetNamedSecurityInfoA の未対応インポートで停止。最初の実装で未登録名に 5 を返したため、名前を確定してから権限を判定し、再現試験に 1060 を残した。
- `tools/host x86_64 && tests/install-permissions` と追加の 3 形式（`--package-tree`、`--listed-product`、`--inherited-product`）で各 MSI と検査 PE の両 ISA を組み合わせた。92 バイトの記述子の一致、複製変更後の独立性、名前を使った 65 回の照会と未登録名 9 回、閉じたハンドル、権限不足、監査・書込みの拒否、ASCII ファイル名の A/W 一致を確認した。
- scm・peinventory 単体、サービス照会・永続化・列挙・設定・通知・セッション、セキュリティ、universal、negative を実行。両ホスト向け ELF をビルド・監査。物理 ARM64、対象 Windows、外部製品は未検証。

### x87 FRNDINT と ARM64 FRINT 系（2027-01-01）

- Linux x86-64 上で変更前の同一 PE は ARM64 が通過し、x64 が D9 FC（PC 0x1400010c8）で停止。`tools/host x86_64 && tests/reals` で変更後の両 PE が ±0、±0.25、±0.5、±1.5、±2.5、±4 の絶対値側の直前値について、4 方向の丸め 48 件に一致。符号付きゼロも区別した。
- `tools/unit` の floatops で、各方向・各精度に対し正負の境界値 26 件と疑似乱数 2,048 件、計 24,888 件の結果 80 ビット、例外ビットと C1 をホストの x87 実命令と照合。空スタック、既存の例外、スタック位置と命令コードも検証した。ARM64 ホスト用には丸めの冪等性、例外と固定例を検査する。両ホスト向け ELF をビルド・監査。物理 ARM64 と対象 Windows は未検証。

### x87 FXAM と 7 種の定数（2027-01-01）

- Linux x86-64 の `tools/unit` 対象 floatops で、FXAM と FLDL2T の未対応停止をそれぞれ再現した。実装後に正負 14 組の 80 ビット列で FXAM の分類と解放後の符号を実命令と比較。NaN の種類、仮数の整数ビット、非正規・擬似非正規も区別して入力した。定数ロードは 7 命令 × 4 丸め方向 × 3 精度を照合した。スタックあふれ、命令前の例外の保持と C1 の更新も検査した。cpu 単体試験も通過。
- ARM64 用の単体試験では同じ期待ビット列を検査し、比較用のホスト x87 命令は含めない。手元での物理 ARM64 と対象 Windows は未検証。

### 同一ボリューム内の置換と監視（2027-01-01）

- [e038fe5d の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53152336229/job/164594113578) と SHA-256 が一致する movereaders を比較。90 項目中 9 項目で移動先が開いたままの場合に 5 と 32 の差。移動元の共有違反、コールバック回数、読み手の ID と内容、移動後の名前と移動先の ID は一致。renamepolicy 72、closeflags 160、copyceiling 12、copystride 72 項目も一致。
- 修正前に watch 単体試験で移動先を開いた場合のエラーの差を再現。修正後は Linux x86-64 の `tools/host x86_64 && tests/file-hints` で両 PE の 90 項目が補助観測値に一致した。watch、objects、dirunit も通過。別の利用プロセスが保持するハンドルと両方の名前を確認し、失敗時は通知がなく、閉じて再試行すると置換先削除、改名前後の順に届くことを検査した。
- moveidentity の両 ISA 64 項目は変更前の値と照合する回帰試験で、Windows 上の値は別に記録する。手元の物理 ARM64、対象の日本語版 Windows は未検証。

### x87 と ARM64 の平方根（2027-01-01）

- Linux x86-64、5ad47157 のホストで x64 自作 PE が D9 FA（PC 0x140001034）で停止。ARM64 版は通過。実装後は `tools/host x86_64 && tests/reals` で両 PE が同じ 24 個の binary64 入力について出力 64 ビットすべて一致。x64 では 53 ビット精度と最近偶数丸めを指定した。最小の非正規数、通常数との境界、完全平方数の前後、符号付きゼロ、最大有限値と正の無限大を含む。
- `tools/unit` 対象の floatops で 4 丸め方向 × 3 精度 ×（正負 22 組の境界値 + 4,096 件の疑似乱数）= 49,680 件の 80 ビット結果、C1 と例外を x87 実命令と照合した。空スタック、負数、各精度の √2 も命令として実行した。cpu 単体試験も通過。手元での物理 ARM64 と対象 Windows は未検証。

### 自分自身への移動とファイル名の大文字化（2027-01-01）

- [5ad47157 の補助 Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53155566957/job/164604261638) と同じ SHA-256 の moveidentity を比較。64 項目中 6 件で、共有で許可された同じ表記への移動に Windows は成功を返した。movereaders 90 項目、fpround 48 項目は一致。前段の [e038fe5d の補助 Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53152336229/job/164594113868) でも movereaders、renamepolicy、closeflags、copyceiling、copystride の 406 項目が現行の期待値に一致した。
- Linux x86-64 で `tools/host x86_64 && tests/file-hints`。修正後の両 PE で moveidentity の 64 項目が一致した。watch 単体試験は、変更前には同名移動、最初の修正後には表記変更の通知で失敗。修正後は変更時刻と保存状態が同名移動で変わらず、削除非共有、実体の維持、通知順を含めて通過。objects と dirunit も通過。
- 新しい movewatch では両 ISA とも 04440b96 で削除だけを受信。修正後はファイルとフォルダー各 2 条件で旧名 q、新名 Q の組を受信した。これは互換環境の観測であり、補助 Windows で後続比較する。手元での物理 ARM64 と対象の日本語版 Windows は未検証。

### 外部 UI とソース一覧の名前による照合（2027-01-01）

Linux x86-64 の `tools/host x86_64 && tests/installer-messages` で msiuinames の両 PE が通過した。追加実装前に 16 項目中 MsiSetExternalUIW が 137、MsiSetInternalUI が 141。ほかの 14 項目は該当なしを表す 0。数値はこの時点の互換環境の観測である。Windows 照合を `tests/reference.ps1` に加えた。実 ARM64 と対象 Windows は未検証。

### 改名通知の訂正と先行比較（2027-01-01）

- [929b8db8 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53168766741) で両 Linux ジョブが fdcase で失敗。手元でも `tools/host x86_64 && tests/native-entrypoints --paths` で再現した。既存の [Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53155566957/job/164604261638) と [Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53155566957/job/164604261830) について、fdcase・fecase の PE ハッシュと出力各 96 項目を再照合した。
- 修正後は Linux x86-64 で両 ISA とも既存の両観測と一致した。最初に削除、その次に旧名・新名の組が届く。ファイル自体は同じ ID を保つ。watch の単体試験でこの 2 回の完了と、表記が同一の場合に通知も保存状態の変更もないことを検査した。`tests/file-hints` でも両 ISA が通過。movewatch は最初の完了だけを読む。先の「削除だけ」「旧名と新名」はそれぞれ 1 回読み取った範囲に限る。
- 同じ補助 Windows 11 ARM64 では moveidentity の 64 項目、movereaders の 90 項目、fpround の 48 項目が現在の互換環境と一致。[04440b96 の補助 Windows x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53167594842/job/164642073201) の fpsqrt、fpround も各 48 項目一致した。日本語版 Windows と物理ホストの判定には使わない。

### MSI の外部 UI とサービス照会（2027-01-01）

- [929b8db8 の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53168766741/job/164645794913) で同じ msiuinames の名前と番号を照合。MsiSetExternalUIA は 136、MsiSetExternalUIRecord は 281。movewatch の 24 項目、moveidentity の 64 項目も訂正後の期待値と一致した。
- Linux x86-64 の `tools/host x86_64 && tests/installer-messages` で両 ISA の [msiuirec](../tests/msiuirec/SHA256SUMS) が 37 項目を通過。受信順、返値、フィルター、元データの維持、「あ」の CP932 表現、72 回の繰り返しを含む。compound 単体試験でストリームの独立性、反復、容量不足時の解放も確認。`tests/install-quiet`、`tests/install-scheduled`、`tests/system-services` と通常・分割の MSI 計測記録の検査も通過した。新しい受信動作の Windows 比較と物理 ARM64 は未検証。
- 別の確認として f20d41a2 の同じ Linux で `build/inchiki --args Tailscale --system-services tests/scquery/$g.exe guest/system/$h.exe </dev/null` を実行。g と h をそれぞれ x86_64、aarch64 にした全 4 組で `Tailscale open-error 1060`、終了 1。確認範囲は当該セッションのサービス未登録。製品の再導入は行っていない。

### 登録した導入元と未登録製品の区別（2027-01-01）

Linux x86-64 で `tools/host x86_64 && tests/install-usage && tests/installer-messages` を実行。変更前の 7ea8bf9f は両 ISA の [msisourceinit](../tests/msisourceinit/SHA256SUMS) で MsiSourceListEnumSourcesA のインポートを診断して終了 255。変更後は未登録の 36 項目が空のセッションでも他の製品が登録された領域でも一致した。自作 MSI の元媒体を削除後、[msisource](../tests/msisource/SHA256SUMS) の x64・ARM64 から両媒体のパッケージ名、直前の導入元、長さ、短いバッファ、列挙の末尾、誤った登録範囲を検査。照会前後の保存ファイルの SHA-256 は同一。Windows には未登録の自作 GUID に対する試験だけを追加した。対象日本語版と物理 ARM64 は未検証。

### 媒体の表示文と外部 UI の再照合（2027-01-01）

- [7ea8bf9f の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53171478819) で両 Linux の msiidentity が失敗した。手元の両 PE は 96 項目のうち 72 番目が 136、90 番目が 281 に変化。既存の Windows 実測とこの 2 件の追加を照合してローカルの期待値を更新し、`tests/installer-inspect` を再実行した。[同じ x64 PE の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53171478819/job/164654402886) で msiuirec は 37 項目中 36 項目が一致。26 番目の「あ」が CP932 の 2 バイトと一致したかを表すビットだけが異なる。比較環境は 128、互換環境は 640。日本語 Windows との一致は未検証。
- Linux x86-64 で `tools/host x86_64 && tests/install-usage`。両 ISA の [未登録照会](../tests/msidiskinit/SHA256SUMS) は 40 項目を検査。[登録後の照会](../tests/msidisk/SHA256SUMS) は同一製品コードでパッケージと保存領域が異なる自作 MSI を用いた。媒体を取り外し、両 ISA の読み手でテンプレート `Box [1]`、表示文 `Disk one`、表示文なしを識別。長さ、短い出力、終端、受信先の省略、反復を検査した。導入後の照会前後で各ボリュームの SHA-256 は一致。物理 ARM64 と日本語 Windows は未検証。

### 保存領域の読み取り専用検査（2027-01-01）

`tools/host x86_64 && tests/tailscale-status && tests/install-product`。Linux x86-64 で新規の 128 と 256 MiB のパッケージ領域に対する両 ISA の照会が一致した。容量違い、顧客違い、セッション違いは失敗し、標準出力に部分結果を出さなかった。別途、4 MiB の領域に自作製品とサービスを導入しても照会対象と取り違えず、検査前後で保存データの SHA-256 が一致した。いずれも自作の試験環境。製品の導入・接続の検証には含めない。

別途、既存の Windows 版 Tailscale 用の私有保存領域 4 件（AMD64 と ARM64 各 2 件、128 MiB）で `tools/tailscale-status --with-ui "$scope" "$state"` を実行。37525483 の Linux x86-64 用ランタイムと既存の自作 installstate のみを実行した。全件とも `matches=0 installed=0 service-error=1060`。3 ファイルのサイズと SHA-256 を両 ISA の読み手が報告し、同じ対象 CPU の 2 領域間でも結果が一致。照会前後の保存領域全体の SHA-256 は各々不変。既存の展開データに対する照会であり、製品の再導入・起動・接続試験は行っていない。

### 非同期の IP 初回通知（2027-01-01）

Linux x86-64 の `tools/host x86_64 && tests/network-services && tests/native-entrypoints --pool && tests/native-entrypoints --timers` に合格。変更前の 2ef70490 では両 ISA で CancelMibChangeNotify2 が未実装、終了 255。更新後は [ipnotify](../tests/ipnotify/SHA256SUMS) が 3 種の通知で IPv4・IPv6・両方と無効値を照合した。初回の引数、別スレッド、呼出回数を含む 42 項目。ipjoin は実行中の解除、16 スロットの不足と再利用、古いハンドルを検査。ipqueued は 2 スレッド占有中の登録と解除を 80 回繰り返して意図しない通知が 0 件。各 PE を ISA ごとに単独で 20 回反復し、別途クライアントとネットワークサービスの ISA を入れ替えた 4 組でも通過した。物理 ARM64 と対象日本語 Windows、稼働中の経路変更は未検証。

### 異種 ISA での保存と再読込（2027-01-01）

手元の Linux x86-64、両 PE ともインタープリター。`0459d4cb` の `tools/host` 出力を `build/before` に保存し、変更後に `tools/host && tools/unit && tools/state-profile --compare build/before`。各回、新旧で読み書きする 4 組と、2 容量・2 開始 ISA・新旧・各 7 試行の 3 段階（168 回）が終了 0、標準出力なし。[1 回目](state-f59099d8-27025e33-1.tsv) と [2 回目](state-f59099d8-27025e33-2.tsv) に両 ELF と各 PE の SHA-256 を記録した。

各欄は開始 ISA を合わせた 14 回の経過時間の中央値（ms）。左が旧版、右が変更後。

| 容量と操作 | 1 回目 | 2 回目 |
|---|---:|---:|
| 64 KiB 初回保存 | 59.17 → 62.80 | 74.73 → 75.39 |
| 64 KiB 別 ISA で更新 | 61.86 → 58.64 | 69.99 → 51.41 |
| 64 KiB 再読込と再拡張 | 85.25 → 78.74 | 77.07 → 67.40 |
| 1 MiB 初回保存 | 100.55 → 81.44 | 99.04 → 57.16 |
| 1 MiB 別 ISA で更新 | 133.04 → 79.72 | 123.70 → 74.64 |
| 1 MiB 再読込と再拡張 | 167.57 → 85.37 | 172.27 → 91.83 |

1 MiB 更新の CPU 時間の中央値は 70 → 30 ms と 60 → 35 ms、ピーク RSS の最大値は 11040 → 11060 KiB と 10320 → 9844 KiB。共有環境での短い処理で CPU 計測の粒度は 10 ms。64 KiB 初回保存の短縮と一貫した RSS 削減は確認できない。ARM64 ホストでの同条件の比較は未測定。

`tools/state-profile >build/state-profile.tsv && tests/state-records` で単独版の 84 行と上記 2 回の列、ハッシュ、組合せ、終了値を検査。欠落・重複・不正終了の混入を拒否。新旧 CRC と分割位置の単体試験、`tests/{capacity,state-scope,large-files,copy-volumes,tenants,tailscale-status,install-product,install-large,install-cache}` に合格。両ホスト用 ELF の静的検査に合格。

### 未登録製品からディスクを列挙する場合（2027-01-01）

`37525483` の補助参照（Windows Server 2025 x64）と PE の SHA-256 を照合。`msisourceinit` は 36 項目が一致、`msidiskinit` は A のボリューム名の長さを省略した 21 番目だけ Windows 1605、従来の本体 87 だった。修正後、手元の Linux x86-64 で両 PE とも 36 項目と 40 項目が一致。Windows 11 日本語版は未検証。

`tools/host && tests/install-usage` で空のセッションと別製品登録済みの領域を照会。追加した `msidiskargs` の 8 通りも両 PE で出力保持を確認。新しい 16 項目は Windows の測定と分ける。`tests/installer-inspect`、`tests/installer-messages`、`tests/install-product`、`tests/install-clients` と両ホスト用 ELF の静的検査に合格。

### リトルエンディアンの読み書きと展開時間（2027-01-01）

手元の Linux x86-64。`d262290b` と変更版、各 7 回の [CPU 時間](mszip-d262290b.tsv)。自作の MSZIP を 3200 ブロック、計 100 MiB 展開し、復号結果と辞書を検査した。試行ごとに新旧の順を交替。中央値は非圧縮 10 → 10 ms、16 バイトの繰り返しの前に 4、8、16 リテラルを挿入する場合は順に 280 → 170、400 → 260、470 → 280 ms。時計の粒度は 10 ms。実アプリの導入時間と ARM64 ホストの値は未測定。

両コミットのクリーンなツリーでそれぞれ次を実行する。表の `base` は `93003265`、`opt` は `e8aa5ff0` で始まる測定用 ELF の SHA-256 に対応する。

```bash
source tools/workspace-env
tools/toolchain
mkdir -p build
clang -Os -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-const-variable \
  -ffreestanding -nostdinc -nostdlib -fno-stack-protector -static -fuse-ld=lld \
  tests/mszip.c -o build/mszip-small
tools/preflight build/mszip-small
sha256sum build/mszip-small
build/mszip-small && build/mszip-small --profile
```

`tests/bytecopy.c` で幅 0～8、非整列、未マップ領域に接する先頭と末尾、前後のバイトとゼロ拡張を検査。`-O0`、`-Os`、`-O2` の x86-64 試験に合格、ARM64 は各クロスビルドと静的検査まで。ランタイムの ELF サイズは x86-64 が 1832264 → 1775720 バイト、ARM64 が 1822632 → 1737624 バイト。

`tools/host && tools/unit`、`tools/cell x86_64 x86_64`、`tools/cell x86_64 aarch64`（各 88 件）、`tests/{install-usage,installer-pin,archive-input,bundle-record,installer-linkage,install-digest,install-product,install-large,install-cache,install-coupled}` と両ホスト ELF の検査に合格。
さらに `tests/install-coupled --measure --cache-start` で自作の両 ISA の 164 MiB キャッシュ、サービス、製品、全 CRC、再起動を確認した。

### IP 初回通知とディスク照会の追加比較（2027-01-01）

Windows Server 2025 x64 の 3 記録（`0459d4cb`、`eee5717e`、`d262290b`）で `ipnotify` のハッシュと 42 項目を照合。修正前の差は 12 項目で、登録元のスレッドかどうか 9 件、両方のアドレスファミリーを指定した回数 3 件。修正後の手元の Linux x86-64 では同一 x64 PE と ARM64 PE で 42 項目が一致した。`iporder` は登録関数から戻った時点の通知件数と引数、ハンドルの状態を 54 項目に分ける。Windows での追加の照合は未了。

`tools/host && tools/unit && tests/network-services` で両単体とクライアント・サービスの 4 組。`ipjoin` で登録元と別スレッドの解除完了を検証。`ipqueued` はプールの 2 スレッドを使用中に、登録元で外側 80 件、内側 160 件を処理した。`tests/native-entrypoints --pool`、`tests/{winsock,lock-pool,thread-copies,thread-stacks,service-query,runtime-values}` と両 ELF の監査に合格。

`d262290b` の Windows Server 2025 x64 の `msidiskargs` は手元の旧判定と 5、7、11 番目に差があった。修正後 `tests/install-usage` で両 PE の 16 項目が一致。既存の `msidiskinit` 40 項目と `msisourceinit` 36 項目も一致。Windows 11 日本語版は未検証。

### GetExtendedUdpTable（2027-01-01）

手元の Linux x86-64、`tools/host && tools/unit && tests/network-services`。自作 `udplist` の単体とネットワークサービス併用 4 組で IPv4 / IPv6 の基本行と PID つき行、ソート、件数の変化、短いバッファ、末尾、未バインドと TCP の除外、クローズ後の空表を検査した。同時 4 セッションが同じイベント名とポートを使用し、各 2 プロセスで低いポートと高いポートの担当を交替。8 組とも一致。自分のゲスト PID だけを返し、仲介の `netloop` 単体試験でも別のチャネルの識別子を要求側から指定できないことを確認した。

`tests/{winsock,system-services,service-query,isolation,state-scope,tenants}` と両ホスト用 ELF の監査に合格。`udpsize` の 20 通りは結果コードとサイズ変更の有無だけを記録し、Windows 参照結果と分ける。ARM64 ホストの新しい一覧 API は未検証。

### 付箋を重ねて元に戻す試験（2027-01-01）

[Linux ARM64 の実行](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53177145917/job/164672274837) で、最初の重ね表示を待つ間に画面が一致せず接続終了。手元の Linux x86-64 で `tests/sticky-ui` の両配置、RDP の既存の手順を計 22 回（うち 10 回は重ね表示 3 か所の更新数を記録）実行したが、この失敗を再現できなかった。

変更後は `tests/rdp-check` 内の `tests/rdp/launch.cjs --src sticky` を同じホストで 12 回実行。最初の重ね表示を一度解除して戻す操作、切断復帰、4 枚の個別編集と再起動に合格。1 回あたり 4 か所、計 48 回で差分と全画面再送が同一の期待値に一致した。ARM64 での再発有無と発生原因は未確定。

### IP Helper の初回通知の比較（2027-01-01）

[726a0edb の Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53180936063/job/164684274551) と同じ SHA-256 の `iporder`。修正前に 54 項目中 9 件が相違。初回通知中の値は API とファミリーの全 9 組でマスク 47、手元では 15 だった。書き込みを遅らせる修正後に Linux x86-64 で x64 と ARM64 の両 PE を実行し 54 項目と既存 `ipnotify` の 42 項目が一致した。ARM64 の Windows 参照は別途確認する。

別スレッドが古い登録を解除する `ipjoin` と、外側の出力を保持し内側の 2 回の間で値を変更する `ipqueued` は修正前の両 ISA でそれぞれ 32 と 15 で停止し、変更後はいずれも成功。手元で `tools/host && tools/unit && tests/network-services` の該当試験と `tests/{winsock,lock-pool,thread-copies,thread-stacks,service-query,runtime-values,isolation,state-scope,tenants}` に合格。両ホスト用 ELF の監査に合格。ARM64 ELF の手元の結果はビルドと監査のみ。

### 仮想 UDP 表と所有者の突合（2027-01-01）

Linux x86-64、`tests/network-services`。4 セッションを同時に作り、各セッション内で 2 プロセスが共有ページに各自の Windows 用 PID を書いた。x64 と ARM64 の組み合わせ 4 通りで低いポートと高いポートの担当を交替した計 8 組で、IPv4、IPv6 の両方の行と照合できた。`tests/netloop.c` で要求内の値が所有者にならないことも確認。`tests/{winsock,service-query,system-services,isolation,state-scope,tenants}` と両ホスト用 ELF の監査にも合格。

`297117f4` の Windows Server 2025 x64 で、同一ハッシュの `udpsize` 40 項目中 12 件が変更前と相違。修正後に Linux x86-64 の両ゲストで 40 項目が一致した。Windows では一覧自体の読み取りは行っていない。日本語版 Windows 11 と手元での ARM64 ホストは未検証。

### 大きなサービスの起動と配布物の再確認（2027-01-01）

手元の Linux x86-64。自作の `tests/install-coupled` で `5ad47157` の試験を一時的に親の既定スタック上限（8192 KiB）で実行すると、誤ったサービス名の試験が想定 12 に対して 255 で停止した。従来の 1024 KiB の条件で同一 PE の x64 と ARM64 の両方が通った。変更後は `cb189f4b` の本体で、親の 8192 KiB を保ったまま通常版、`--measure`、`--measure --cache-start` を両ゲストで確認した。サービスと製品の再照会、誤った参照でのロールバック、164 MiB のキャッシュと全 CRC の検査に合格した。

別途 `5ad47157` の `tools/check` を同一の作業ツリーで区間ごとに完走。追加の RDP 試験では外側で指定した 880 秒を配布物の検査が超えたため、当該試験を最初から実行し直した。`tests/rdp-package` で全 21 プロファイル、6 個の自作 MSI、2 個の DLL、両 Linux ELF と Windows 接続設定を確認した。

### Mini FAT の転送回数（2027-01-01）

Linux x86-64。`tests/range.h` の `mini_run` で 4032 バイトの連続する自作ミニストリームを読み、`e9afccfd` の旧カーソルと変更版で比較した。512 バイトと 4096 バイトのどちらでも、リンクの転送は 63 回から 16 回になり、転送したリンクは両方とも 252 バイト。データの転送は各 8 回と 1 回、論理課金は 126 回、総量 4410 で同じ。変更版では転送中のエラー、末尾、離れた物理セクター、キャッシュ済みの循環と残量不足も検査した。`tools/unit` の compound に合格。

`tests/{installer-records,installer-database,installer-inspect,installer-media,installer-cabinet,installer-linkage,installer-pin,install-usage,install-product}` と Linux 両 CPU 用 ELF の監査に合格。転送回数は自作試験での値。別件で、変更前の `b8026c3c` の本体を使った同時負荷下の `install-coupled --measure --cache-start` の記録採取中に終了 254 があり、全体の導入時間の改善は未確認。

### 自作 164 MiB MSI と DLL の命令枠（2027-01-01）

Linux x86-64 上で本体 `15cb67bf` を使用。`tests/install-coupled --measure --cache-slices` は x64 / ARM64 とも 2 枠で終了 255、全領域不変。上限 8 枠では各 5 枠で終了 0。保存した全バイトと CRC が一致し、反対の ISA から製品 1 件、停止中のサービスと実行ファイルの SHA-256 を確認した。`tools/check` に追加した。外部製品の導入可否を表す試験ではない。

既存の `tests/install-coupled --measure` も両 ISA で合格。`--cache-start` は並行ビルド中の ARM64 ゲストで計測器が一度 254 を返した。同じコマンドを再実行して両 ISA で合格した。最初の終了理由と再現頻度は未確定。

### 有限待機の登録と応答（2027-01-01）

Linux x86-64。`tools/unit` 中の `mailbox` は 1 ms と 4294967294 ms の期限と消費枠、0、無期限、既存の期限、即時成立、APC、無効ハンドルを確認した。`localwait` は応答を 1 件だけ用意し、単一待機と信号付き待機の両方で 64 ビット期限を保ち、時計の追加要求がないことを確認した。

`tests/native-entrypoints` の `syncex` と APC、スレッドプール、非同期 I/O、完了ポート、パイプの 94 試験を x64 / ARM64 で実行。`tests/{lock-pool,thread-stacks,wait-packets,thread-copies,many-waiters,service-notices}` と Linux 両 CPU 向けの本体ビルド、ELF 監査も合格。手元の ARM64 ホスト実行と対象の日本語版 Windows は未検証。

### 試験計測での信号識別（2027-01-01）

Linux x86-64。`tools/unit` 後の `tests/measure-report` で子が 0、137、254、255 を返す場合と自分に SIGTERM を送る場合を確認した。通常終了では元の値と 3 列の数値、信号終了では 254 と `signal=15` を確認。ARM64 用計測器はクロスビルドと ELF 監査まで。旧計測器による 254 の記録は判定し直していない。
