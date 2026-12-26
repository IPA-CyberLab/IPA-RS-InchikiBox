# 検証記録

2026-12-26 UTC、[32193c9](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/32193c9043f287c54dcea17907e42c61d6d07bd1)、[実行ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51919979829)。目標は日本語版 Windows 11 26H2 ビルド 26300.10253。テスト環境のOS、CPU表示、対象判定はログに残しています。

## 実行範囲

| 実行環境 | AMD64 PE | ARM64 PE |
|---|---|---|
| 物理x86-64 Linux、Kubernetes | 未検証 | 未検証 |
| 物理ARM64 Linux、Kubernetes | 未検証 | 未検証 |
| 手元のLinux 4.19.0-gvisor、x86-64、GenuineIntel family 6 model 85 | 44/44 | 44/44 |
| GitHub Ubuntu 24.04 x86-64 VM、EPYC 9V45 | 44/44 | 44/44 |
| GitHub Ubuntu 24.04 ARM64 VM、implementer 0x41 part 0xd49 | 44/44 | 44/44 |
| 日本語版 Windows 11 26H2 26300.10253 | 未検証 | 未検証 |
| 補助 Windows Server 2025 Datacenter 26100.34034 en-US x64、EPYC 9V74 | 26/26 | 対象外 |
| 補助 Windows 11 Enterprise 25H2 26200.10251 en-US ARM64、Cobalt 100 | 対象外 | 26/26 |

CPUはOSが公開した値です。ベアメタルへのアクセスはなく、物理CPUの同一性は証明できません。Linuxは全セルでホスト向けELFがその場で解釈実行。英語版の補助試験は対象ビルドの合格に算入しません。Windowsは同一ISAのPEを直接起動しました。Linuxの動作経路にWindowsは入りません。クロスビルドは各Linux環境から両アーキテクチャの静的ELFとOCIを生成する試験で、実行件数に含めません。

- [手元88件](local.tsv)・[Linux CI 176件](linux.tsv)・[Windows 52件](windows.tsv)。入力、ハッシュ、コミット、出力、終了値、時間を1実行1行で保存しました。時刻とCPUは各ランナーの報告値です。手順は [README](../README.md) にあります。
- 各PEに共通13入力と各Linuxセルの生成時未知入力9件。後者はビルド済みPEの検証後に乱数を生成します。共通分は `tools/compare` で同じSHA-256と入力に対する標準出力と終了値を照合し、LinuxとWindowsの104組が一致しました。固定例は改行なしで `ABC → 198 / 198`、`zzzz → 488 / 237`。NUL、0xffの128連続、16バイト境界を含みます。
- [SHA-256一覧](../tests/pe/SHA256SUMS) は各列で共通です。[DLL試験](../tests/dll/SHA256SUMS) は別集計です。ホスト用検査器は実行コードから独立し、合計はゲストが命令で計算します。通常の試験はパイプに書き終えて閉じます。分割書込みも試しますが、スケジューラによる合流はあり得ます。
- Linuxでは両プロセスのseccomp設定と拒否検査の完了後にPEを解析します。WindowsではWindows Firewallの有効状態と個別遮断規則を確認してから開始します。いずれもネットワーク機器による独立したパケット監査は未実施です。

## 性能

`ABC`、`-Oz` 各1回。CLI全体の経過時間で、デスクトップの応答遅延ではありません。

| Linux環境 | ゲスト | 経過 ms | ピークRSS KiB |
|---|---|---:|---:|
| 手元 x86-64 | x64 | 21.716 | 2536 |
| 手元 x86-64 | ARM64 | 17.888 | 3576 |
| CI x86-64 | x64 | 0.517 | |
| CI x86-64 | ARM64 | 0.959 | |
| CI ARM64 | x64 | 0.821 | |
| CI ARM64 | ARM64 | 0.785 | |

