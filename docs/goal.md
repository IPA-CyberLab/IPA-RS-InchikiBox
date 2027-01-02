最初の依頼全体に対する作業表。2027-01-02 時点で、日本語版 Windows 11 の完全互換と商用提供は未達である。Tailscale の導入や個別の回帰試験だけでは完了にしない。

対象は日本語版 Windows 11 26H2、26300.10253。2027-01-02 に [Microsoft の一般提供チャネルの一覧](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) を再確認した。エディション、実際の日本語参照機、機器とドライバーの対象一覧は未確定。版に依存しない試験は継続する。

| 最初の要求 | 実装と再現の入口 | 完了に必要な残項目 |
|---|---|---|
| 本体を MIT で公開 | [LICENSE](../LICENSE)、[依存台帳](licenses.md)、`tools/audit sources` | 追加する全構成で原文・由来・推移依存・配布範囲を審査し続ける |
| Windows の部品を同梱しない | 独自のローダー、CPU、API、サービス、GUI。配布の第三者表示を監査 | 顧客アプリ・ドライバーの利用とホスティング権を個別に確認する |
| x64 / ARM64 の同一 PE を両 Linux で実行 | `tools/cell HOST GUEST`、`tests/pe/SHA256SUMS`、[結果表](results.md#実行範囲) | 物理 x86-64 と物理 ARM64 の各 Kubernetes ノードで両列を実測する |
| PE から ISA を自動選択 | `build/inchiki app.exe`、`tests/negative` | 一般アプリが必要とする命令と形式へ拡張する |
| CPU エンジンの方式を比較 | [方式の判断](design.md#実行方式の比較)。両方向を自作インタープリターで実行 | ネイティブ実行・動的変換を隔離と性能の同じ基準で評価する。候補ライブラリーは未採用 |
| CRT なしの合計プログラム | 4 最適化設定の x64 / ARM64 PE、`tools/cell`、`tests/interop` | 実機 4 セルの同一ハッシュを記録する。ビルドや VM 試験を実機の合格に加えない |
| 未知入力と短い読取り | ビルド後の乱数、1～128 バイト、分割パイプ、独立した期待値計算 | 指定参照機で同一 PE を実行する |
| GetStdHandle / ReadFile / WriteFile / ExitProcess | `tests/pe` と仲介プロトコル | 他の入力種別や一般アプリのエラー・副作用まで照合する |
| PE / ABI、再配置、インポート、TLS、例外 | `tests/{negative,interop}`、`tools/unit`、`tests/native-entrypoints` | 完全な PEB / TEB、全巻き戻し形式、一般 DLL のローダー規約を実装する |
| ARM64EC / ARM64X | 通常形式とは別の拒否試験 | 混在 ABI とローダーの実装・独立した合格表が必要 |
| 命令、フラグ、SIMD、アトミック | `tools/unit`、命令・相互運用の自作 PE | 未実装命令、マルチコアのメモリ順序、異なるホストページサイズを検証する |
| NT オブジェクトと Win32 | ファイル、同期、レジストリ、IPC、サービスの自作試験 | 全種別の権限、エラー、寿命、イベント順序を対象ビルドと比較する |
| 未対応動作を診断して拒否 | `tests/{negative,illegal-opcodes,denied-access,lookup-faults}` | 新しい実装にも拒否試験を追加し、成功の固定返却で通過させない |
| ゲストと資源仲介を分離 | `tests/{isolation,tenants,install-tenants}`、seccomp、資源制限 | CNI、CSI、カーネル境界を含む顧客間隔離の実機試験が必要 |
| 同一デスクトップの異種 ISA | `tests/{desktop,owned-document,session}`、`tests/folio-ui` | 実機両ホストで GUI・保存・IPC・再接続を通す |
| 複数プロセス、自作 DLL | `tests/interop`、起動・終了・共有ハンドルの試験 | 一般プロセス生成、異種 DLL 混在規約を拡張する |
| インストーラーとサービス | `tests/install-shortcuts`、`tests/system-services`、自作 MSI 群 | 一般インストーラー、実サービス。Windows 版 Tailscale は [未導入](tailscale-offline.md) |
| ウィンドウ、描画、IME、クリップボード | `tests/folio-ui`、`tests/native-entrypoints`、[操作手順](remote.md) | 対象 Windows の操作、文字処理、描画と観測結果を照合する |
| リモート操作と切断・再接続 | `tests/rdp-check`、`tests/rdp-link`、[RDP 手順](rdp.md) | Windows 標準 mstsc の操作画面到達と利用者の実経路は未確認 |
| ユーザー / カーネルモードのドライバー | `tests/{devices,driver-service}` の自作 PE / SYS | 実デバイスの I/O、割込み、タイミング、必要なカーネル機能を別々に設計・試験する |
| 両 CPU 用 OCI と共通 PE | `tools/oci`、`tests/{pod-matrix,pod-scope,pod-desktop}` | 実クラスタのイメージ、配置、ネットワーク遮断、保存先と再配置を検証する |
| RuntimeClass | [通常 Pod と CRI の区別](deploy.md) | 専用 CRI ハンドラーは未実装。名前の登録だけでは提供した扱いにしない |
| アイドル・操作・切断・複数セッションの計測 | `tools/rdp-profile`、[測定範囲](results.md#性能) | 実機両ホストと実利用クライアントで測定する。欠測値は埋めない |
| x86 / WOW64 / ARM32 | 通常 4 セルの成功から分離する | 対象ビルドの提供範囲に基づく独立した設計と試験が必要 |

起動、操作、保存と再読込、再起動、同時利用、顧客間隔離は [別々の合否](results.md#合否を分ける項目) とする。物理機、対象の参照 OS、実機器がない項目は「未検証」を維持し、実装のある項目も一般互換の合格には読み替えない。

純正の署名や製品の同一性自体を要求する機能は独自実装と衝突する。Microsoft の部品、公式の署名者、認証サービスへの加入を必須にするアプリについては、独自 API で同じ機能を提供できるかという問題と、元の製品として認識されるかという問題を個別に記録する。現時点でそれらの利用条件や提供可否を確定していない。

コンテナ再起動後は Git の差分とビルド済み本体を確認し、ワークスペース内の `build/tmp` と `build/cache` を使う。この環境での作業はビルド・試験を直列にし、ホスト側の仮想メモリを制限する。これらの作業上の設定をゲスト隔離の証拠には使わない。

2027-01-02の追加実装は `16c8280d` の待機マスク、交替間隔とFAT保持、`5f882033` のMSZIPの短い周期と未マップ境界の試験。両コミットともCIのLinux両CPUの全体・RDP回帰が通過した。手元では単体75項目、最新のコンソール176件、MSZIPの3最適化設定、隔離、大型MSI、相互運用と仮想ドライバーの回帰が通過。両CPUのOCIと同一PEを使う試験器、保存・再起動・同時表示・独立セッションのデスクトップ試験も更新した。[結果と再現手順](results.md)、[依存の確認](licenses.md)、[私有媒体の停止箇所](tailscale-offline.md) を版ごとに記録した。追加依存はなく、ゲストPEは同じハッシュを維持する。

次の最小課題は、元のCPU・メモリ・隔離条件を保ったCABと仲介処理の計測、標準mstscの初期接続の原因特定、対象の日本語Windows参照機での同一PE比較、物理両CPUのKubernetesでの4セル実行である。専用CRIハンドラー、一般サービス、実機器とWindowsドライバーの全面実装はその先の未完了項目として維持する。現在のコンテナから接続できる実クラスタ、物理ARM64、日本語の対象参照機は確認できていない。