[測定器](../tests/measure.c) はCLIの生成前からwait4完了までのCLOCK_MONOTONICと、rusageのユーザー＋システムCPU時間、ru_maxrssを取得します。RSSはプロセス木の同時合算値ではありません。CIのRSSが0報告の行と取得不能なWindowsピーク値は空欄です。Windowsの時間はProcess.Start前からWaitForExit後までで、Linuxとの差を性能優劣とは解釈できません。

[最初期の測定](baseline.tsv) と比較する場合は、未知入力、ホスト負荷と実装機能の差に注意してください。デスクトップの追加測定は下記に別掲します。

## 合否を分ける項目

| 項目 | 確認範囲 | 残る確認 |
|---|---|---|
| 起動 | 自作コンソールと同一ISAの自作DLL、戻り値98 | 一般アプリ、インストーラー、サービス、シェル |
| 操作 | 同期バイト列、矩形描画、仮想キー入力、終了 | IME、クリップボード、リモート |
| 保存と再読込 | ゲスト内で4バイト保存、共有違反、再読込とEOF。別プロセスとの日本語名ファイル共有 | 永続ストレージ |
| 再起動 | 独立CLIを再生成。表示クライアントを再接続 | サーバーの再起動後の状態復元 |
| 同時利用 | x64とARM64をパイプで両方向接続し198→162、8並列の独立I/O、同一画面で2プロセス、名前付きイベント | 同じウィンドウへの複数クライアントからの同時更新 |
| 顧客間の隔離 | フィルタ拒否、外部FD、命令上限、ゲストのsyscall/SVC拒否 | 顧客別Pod、ボリューム・ネットワーク・IPC・共有メモリ・カーネル境界の実地検証 |

壊れたヘッダー、セクション、IAT、再配置、未知API、異種DLL、ARM64EC/X、未対応SIMD・アトミック、ゼロ除算等は[拒否試験](../tests/negative)と[相互運用試験](../tests/interop)で検査します。命令単体ではCBZ/CBNZ、レジスターADD、更新付きSTR、算術フラグ、ページ境界、ハンドル失効を検査します。未対応命令の拒否は命令の互換性を示しません。

### 別集計のファイル試験

[同じPE 2本](../tests/file/SHA256SUMS)を用い、Linux CIの4セル、手元の2セル、Windows補助試験の対応する2セルで [client.c](../tests/file/client.c) の各検査を通過し、終了値0を確認。最初の書込み中に読取ハンドルを開く場合と、既存読取りに対して共有を許可しない場合の両方でエラー32を検査した。Linuxでは同名のホストファイルが変更されないことも確認。Windowsでは専用一時ディレクトリで実ファイルの内容が16進で `13 12 0c 15` になることを照合した。ARM64で必要になった32ビットのSTP/LDPには単独の回帰試験もある。

### 追加の比較試験

- [ファイルとイベント](../tests/session/pair.c) は Linux で読書きの CPU と起動順を変えた 8 組、および同一名を使う独立した 4 セッションで成功。英語版 Windows の補助機では各機の同一 ISA ペアで照合した。ゲスト同士がやり取りする UTF-16LE の値は「日本」。
- [日本語](../tests/nls) の CP932・UTF-8 と UTF-16 変換、[TLS](../tests/tls) の初期値・通知とスロット、[GUI](../tests/gui) の自動終了版は両 Linux と両 Windows 補助機で成功した。Linux の全 Unicode スカラーと文字表の単体試験は内部整合性の検査で、対象 Windows での全数照合は未実施。
- [同時表示試験](../tests/desktop) は両 Linux と手元で成功。異なる ISA の GUI を同じ画面で左右入れ替えてそれぞれキー入力を送り、4 枚の画像の長さ、ヘッダーと最終画面の 5 点の画素、両プロセスの正常終了を検査した。ネイティブの Windows デスクトップとのピクセル比較や遠隔での操作は未実施。

### 2 ウィンドウの操作と再接続

[f02d854](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/f02d85446abe3c1e6838ee9e51f614b312e2f6cc)、[CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51921165059)、[CI 全行](desktop-ci.tsv)、[手元全行](desktop-local.tsv)。この測定では CI の x86-64 は Xeon Platinum 8370C、ARM64 は implementer 0x41、part 0xd49。各セッションは [同一の 2 PE](../tests/gui/SHA256SUMS) を左 x64、右 ARM64 に配置しました。CPU 指定を変えての再ビルドは行いません。

| Linux | セッション | 初期表示 ms | 操作中の合計 RSS / PSS KiB | 入力 p50 / p95 ms | 再接続 ms |
|---|---:|---:|---:|---:|---:|
| 手元 x86-64 | 1 | 24.895 | 16092 / 16092 | 2.445 / 3.457 | 1.099 |
| 手元 x86-64 | 2 | 43.183 | 32084 / 32084 | 2.103 / 2.744 | 1.624 |
| CI x86-64 | 1 | 1.042 | 992 / 723 | 0.298 / 0.355 | 0.127 |
| CI x86-64 | 2 | 1.566 | 1948 / 1330 | 0.365 / 0.435 | 0.881 |
| CI ARM64 | 1 | 1.409 | 968 / 714 | 0.233 / 0.326 | 0.253 |
| CI ARM64 | 2 | 1.650 | 1940 / 1322 | 0.295 / 0.343 | 0.323 |

`tools/host && tools/unit && tools/profile` で再現します。[検査器](../tests/profile.c) が起動前から両領域の初期画素を受け取るまで、各 128 キーの送信から応答フレームの確認まで、切断後の再接続開始から全セッションの直近画面受領までを単調時計で測ります。同時操作時は読み出す順を交互に変えます。通信は同一ホスト内です。端末描画や外部ネットワークの遅延を含みません。

CPU は各セッションの表示仲介、OS 仲介と 2 つの実行プロセスで [/proc/PID/stat](https://man7.org/linux/man-pages/man5/proc_pid_stat.5.html) の utime と stime の合計差分を取り、[AT_CLKTCK](https://man7.org/linux/man-pages/man3/getauxval.3.html) と共に記録します。両 CI の操作区間で 1 セッションが 1 tick、2 セッションが 2 ticks、手元は 36 と 63 ticks です。接続中・切断中の各約 500 ms の待機時はいずれも差分 0 ticks でした。1 tick が 10 ms なので微小な CPU 使用量や短い区間の比率は評価できません。初期表示までの CPU 時間は空欄です。

メモリは各区間直後の [smaps_rollup または smaps](https://www.kernel.org/doc/html/v6.8/filesystems/proc.html) の合算で、RSS は共有を重複計上し、PSS は按分します。ピークではありません。手元の gVisor と CI のカーネルの報告値には大きな差があります。1 回の標本であり負荷保証ではありません。`gh run view 51921165059 --log | tools/profile-log` はホスト別の重複や欠落も検査します。

### クリップボードの比較で検出した差

最初の記録では両 Windows 補助機でコピー元が時間切れでした。[両側を記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51922581171) すると、貼り付け側の手順 18 が先に失敗していました。移動可能なハンドルを渡した側と、データを取得した側のメモリ形式が一致するとの仮定が誤りでした。[変更後の Windows ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51922741782) では両方とも、読取側でポインターとハンドルが同じ、ロック数 0、GlobalUnlock が非ゼロ、最終エラー 0 となり、通知を含めて両プロセスが 0 で終了しました。この回の Linux は TEST AL,AL で停止したため、最小試験を加えて命令を実装しました。

### 仮想領域の確保方法

手元の gVisor で 1 MiB のヒープと 2 MiB の仮想領域を ELF のゼロ初期化領域から非実行・非共有の匿名領域へ移したところ、コンソール 88 件の平均ピーク RSS は [ef549bf で 6,636 KiB](before-arenas.tsv) から [1d0df0b で 3,689 KiB](after-arenas.tsv) に減少しました。同じ実行の平均経過時間は 19.50 ms と 19.59 ms でした。未知入力は各回で異なります。ベアメタルでの差は未測定です。
