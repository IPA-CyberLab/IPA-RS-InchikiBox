# 実装判断と残課題

2026-12-26確認。開始時のmasterはMITのLICENSEのみで作業差分なし。日本語版 Windows 11 の一般提供チャネルを対象とする。確認日の [Microsoft リリース情報](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) により 26H2、26300.10253、2026-12-11 OOB KB5143899 に固定した。UI・地域と言語・非 Unicode 用システムロケールは ja-JP、通常の ANSI コードページは 932 と想定する。エディション固有機能は未確定。更新時は厳密照合条件と参照記録を同時に更新する。比較対象のOSと提供環境を分離する。

## 境界

1. **ビルド**。Cのfreestanding構成を選択した。Rustのno_stdでも構成できるが、コンパイラ組込み関数とターゲット別配布部品の監査が増える。Goの標準構成ではGCとランタイムも配布範囲になる。Cはメモリ安全性を保証しないので、ゲストアドレスから直接ホストポインターを作らず、アクセスを検査し、プロセスとシステムコールも制限する。
2. **ローダー**。[PE/COFF、PE32+](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)の限定プロファイル。ファイル・イメージ各2 MiB以下、4 KiBの仮想ページ、512バイトのファイル整列、昇順のセクションと読取可能なページ、W+X拒否。再配置表と DYNAMIC_BASE を持つ場合は希望ベースから 2 MiB 刻みで空きを探し、ABSOLUTE・DIR64 の順序・重複・境界を検査してから差分を適用する。決定的な試験配置であり ASLR の保証はない。最大15インポート記述子。同一 ISA の自作 DLL 最大 4 本を受け付け、名前と序数、依存先への転送と DLL 間の連鎖を検査する。[一部の API セット](#api-セット経由のインポート) に対応した。[遅延ロード](#初回呼び出しでの-dll-の読み込み) は RVA 形式の一部に対応。署名等の非対応形式は拒否。一般のPE検証器ではない。
3. **ABI**。[MSVC 17系 x64](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170)の整数引数はRCX/RDX/R8/R9と戻り先・32バイトのシャドウ領域後の第5〜13引数。[Windows ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170)ではX0〜X7とスタック上の残りの引数、リンクレジスターX30と16バイト整列のSP。仮想スタックは64 KiB。DWORDは32ビット、アドレスは64ビットのリトルエンディアン。Linuxのsyscall ABIと分離した。可変引数、浮動小数点引数の API 仲介、完全なPEB/TEB、スタック伸長は未対応。限定した静的関数表と仮想巻き戻しの範囲は後述。
4. **CPU**。[Intel SDM Vol. 2、Intel 64](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) と [Arm DDI0602 A64](https://developer.arm.com/documentation/ddi0602/latest/) の整数命令の一部。x64はModR/M、SIB、RIP相対を解釈し、ARM64はSPとZRを区別する。減算の借りとCフラグの向きが逆。ホストのページサイズをゲストのページサイズに使わない。コードは非実行データとして読み、JITキャッシュを持たない。スレッド切り替えを含むメモリ操作と整数 SIMD の試験を行う。コード変更後の再取得と例外の一部を試験する。複数コアの弱いメモリ順序、4/16/64 KiBホストでの実機試験は未検証。
5. **Win32とNTオブジェクト**。プロセスごとの標準ストリーム3個、閉鎖済みハンドル検出、スレッドごとの最終エラー。IATはホスト関数ポインターを持たず、解決済みのゲストゲートだけを許可する。[GetStdHandle](https://learn.microsoft.com/en-us/windows/console/getstdhandle)、[ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile)、[ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess) は同期I/Oと終了に限定。1要求最大256バイトに分割し、読取側のパイプ終端でFALSE、転送数0、エラー109。試験PEはReadFile失敗を終端として扱うため、他の読取エラーの識別は範囲外。[CloseHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-closehandle)、[GetLastError](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-getlasterror)、SetLastErrorの最小実装もある。ブローカー側で管理するファイルと匿名パイプの複製・継承を試験する。全ハンドル種別とエラー経路の一致は未検証。Linux終了値は下位8ビット。診断の255は一般のゲスト終了値と衝突しうるため標準エラーも記録する。

## 実行方式の比較

同一ISAのネイティブ実行は例外、シグナル、直接syscall、ホストメモリへのアクセスとABI遷移を安全に仲介できるまで保留。異種ISA両方向とも小さな命令解釈器で始めた。命令単位の停止位置が分かり、実行可能なページ生成やキャッシュ無効化が不要な代わりに、計算量の多いアプリの性能は未知。動的変換は計測後に検討する。

| 方向 | 比較候補 | 採用前の課題 |
|---|---|---|
| AMD64 → AArch64ホスト | [FEX](https://github.com/FEX-Emu/FEX) のFEXCore | Linux向けエミュレーターからの分離、Windows ABIゲート、対象Arm拡張、JITの権限、保守版とサブモジュールの由来 |
| ARM64 → x86-64ホスト | [Dynarmicの公開フォーク](https://github.com/lioncash/dynarmic) | このフォークはアーカイブ済み。保守元、必要なx86拡張、コールバックと例外、コード生成・推移依存を未確認 |

2026-12-27 に [Raven の構成](https://useraven.org/docs/how-it-works/) と [実行方式](https://useraven.org/docs/how-it-works/execution/) の公開ウェブ版を比較した。参照した文書に版番号の表示はない。CPU が対応する命令を直接実行し、ゲスト内のエージェントが停止理由やレジスターを別プロセスに渡す設計。Linux の [Syscall User Dispatch（6.12）](https://docs.kernel.org/6.12/admin-guide/syscall-user-dispatch.html) はゲストからの直接呼び出しを隔離する機構として使えない。[seccomp（6.12）](https://docs.kernel.org/6.12/userspace-api/seccomp_filter.html) による絞り込みと資源の仲介、セッション間の分離が引き続き必要。両 ISA を扱う現段階では解釈実行を継続する。

[ReactOS の知的財産ガイド](https://reactos.org/intellectual-property-guideline/) の同日公開ウェブ版、特に II.C、V、VI、VIII を確認した。コードの由来をたどれる状態を保つため、比較では自作 PE の入出力を観測し、実装とテストの根拠は公開資料とその観測に限定する。ライセンスやホスティングの可否は利用対象ごとに評価する。

いずれも候補調査のみ。監査済みの版はなく、ビルド・同梱なし。Wine、ReactOS、他プロジェクトのソース、抽出したWindows部品も取り込まない。

[ARM64EC](https://learn.microsoft.com/en-us/windows/arm/arm64ec) と [ARM64X](https://learn.microsoft.com/en-us/windows/arm/arm64x-pe) は専用の拒否試験を持つ。Machine値だけではすべてのハイブリッドを識別できないため、Load Config等を一般形式として黙認しない。[Windows on Armのエミュレーション範囲](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation) に合わせる際は、ビルド別にx86、WOW64、ARM32の可否とDLL遷移を別マトリクスにする。異種プロセス間の標準パイプ連携は混在DLL対応を意味しない。

## 信頼境界

[gVisorのプラットフォーム](https://gvisor.dev/docs/architecture_guide/platforms/) と [脅威モデル](https://gvisor.dev/docs/architecture_guide/security/) を比較した。現状は専用の小さなブローカーである。信頼する起動側が明示した通常ファイルのみを上限付きで読み、ゲスト指定パスをホストで探索しない。親子はアドレス空間を共有せず、標準入力・出力・診断と上限付きのIPCのみを扱う。呼出側が与える標準FD、パス、ホストとツールチェーンは信頼対象。標準FDのソケットは拒否する。端末、通常ファイル、パイプの相手の安全性までは保証しない。

Linux [seccomp(2)](https://man7.org/linux/man-pages/man2/seccomp.2.html) のアーキテクチャ検査とFD別許可リストを使用。子は専用パイプでのread/writeとexit、親はさらに標準I/O、wait4、clock_gettime、[ppoll](https://man7.org/linux/man-pages/man2/ppoll.2.html)。親側の制限が済むと各子へ通知し、各子は自身のno_new_privsとフィルタ設定、拒否検査と通知の受領後にロードする。既定で CPU は各プロセス 2 秒、仮想空間 32 MiB、ゲスト 100 万ステップ、仲介要求 65,536 単位。入力待ちの壁時計上限は試験側のtimeoutとPod期限で別途制御する。CLI単体は入力を閉じない限り待ち続け得る。[Linux 6.8 x86-64 stat](https://github.com/torvalds/linux/blob/v6.8/arch/x86/include/uapi/asm/stat.h) と [asm-generic stat](https://github.com/torvalds/linux/blob/v6.8/include/uapi/asm-generic/stat.h) の64ビット配置だけを使用する。

[保存先の取り違え検査](#保存先の取り違え検査)を追加した。未実装の保護は顧客の本人確認、顧客と永続領域の対応に基づくアクセス認可、実 Pod 間の IPC 名前空間・共有メモリの相互拒否、接続認証、秘密情報分離、監査、DoSとサイドチャネル対策。カーネルの脆弱性やブローカーのバグは脅威として残る。特権Podやホストへのドライバーロードを許可しない。

## 次の最小課題

1. 両ベアメタルで同じ8ファイルを照合し、別セッションのテスト用ファイル・IPC・ネットワークへ到達できないかを実測する。日本語参照機で同じPEと比較し、共有違反、切断時、プロセス終了時のイベント順を照合する。
2. 後述の各実装のうち、PEB/TEB の版差、言語依存の例外処理、複数 DLL 読み込み、スレッドの同期競合、GUI の再描画と日本語 IME の変換確定順を参照機で個別に比較する。
3. ユーザーモード機器はプロトコルとI/O完了、カーネルモードは隔離した独自カーネルモデルでIRP、割り込み、DMAとタイミングを機器ごとに実機比較する。Linux代替機能と元のWindowsドライバーの実行を分ける。純正コンポーネントの存在やMicrosoftによる認証そのものが要件なら、独自実装・非同梱とは両立しないため対象から分離する。

## 一時ファイルの追加範囲

[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) のうち、セッションのメモリ上の作業ディレクトリで、ASCII、仮名、漢字の一部を含む63コード単位以内の相対名、GENERIC_READ・WRITE と DELETE、共有の読み書きと削除、生成方法 1〜5、通常属性、同期アクセスを扱う。UTF-16LEで受け取り英字の大小を区別しない。任意の特殊デバイス、テンプレート、独自セキュリティ記述子は対象外。上限はフォルダーとファイル合わせて 16 件、合計 65,536 バイト、各プロセスでイベント等と合わせて同時に 64 ハンドル。閉じた枠に異なる番号を割り当てる。新しい要求のアクセス権と既存の共有許可、既存のアクセス権と新しい共有許可の両方を切り詰め前に照合する。共有違反はINVALID_HANDLE_VALUEとエラー32を返す。

通常はセッション終了時にデータを破棄する。明示的な `--state` では後述の 2 世代を使う。閉鎖だけではデータは消えない。永続化には、顧客IDとセッションを検証する仲介側のオブジェクト管理が別途必要になる。

## 日本語試験とセッションの対象範囲

- [TEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-teb) と PEB は非公開部分が版に依存する。x64 の GS、ARM64 の X18 から自己参照、初期スタック範囲、イメージ基底、最終エラーと静的 TLS を読めるようにした。初期スレッドの EXE テンプレートはゼロ領域込み 16 KiB まで。プロセスの接続・切断通知をゲストコードで実行する。[TlsAlloc](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlsalloc) などの動的 TLS は 64 スロットまで。オフセットは対象ビルドとの一致を未確認。
- 日本語の既定値と [932 と 65001](https://learn.microsoft.com/en-us/windows/win32/intl/code-page-identifiers) に対する [MultiByteToWideChar](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar) と [WideCharToMultiByte](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-widechartomultibyte) の一部。UTF-16LE、UTF-8、半角片仮名、私用領域等を扱う。[文字表の由来と許諾](licenses.md) を参照。Windows の全 best-fit 変換、異常入力時の置換単位、ロケール別書式、照合、正規化は未検証。
- [CreateEventW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw) で作成したイベントはセッション内で同名、同一オブジェクトになる。手動・自動リセット、[SetEvent](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setevent)、[ResetEvent](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-resetevent)、[WaitForSingleObject](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject) の単一対象の待機、時間切れ、最終ハンドル閉鎖までを扱う。プロセスごとのパイプから所有者を決め、終了時に回収する。
- [RegisterClassW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassw)、[CreateWindowExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowexw)、[GetMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagew)、[DispatchMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dispatchmessagew)、[DestroyWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroywindow) 等は各プロセスに 1 クラスと 1 ポップアップ。作成・表示・投稿・キー入力・破棄の一部をゲスト WndProc が処理する。コールバックは最大 8 段。親は 160×96 または 512×384 の領域を 2 つ管理する。矩形のクリッピング、単色ブラシ、画素読取と表示が対象。標準入力の 2 バイト組は 0 または 1 の領域番号と 1 バイトの仮想キー。表示中の ReleaseDC ごとにヘッダーと RGB 画素を送る。タイトルは UTF-16 で保持する。文字描画と IME は後述の部分実装。シェル、フォーカス、完全な既定処理は未実装。

## 切断と再接続

[seat.c](../src/seat.c) は Linux 上の別の管理プログラム。開いたままにする 2 本のパイプと、所有者 UID・モード 0700・ディレクトリの実体を照合した専用ディレクトリの [Unix ドメインソケット](https://man7.org/linux/man-pages/man7/unix.7.html) を使う。接続元と接続先で SO_PEERCRED を照合する。[accept4](https://man7.org/linux/man-pages/man2/accept.2.html) と [send](https://man7.org/linux/man-pages/man2/send.2.html) を非ブロッキングで処理し、途中の画面の後ろに次の画面の一部を混ぜない。低速な表示側では中間フレームを省く。ゲストにソケットは渡さない。再接続時は直近の完成済み画像 1 枚を送り、既存のウィンドウへ入力を渡す。プロセス終了やホスト再起動をまたぐ復元はできない。

Linux 6.8 の [x86-64](https://github.com/torvalds/linux/blob/v6.8/arch/x86/entry/syscalls/syscall_64.tbl)・[asm-generic](https://github.com/torvalds/linux/blob/v6.8/include/uapi/asm-generic/unistd.h) のシステムコール番号と [arm64 の open フラグ](https://github.com/torvalds/linux/blob/v6.8/arch/arm64/include/uapi/asm/fcntl.h) を確認した。ホスト側の試験用 CLI は信頼された操作者、入力パス、端末と OS アカウントを前提に動く。seat 自体にはゲスト用 seccomp は適用されない。独立した認証済み通信路の設計と実地検証、顧客ごとの OS 身元の分離が必要。

## ヒープと仮想メモリ

[HeapAlloc](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapalloc) と [HeapReAlloc](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heaprealloc) は初期ヒープと最大 15 個の追加ヒープを合わせて、16 バイト整列、合計 1 MiB、512 ブロックまで。解放したブロックを別の割り当てに使う前にゼロ化する。[GlobalAlloc](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globalalloc) の固定と移動可能な領域を分け、移動可能なハンドルに対して [GlobalUnlock](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globalunlock) のロック数と最終エラーを扱う。

[VirtualAlloc](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc) の予約とコミット、[VirtualFree](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree) のデコミットと一括解放、[VirtualProtect](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotect) はゲスト専用の 2 MiB の領域内。[VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery) は後述する他の領域も照会できる。予約境界は 64 KiB、ページは 4 KiB。照会出力は 64 ビットの [MEMORY_BASIC_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-memory_basic_information) を明示的に 48 バイトで記録する。イメージ、スタック等の保護変更は対象外。書込と実行の同時指定、他のプロセスは許可しない。変更後の命令はインタープリターが毎回読み直す。[FlushInstructionCache](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-flushinstructioncache) の範囲と疑似ハンドルを検査し、解釈実行の単体試験で書換えの反映を確認する。ゲストの実行属性は Linux 側の実行権限には対応させない。

## クリップボード

セッション内の [OpenClipboard](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-openclipboard) の排他制御と、[EmptyClipboard](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-emptyclipboard) による所有者の移動を分ける。ウィンドウ未指定で空にした場合はデータを設定できない。[SetClipboardData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclipboarddata) が成功すると移動可能なブロックの所有権を渡す。仲介側は終端を含め 4096 バイト以内の CF_UNICODETEXT を保持し、[GetClipboardData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclipboarddata) の読取側にはローカルの読取専用複製を渡す。各プロセスのビューは閉じるか空にすると破棄する。書込元の終了でデータは消さない。Linux ホストのクリップボードとの共有、形式の自動合成、遅延描画、クリップボード監視用の通知は未対応。

[WM_DESTROYCLIPBOARD](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-destroyclipboard) は [EmptyClipboard の同期通知](https://learn.microsoft.com/en-us/windows/win32/dataxchg/clipboard-operations) として扱う。初回の [Windows 補助試験](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51922131591) では、書込側が [WaitForSingleObject](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject) だけで待ち、両 CPU とも手順 12 の時間切れになった。追加ログでは読取側が先に手順 18 で終了していた。書込側の待機だけでは原因を特定できなかった。元の writer は別の view と組み合わせ、Linux で通知を処理しない待機の時間切れを検査する。別構成 pump では受信側が空にした際、送信側の GetMessageW 内でゲスト WndProc が通知を 1 回受けたことを確認する。呼出側は応答までブロックする。一般の SendMessage、全種類の待機関数、再入・ネストとメッセージ配送順は未検証。

## GDI の日本語文字描画

[OpenType 1.9.1 cmap](https://learn.microsoft.com/en-us/typography/opentype/spec/cmap)、[glyf](https://learn.microsoft.com/en-us/typography/opentype/spec/glyf)、[loca](https://learn.microsoft.com/en-us/typography/opentype/spec/loca)、[hmtx](https://learn.microsoft.com/en-us/typography/opentype/spec/hmtx) に従い、変換段階で監査済み 1 ファイルから 8,231 文字のデータを取り出す。運用時は固定長レコードの境界、幅、順序と Unicode スカラーを検査する。TTF をゲストからは受け取らない。

[TextOutW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-textoutw)、[GetTextExtentPoint32W](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentpoint32w)、[SetTextColor](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-settextcolor)、[SetBkMode](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setbkmode) と背景色等の状態を扱う。上限は 1 回 256 UTF-16 コード単位、文字の幅は 8 または 16 画素、高さは 16 画素。欠字は四角で表示し、不正な UTF-16 は診断して停止する。字形選択、合成文字、縦書き、印刷、サブピクセル処理等は未対応。

## 日本語入力とメモの試験

2026-12-26 確認。Windows 11 26H2 を対象に Win32 Unicode API の一部を実装した。[TranslateMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-translatemessage) の呼び出しに合わせ、ゲストのキューへ [開始](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-startcomposition)、[更新・結果](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-composition)、[終了](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-endcomposition) を積む。入力中の文字数と [ImmGetCompositionStringW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionstringw) が返すバイト数を区別する。[取得](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcontext)・[解放](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immreleasecontext) は各プロセスの単一ウィンドウに限定する。[開閉](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetopenstatus)、[開閉の取得](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetopenstatus)、[元キー](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetvirtualkey)、[変換操作](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immnotifyime) を部分実装した。

ローマ字入力は最大 64 キー。独自の対応表と 21 語の辞書による最長一致で文節を分ける。ひらがな・カタカナ・変換候補の切り替え、取り消し、確定を扱う。学習、文節の境界調整、予測、TSF、複数文脈、修飾キー、JIS 実機のキー配置や純正 IME の辞書・挙動との一致は未検証。純正辞書の同梱は行わない。

[メモ](../tests/editor/note.c) の双方が入力結果を読み、UTF-16LE の「手帳.txt」と CF_UNICODETEXT を介してやり取りする。[操作試験](../tests/notepad) で左右を入れ替えた各 13 画面を固定ハッシュと照合する。正常終了しても ARM64 の確定処理だけが抜ける不具合が見つかった。TBZ/TBNZ のビット番号の下位 5 ビットを命令の 23〜19 ビットから読むよう修正し、[全ビット位置の分岐試験](../tests/bits.c) を追加した。画面ハッシュは独自実装の回帰検出用であり、対象 Windows での比較は未実施。

## 明示的なセッション保存先

2026-12-26 確認。Linux x86-64 と AArch64 の [open(2)](https://man7.org/linux/man-pages/man2/open.2.html)、[flock(2)](https://man7.org/linux/man-pages/man2/flock.2.html)、[pread・pwrite](https://man7.org/linux/man-pages/man2/pread.2.html)、[fdatasync](https://man7.org/linux/man-pages/man2/fsync.2.html)、[seccomp BPF](https://docs.kernel.org/userspace-api/seccomp_filter.html) を使う。起動側が専用のローカル領域を管理する前提。明示したファイル以外へは仮想名を解決しない。作成専用モードは O_EXCL を使う。利用時はすべての子を分離した後に親が開き、所有者・モード 0600・通常ファイル・単一リンク・長さと排他ロックを確認する。末尾のリンクを拒否し、上位ディレクトリは信頼する管理者が固定する。フィルター設定後は保存先の FD に限り親の pread64・pwrite64・fdatasync を追加で許可する。保存先の内容を解釈するのはフィルター設定後の親だけである。

[非同期でないファイルの FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers) は書込権限を検査する。対象は仮想ファイルのみ。成功したハンドルのクローズ、明示フラッシュ、最終プロセス終了時に保留中の変更をまとめて書く。I/O 障害は診断停止。指定がないセッションのファイルはメモリ内に限る。ハンドル、クリップボード、IME 状態、画面、イベントを保存しない。

独自形式 v1 は 128 KiB × 2。世代、使用長、CRC32、件数、UTF-16LE 名と内容を明示した幅で格納する。非アクティブ側の世代を無効にして同期し、本体と検査値を同期し、最後に世代を確定して同期する。読み込み時は最新の確定済み世代を検査し、破損、重複、上限超過を拒否する。CRC は偶発的な誤りの検出用。認証、保管時暗号化、古い世代の消去、分散ロック、電源断後の復旧保証はない。作成したディレクトリエントリの永続化とバックアップは運用側で設計する。共有ストレージや複数顧客での運用は未検証。

## ユーザーごとの設定の一部

2026-12-26 確認。Windows 11 26H2 を参照対象とし、Win32 の [定義済みキー](https://learn.microsoft.com/en-us/windows/win32/sysinfo/predefined-keys) のうち HKCU 直下のサブキーを扱う。ハンドル表はプロセス別、キーと値はセッション別に管理する。[作成](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeyexw)、[オープン](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeyexw)、[クローズ](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regclosekey)、[末端キーの削除](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyw) はハンドルの寿命と区別する。キー削除後の古いハンドルでは更新できない。値の[書込](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetvalueexw)・[読込](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvalueexw)・[削除](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletevaluew) と[明示的な同期](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regflushkey)で[使用権](https://learn.microsoft.com/en-us/windows/win32/sysinfo/registry-key-security-and-access-rights)を確認する。API の状態コードを直接返す。容量照会はバイト単位。バッファ不足時に 234 と必要な長さを返す。

[値の型](https://learn.microsoft.com/en-us/windows/win32/sysinfo/registry-value-types) は NONE、SZ、EXPAND_SZ、BINARY、DWORD、MULTI_SZ、QWORD。変数展開は行わない。実装上限は 24 キー、32 値、値ごとに 1024 バイト、パスと値名は各 63 UTF-16 単位。ASCII の大文字・小文字を同一視し、一部の仮名と漢字を扱う。名前なし値にも対応。保存先を明示した場合、ファイルと同じ世代に含めて書き戻す。キーの重複と親の欠落を検出する。Windows のハイブ、HKLM、別ビュー、ACL、システム既定の設定、変更通知、列挙は未対応。

## 原子的な更新と整数ベクトル

2026-12-26 確認。[Intel SDM 093 Vol. 2・3](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)、[Arm DDI0602](https://developer.arm.com/documentation/ddi0602/latest/)、[Arm DDI0487](https://developer.arm.com/documentation/ddi0487/latest/)、[Arm 102336](https://developer.arm.com/documentation/102336/latest/) の AArch64 命令とメモリ順序が対象。

- AMD64 では LOCK 対象を検査し XADD、CMPXCHG、XCHG、メモリ上の INC/DEC 等を命令内で完了する。比較失敗時も CMPXCHG の宛先に書込権限を要求する。LFENCE・MFENCE・SFENCE は先行アクセスが完了してから次へ進む。
- ARM64 の LDAR/STLR、LDXR/LDAXR、STXR/STLXR、CLREX、DMB に対応。予約はゲストアドレスと幅で識別し、重なる書き込み、明示解除、ストア試行で失効させる。
- SSE/SSE2 と Advanced SIMD の一部について 128 ビットレジスター、ロードとストア、整数の加減算・論理演算、抽出を共通のバイト列で処理する。単精度と倍精度の演算範囲は後述。全拡張には未対応。
- [命令試験](../tests/parallel.c) と同じ [PE の C ソース](../tests/parallel/primitives.c) を用いた観測を分ける。命令解釈器はアクセスを逐次完了させる。別プロセスとの共有ページは仲介側がアクセスを直列化する。複数コアでの弱い順序や実時間での競合は未検証。

## スレッドと同期待ち

2026-12-26 確認。Windows 11 26H2 の [CreateThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread)、[ResumeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread)、[ExitThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitthread)、[GetExitCodeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodethread)、[GetThreadId](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadid)、[Sleep](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleep)、[WaitForSingleObject](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject) を部分実装する。

プロセス内で初期スレッドを含む最大 8 スレッドに 64 KiB ずつのスタックを割り当て、512 命令ごと、明示的な譲渡、同期・終了時に切り替える。x64 の GS、ARM64 の X18、整数、フラグ、SIMD、TLS、最後のエラーをスレッド別に扱う。切り替え時は ARM64 の排他予約を破棄する。PE の静的 TLS は各スレッドで初期化し、[ロード時通知](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain) の実行中は切り替えない。スレッド ID はセッション内で割り当て、終了を待つハンドルは明示クローズまで維持する。

アクティブなスレッドがない場合、ブローカーがイベントと絶対期限をまとめて待つ。実行可能なスレッドがあれば待たず、準備のできた全スレッドを通知する。自動リセットは一つの待ちだけで消費する。ゲストは Linux の時刻取得、待機、スレッド生成のシステムコールを発行できない。ホスト上での真の並列実行、優先度、スタック拡張、複数スレッドが生きている場合の標準入力待ち、DLL 通知内の同期は未対応。既存の CPU 時間と命令数上限は全スレッドの合計に適用する。

## DLL と EXE のロード時通知

2026-12-26 確認。[DllMain](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain)、[GetModuleHandleW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandlew)、[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress)、[LoadLibraryW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryw)、[FreeLibrary](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary) の一部が対象。ロード済みの静的な依存 DLL ごとに動的参照の追加と解放が可能。名前によるホスト探索は行わない。DLL の API インポートを解決し、静的 TLS は DLL と EXE で別スロット、合計 16 KiB まで。プロセスの初期化に失敗したら診断して停止する。実行プロセスへ別 ISA の DLL を混在させない。

[試験](../tests/modules) は DLL の TLS 通知、DllMain、EXE の TLS 通知を 1 バイトずつ出力し、プロセス開始、子スレッド開始、スレッド終了、プロセス終了の順序を比較する。各スレッドで関数名と序数から解決した関数が同じ TLS データを扱えるかも確認する。例外時の後処理、複数 DLL 間でのローダーロック、実行途中のマッピング変更には未対応。

## サービス構成と状態通知

2026-12-26 確認。対象は Windows 11 26H2 の Win32 サービスで、専用プロセスで要求時に開始する 1 本に限定する。[OpenSCManagerW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openscmanagerw)、[OpenServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openservicew)、[アクセス権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights)、[CreateServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew)、[DeleteService](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-deleteservice)、[CloseServiceHandle](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-closeservicehandle) をセッション内だけで扱う。登録名を省いた場合は空の管理表から始める。作成要求のイメージは仮想パス `C:\Inchiki\` の直下で管理者が選択したファイル名と一致するものに限る。自作試験では CLI で登録済みの構成を使う。登録・削除とハンドル失効は [仲介側の単体試験](../tests/scm.c) で確認する。

[StartServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew) まで2番目のワーカーはゲスト命令を実行しない。セッション作成時に確保しておくことで、隔離後にプロセス生成を許可せずに済む。[ディスパッチャー](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatcherw) はアプリのメインスレッド、[ServiceMain](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lpservice_main_functionw) はその子スレッドとして動作する。開始要求への応答はこの作成後とする。[ハンドラー登録](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexw)、[制御要求](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlservice)、[状態の報告](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-setservicestatus)、[状態の照会](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) をブローカーが仲介する。[状態遷移](https://learn.microsoft.com/en-us/windows/win32/services/service-status-transitions) は停止、開始処理中、実行中、停止処理中に限る。制御要求は状態報告と停止の2種類で、ハンドラーが戻るまで呼び出し元を待たせる。

この試験は Linux の仮想サービス専用。ホストのサービス登録、別アカウントでの実行、共有プロセス、依存サービス、再起動ポリシー、永続設定、ネットワーク管理は扱わない。実 Windows への登録や制御は自動参照試験に含めていない。

## 関数表とスタックの仮想巻き戻し

[MSVC 17 の x64 例外処理](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170) と [ARM64 の例外処理](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170) を参照した。PE32+ の例外ディレクトリはモジュール別に 4,096 件まで受け取る。コード範囲、重複、整列、表の保護、復元列と長さをロード時に検査する。ゲストの表・アドレスをホスト OS の例外処理に登録しない。

[RtlCaptureContext](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlcapturecontext) は [x64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context) と [ARM64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-arm64_nt_context) の別々のレイアウトでゲスト整数・フラグ・SIMD 状態と復帰 PC・SP を渡す。[RtlLookupFunctionEntry](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtllookupfunctionentry) は静的表の二分探索、[RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind) は通常フレーム 1 個の復元を行う。x64 版 1 の割当、PUSH、フレームポインター、整数・XMM 保存、復帰途中の ADD・POP・RET を対象にした。ARM64 は packed の標準フレームの一部と xdata 版 0 のスコープ、save_next、整数・D レジスターの保存位置を扱う。各復元列は 128 手順まで。ゲストの ARM64 CPU は FEAT_PAuth を持たず、[HINT 領域](https://www.kernel.org/doc/html/latest/arch/arm64/pointer-authentication.html) の XPACLRI は状態を変更しない。

[試験 PE](../tests/unwind) は LLVM 18.1.3 の `-Oz -funwind-tables` で各 ISA 一度だけ生成した。実行中の 2 段の戻り先をゲスト自身が照合する。[別の単体試験](../tests/frames.c) は関数の途中での復元を検査する。動的関数表、履歴キャッシュ、チェーン、言語依存ハンドラー、全エピローグ形式、デバッグレジスターや浮動小数点環境の完全な保存、PAC と SVE、Windows 全体の例外ディスパッチは未対応。

## ベクター例外

Windows 11 向け [AddVectoredExceptionHandler](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredexceptionhandler) と [RemoveVectoredExceptionHandler](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-removevectoredexceptionhandler) はプロセスごとに 16 件。先頭と末尾の挿入順を保ち、配送中に解除された登録を呼ばない。新規登録は次の配送で扱う。[RaiseException](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raiseexception) の引数、AMD64 の INT3 と 32 ビット DIV、ARM64 の BRK #0xf000 を [EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record) にし、ゲストスタック上の CONTEXT とセットで [ハンドラー](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nc-winnt-pvectored_exception_handler) に渡す。探索を続ける場合は 0、再開は −1。継続不可なら元のレコードを指す STATUS_NONCONTINUABLE_EXCEPTION を送る。ネストは 4 段まで。

[例外 PE のソース](../tests/veh/client.c) から生成した [配送順試験](../tests/ordered) は 64 ビット引数の保持、先頭と末尾の順番、解除後の再送出、ブレークポイント位置の書き換えを検査する。[単体試験](../tests/vectored.c) は配送中の解除、上限、親レコードも検査する。RaiseException 内のアドレスは自作 API ゲート、再開位置は呼び出し元で表す。Windows 内部の PC とは異なる。未処理例外は診断して停止する。デバッガー、全レジスター状態、言語別 SEH は未対応。

## スレッドとウィンドウ通知

Windows 11 の [GetMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagew)、[PeekMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-peekmessagew)、[PostThreadMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postthreadmessagew) を参照。最大 8 スレッドの各 64 件のキューを分離。待機では API の戻り先と引数を保持し、ローカルの投稿、キー、クリップボードの通知または期限で起こす。時刻と入力は仲介プロセスだけが Linux から取得する。復帰時にゲストポインターを検査し直す。作成前のキューや無効なスレッドへはエラー 1444 を返す。範囲とウィンドウの絞り込み、WM_QUIT、[メッセージ時刻](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagetime) に対応。

[SetTimer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-settimer) はプロセス内 16 本まで、10〜2,147,483,647 ms。期限後の取得時に WM_TIMER を生成する。[KillTimer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-killtimer) 後もキュー上のメッセージは残す。[DispatchMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dispatchmessagew) はタイマー手続きがあればゲスト内で実行する。ウィンドウは各プロセス 1 個、スレッド投稿は同一プロセス内のみ。入れ子のメッセージ待ち、外部ウィンドウへの送信、PM_QS フィルター、すべての OS 通知順の一致は未対応。

[QueryPerformanceCounter](https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter) は 10 MHz の仮想カウンター。[GetTickCount64](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-gettickcount64) と同じセッション開始を起点とする。UTC の [FILETIME](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-filetime) は 1601 年からの 100 ns 単位で、[clock_gettime](https://man7.org/linux/man-pages/man2/clock_gettime.2.html) の REALTIME を変換する。通常と精密版の刻み幅の再現は未検証。[テスト PE](../tests/pump) は UI 待機中に作業スレッドがウィンドウと UI スレッドに投稿し、逆順で取得、再確認、タイマーと終了処理を行う。

## ファイル更新と削除待ち

[SetFilePointerEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) はハンドル別に 64 ビットの位置を記録する。EOF を超える位置、負の相対シーク、[GetFileSizeEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfilesizeex)、[SetEndOfFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setendoffile) の結果を別々に検査する。容量超過の書き込みは 112 で失敗し、拡張した隙間はゼロで埋める。未定義の拡張部分から過去のデータが露出しないための選択である。

[DeleteFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-deletefilew) は全プロセスの共有許可を調べる。削除待ち中は既存ハンドルを存続させ、保存世代から外す。最後の参照がなくなると解放し、別のファイルを詰める際はその開かれたハンドルの参照も更新する。[MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw) の置換、[CopyFileW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-copyfilew) と通常ファイルの属性・種別を扱う。コピー・移動先が開いている場合は保守的に共有違反。複数ドライブ、ACL、圧縮・暗号化属性、非同期 I/O と NTFS のディスク上の表現は未対応。

[置換試験](../tests/replacement) は両方向の書き手と読み手で `保存.bin` を更新し、仮想ファイル名が Linux 作業ディレクトリに出ていないことも検査する。Windows 比較機では専用の一時ディレクトリ内だけで実行する。

## 名前付き同期オブジェクトと複数待機

[WaitForMultipleObjects](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects) と [同期オブジェクトの権限表](https://learn.microsoft.com/en-us/windows/win32/sync/synchronization-object-security-and-access-rights) を参照した。各セッション内でイベント、ミューテックス、セマフォの計 32 個を同じ名前空間に置き、生成・再オープンを区別する。待機 1 回につき 1〜64 ハンドル。全ハンドルの種別と権限の検査後、単一の仲介プロセス内で状態を確認する。いずれかを待つ場合は最初の成立位置、全部を待つ場合は全成立の時だけ資源を取得する。待機中の重複ハンドル、全待機で同じ同期対象を指す複数ハンドルは拒否する。終了したスレッドは明示的な通知で待機可能になる。

[ミューテックス](https://learn.microsoft.com/en-us/windows/win32/sync/mutex-objects) はスレッドごとの再帰取得と解放、所有者の終了に伴う放棄を実装。[ReleaseSemaphore](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-releasesemaphore) は以前の個数を返し、上限超過時には状態を変更しない。名前は大文字小文字を区別し、セッションをまたがない。グローバル名前空間、セキュリティ記述子、継承、待機順の公平性は未対応。

[単一 PE](../tests/sync) は権限、タイムアウト、放棄、イベントの消費とスレッド終了を検査する。[2 プロセス](../tests/ownership) は先に作成した側に初期所有権を与え、他方がその終了を待つ。[tests/abandon](../tests/abandon) は同じ名前でゲストの組み合わせ 4 通りを別セッションに並べ、各組の出力順を照合する。

### セッション内の名前付き共有メモリ

2026-12-26 確認。Windows 11 26H2 を対象に、[名前付き共有メモリ](https://learn.microsoft.com/en-us/windows/win32/memory/creating-named-shared-memory)、
[アクセス権](https://learn.microsoft.com/en-us/windows/win32/memory/file-mapping-security-and-access-rights)、
[MapViewOfFile](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile)、
[UnmapViewOfFile](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-unmapviewoffile)、
[VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery) を参照。
ページファイル相当の領域とファイルを基にした領域を合わせてセッションごとに最大 8 個持ち、各プロセスが同時に開けるビューは 8 個。命名規則はイベントと共通。ハンドルとビューで参照数を別々に増減し、最終解放後に再作成した記憶域をゼロにする。

仲介プロセスだけが内容を保持し、各命令は先頭アクセスから最大 32 バイトを取得する。書き戻せる範囲とアクセス元を仲介側でも検査する。他の共有メモリ命令は完了まで保留する。x64 の LOCK 操作中に他方が割り込むことを防ぎ、ARM64 は LDAXR 以降の同じセクションへの書き込みを世代番号で検出して STLXR を失敗させる。監視範囲は同じセクション全体。異常終了時には保留を解き、2 秒以内に完了しない場合にはセッションを停止する。Linux の共有メモリやホストページの実行権限は渡さない。

ページファイルに対応する 1 領域は 1〜65,536 バイト、オフセット 0、読み取り専用または読み書き。匿名の領域は 4 KiB 単位に切り上げ、ファイルや Win32 で明示したビューの末尾を越える操作は拒否する。命令以外では ReadFile・WriteFile のデータバッファを分割して転送し、待機中は占有しない。任意の API 引数、実行権、コピーオンライト、セキュリティ記述子は未対応。競合の再現は [tests/mapping.c](../tests/mapping.c)、同時利用は [tests/sections](../tests/sections) を参照。

[オブジェクトの寿命](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/life-cycle-of-an-object) の一時オブジェクトの規則に合わせ、開いたハンドル数と総参照数を区別した。ハンドルがなくなれば名前を外し、同名のオブジェクトを再作成できる。古いビューは以前のページを参照し続ける。元の PE はハンドルを先に閉じるため、単独起動で手順 5 の終了コードを照合する。2 プロセス用には同じ自作ソースに `-DHOLD_NAME` を指定し、相手の処理終了までハンドルを保持する [別設定](../tests/sharing) を使う。両設定を混ぜずに各 ISA の SHA-256 を固定した。

## 親子プロセスと引数

2026-12-26 確認。Windows 11 26H2 の [CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw)、[PROCESS_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-process_information)、[ResumeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread)、[GetExitCodeProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess) を参照。作成前に指定された子 PE を Linux 側が開き、専用の実行プロセスを準備する。許可した仮想名と要求を仲介側で照合するまで子の PE を実行しない。`CREATE_SUSPENDED` の場合は親からの再開を待つ。追加のホストファイルを開く権限もプロセスを増やす権限も渡さない。

[PEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-peb) から [RTL_USER_PROCESS_PARAMETERS](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-rtl_user_process_parameters) の ImagePathName と CommandLine へつなぐ。Linux のディレクトリ名は渡さず仮想の `C:\Inchiki\` を使う。[GetCommandLineW](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinew) と [GetModuleFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulefilenamew) から取得できる。親は子のプロセスと初期スレッドを別々に待機・照会・閉鎖できる。子の 32 ビットの終了値を通知し、仲介側が Linux の終了を確認後にプロセスをシグナル状態にする。親が未起動の子を残して終了した場合は待機中の実行プロセスも破棄する。

各子の起動はセッション内で 1 回、引数は終端を除いて最大 511 UTF-16 単位。起動パスはファイル名または仮想の絶対パス。検索パス、名前付きデスクトップ、子からの孫の起動は未対応。子の失敗を Linux での通常終了と混同しないよう、未実装命令などで終了通知が来なければセッションを停止する。

[起動試験](../tests/launch) の ARM64 バイナリで、起動情報の初期化と待機配列作成が MOVI と EXT で停止した。LLVM 18.1.3 の逆アセンブルと別の即値を使うアセンブルで符号化を照合し、[単体試験](../tests/parallel.c) に即値展開、部分レジスターのゼロ化、上書きする元と先が同じ場合を追加した。

## 仮想装置への同期 I/O

2026-12-26 確認。Windows 11 26H2 の 64 ビット向けに [DriverEntry](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-driver_initialize)、[DRIVER_OBJECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_driver_object)、[DEVICE_OBJECT](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_device_object)、[IRP](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_irp)、[IO_STACK_LOCATION](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_stack_location) の公開フィールドと配置を参照した。使用する部分を独自に定義し、ゲスト側のオフセットをコンパイル時に検査した。対象ビルドの非公開部分との一致は未検証。

- カーネルモード向けにリンクした [試験用 SYS](../tests/device/journal.c) を専用プロセスの命令解釈器で実行する。ホストの特権は付与しない。Native サブシステムは `--device` と `--driver-service` の 2 本目だけで受け付け、ntoskrnl.exe の輸入名はこの役割だけに解決する。通常のユーザー空間 DLL を混在させない。初期化で [IoCreateDevice](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iocreatedevice) と [IoCreateSymbolicLink](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iocreatesymboliclink) が成功した後にアプリを解放する。装置名はセッション限定。Linux の装置・ファイルへは転送しない。
- 仲介プロセスが [制御コード](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/defining-i-o-control-codes) の型、権限、転送方式と長さを検査する。排他オープン 1 個、同期要求 1 個、最大 256 バイト。ReadFile と WriteFile は [バッファード I/O](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/using-buffered-i-o)、[DeviceIoControl](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-deviceiocontrol) は [METHOD_BUFFERED](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/buffer-descriptions-for-i-o-control-codes) に限定する。各側へコピーするのは値と許可したバイトだけ。装置固有の交換処理は試験ドライバーに実装した。
- ドライバー側で要求を生成し、[Dispatch](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-driver_dispatch) を呼ぶ。[IofCompleteRequest](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iocompleterequest) の回数、返値、転送量を検査し、完了後の IRP とバッファ参照を無効化する。閉鎖時とアプリ終了時は [CLEANUP](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/irp-mj-cleanup)、[CLOSE](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/irp-mj-close) の順。最後に [Unload](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-driver_unload) を呼び、リンクと装置を削除できたかを確認する。状態値の対応は [RtlNtStatusToDosError](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlntstatustodoserror) の別のユーザー空間試験に分離した。
- この試験は同一セッション内の異なる PE 間の I/O であり、異種 DLL の同一プロセス内ロード、Windows での異種ドライバー実行を示さない。このモードでは実機デバイス、署名検証、PnP、電源、複数層、保留、取消、割り込み、IRQL、DPC、DMA、KMDF と UMDF は未対応。ユーザーモードドライバーは UMDF のホストとキュー、参照寿命を独立に検証する。純正 OS や署名基盤が必須な機器はその要件を解決するまで対象に含めない。

## 自作インストーラーと保存済み PE の起動

2026-12-26 確認。Windows 11 26H2 向けに [CreateFileW の CREATE_NEW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) と [RegCreateKeyExW の disposition](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeyexw) を使う。[セットアップ](../tests/installer/manage.c) 自身が埋め込み PE を書き、HKCU に日本語の文字列と起動回数を作成し、CreateProcessW を呼ぶ。既存のキーを上書きしない。初回起動に失敗すると作成したファイルとキーを削除する。[削除用 PE](../tools/installer-probe) は題名と全バイトを照合した後で削除する。合否判定は自作の定型手順に限る。電源断をまたぐトランザクション、MSI、インストーラーの権限昇格や再起動要求、署名と発行元の検証は未対応。

`--volume-child` はセッション内で新しい PE を実行するとき、`--installed` は保存後に再起動するときに使う。運用側の指定した承認用 PE と仮想ファイルの名前・サイズ・全バイトが一致するまで起動しない。起動時に渡す承認用 PE は信頼できる配布元で別途管理する必要がある。仲介側は実行中の仮想ファイルの書き換え・削除を禁止し、対象プロセスのパイプへ 1 回だけその内容を返す。実行側は受け取ったバイトを通常のローダーで検査する。上限は他のファイルを含めセッション合計 64 KiB。起動時の単発の読み出しは通常の入出力枠から独立させる。試験で生成する viewer.exe は 2,048 バイト。

[文机のインストーラー](../tests/package/setup.c) は 14,336 バイトの x64 版と 14,848 バイトの ARM64 版を保存し、各ファイルを FlushFileBuffers で確定する。2 個目の作成に失敗した場合は 1 個目も削除する。削除時は 2 個とも一括で照合してから削除を始める。途中で強制終了した場合や外部からの競合で片方だけ残る場合がある。Windows での照合は専用の一時ディレクトリに限る。

`--installed --desktop-wide` は仲介プロセスで両ファイルを照合し、両方が確定してから最初の実行を許可する。単一の仮想ファイルを両側に二重に指定することは未対応。[改変試験](../tests/install-folio) は保存済み PE の末尾 1 バイトを変え、正常な CRC を再計算しても両側で起動を拒否することを確認する。実行中に削除や上書きを拒否しても、ホストの管理者が参照用ファイルと保存領域の両方を改変すれば防げない。

x64 版の起動で停止した `SHL EDI,2` を [単体試験](../tests/bits.c) に追加した。[Intel SDM Vol. 2 版 093](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) のシフト・回転命令を参照し、即値、CL、1 の形式を検証した。複数ビットのオーバーフローフラグなど仕様上未定義の値は比較対象から外す。

## マウスとウィンドウ間のドラッグ

2026-12-26 に Windows 11 デスクトップ向けの [WM_LBUTTONDOWN](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-lbuttondown)、[GetMessagePos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagepos)、[GetCursorPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getcursorpos)、[ScreenToClient](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-screentoclient)、[ClientToScreen](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-clienttoscreen) を確認。入力が発生した時の画面座標を MSG.pt に持たせ、マウスの lParam はクライアント左上からの符号付き差にする。現在位置と取得済みメッセージの位置は別に保持する。

[SetCapture](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcapture) の対象はセッション内に 1 つ。表示済みウィンドウの所有スレッドが要求できる。他プロセスが既に捕捉している間の奪取は拒否する。[ReleaseCapture](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasecapture) で解放すると [WM_CAPTURECHANGED](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-capturechanged) を同期通知する。押下中の接続断は、試験端末の方針として [WM_CANCELMODE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-cancelmode) で中止する。既定処理で捕捉を解き、再接続時に意図しない保存が起こらないことを試す。複数の重なった窓、前景切替、ダブルクリック、ホイール、タッチ、DPI 仮想化は未対応。

[自作ボタン](../tests/buttons/menu.h) が座標変換、当たり判定、ドラッグ時の色とコマンドの選択を担う。x64 版で停止した DIV CL を [単体試験](../tests/bits.c) に追加した。[Intel SDM Vol. 2 版 093](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の DIV、IDIV、MUL、IMUL、NEG、NOT、TEST と符号拡張命令を実装。8 ビットの除算は AX を被除数に取り、商を AL、余りを AH に返す。64 ビットの除算は上位語がある場合に桁ごとに計算し、追加のコンパイラーランタイムをリンクしない。除数 0 と商の範囲外はゲストレジスターを更新する前に例外へ送る。

## 名前付きパイプ

2026-12-26 に確認した Windows 11 の [CreateNamedPipeW](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createnamedpipew)、[待機と読み取りモード](https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-type-read-and-wait-modes)、[ConnectNamedPipe](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-connectnamedpipe)、[切断とフラッシュ](https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-operations)、[PeekNamedPipe](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-peeknamedpipe) を基にした。セッション内の `\\.\pipe\` だけを受理する。ホストの FIFO や SMB に接続しない。名前の ASCII 大小文字を区別しない。サーバーとクライアントの読み取りモードと権限を別々に管理する。接続前にクライアントが開いた場合は 535、使用中は 231、待機期限は 121。切断操作で前のクライアントを無効化し、未読バイトを削除して次の接続に渡さない。

[GetNamedPipeInfo](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-getnamedpipeinfo) の flags には型と端のほか、ローカル限定ビット 8 が残った。[Windows の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51940685096) で確認したため、初期の見込みを修正した。[クライアント](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnamedpipeclientprocessid) と [サーバー](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnamedpipeserverprocessid) の ID は接続したワーカーのゲスト PID に基づく。同じプロセス内で双方のハンドルを作る場合もある。

1 つの仲介プロセスで 8 インスタンス、各方向に 4096 バイト、64 メッセージを上限とする。容量指定は通知用のヒントとして保持する。読み取り待ち、満杯の書き込み、フラッシュ、接続と空きの待機は、要求をゲストスレッドごとに仲介側に保持してスケジューラーで待つ。一度完了した結果を同じスレッドが回収する。短い読み取りでは受信したバイト数と ERROR_MORE_DATA を同時に返す。指定容量を超える書き込み、リモート接続、セキュリティ記述子、なりすましと実際の Windows ACL は未対応。制限付きの動作を無制限のパイプとみなさない。

[CreatePipe](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createpipe) の継承なし・既定セキュリティでは、検索できる名前を付けずに読み出し用と書き込み用の 2 ハンドルを同時確保する。書き込み側を閉じた後も残りのバイトを読み出せる。空になった後の読み取りは失敗し 109 と 0 バイトを返す。[GetNamedPipeHandleStateW](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-getnamedpipehandlestatew) は読み取り・待機モードとインスタンス数を返し、ユーザー名やネットワーク固有の欄は 50 で拒否する。

ARM64 版で停止した USHLL と直後の XTN を [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の A64 レーン構成と LLVM 18.1.3 のエンコード出力に照らして実装した。符号の有無、上半分からの拡張、上半分への縮小、入出力の同一レジスターを [命令試験](../tests/parallel.c) で検査する。

### 非同期の名前付きパイプ

2026-12-27、Windows 11 26H2 の x64・ARM64 が対象。Microsoft の [パイプの同期と非同期](https://learn.microsoft.com/en-us/windows/win32/ipc/synchronous-and-overlapped-input-and-output)、[接続](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-connectnamedpipe)、[切断](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-disconnectnamedpipe) と [NTSTATUS の定義](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) を参照した。

- サーバーとクライアントは別々に非同期を指定する。複製は端点と完了ポートの関連付けを共有する。非同期の端点のプロセス間継承はエラー 50。非同期で開いた端点には転送ごとに個別の `OVERLAPPED` が必要。処理中の構造体とバッファーはアプリが有効に保つ。
- [仲介プロセス](../src/pipepending.h) は要求を 1 プロセス 16 件、1 件 4096 バイトに制限する。待ちが必要なら発行を受理して 997 を返す。接続世代、端点、スレッド、イベントへの参照を保持し、完了ポートの空きは受理前に確保する。書き込み内容は受理時にコピー。転送量は発行時に上限まで計上するので、回収時には呼び出しだけを計上する。
- [ゲスト側](../src/pipeasync.h) がバッファーと完了関数のゲスト仮想アドレスを保持し、完了順に結果を受け取る。イベントの消費前に読み取りデータを反映する。戻り後のバイト数出力引数には書かない。完了関数を使う場合は発行元スレッドの APC 枠を保持する。保留のままループする PE には最大 4096 命令ごとに確認を入れ、待機中は仲介側から起こす。
- [CancelIo](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelio) は呼出スレッドの要求、[CancelIoEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex) は同じプロセスの指定要求または全件を対象にする。要求が見つからない拡張版は 1168。受理した取り消しは 995 として完了する。実際の装置で取り消しと転送が競合するタイミング、共有 ACL、遠隔の名前空間には未対応。

### 標準入出力を親から子へ渡す

2026-12-26 確認。Windows 11 デスクトップ向けの [継承規則](https://learn.microsoft.com/en-us/windows/win32/procthread/inheritance)、[入出力のリダイレクト](https://learn.microsoft.com/en-us/windows/win32/procthread/creating-a-child-process-with-redirected-input-and-output)、[STARTUPINFOW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-startupinfow) を参照した。既定のセキュリティ記述子で作ったパイプに [SetHandleInformation](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-sethandleinformation) で継承と閉鎖保護を設定し、[GetHandleInformation](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-gethandleinformation) で照会する。[DuplicateHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-duplicatehandle) は現プロセス内の同一アクセス権の複製に限定する。

継承を指定した親のハンドルのうち、継承可能なものは子の同じ番号で同じオブジェクトを参照する。現時点の対象はセッション内のファイル、パイプ、共有セクション、同期オブジェクト。STARTF_USESTDHANDLES の入出力とエラー出力はファイルまたはパイプで試験する。仲介側で継承可否と向きを起動前に検査し、子の従来の標準ストリームを無効化する。Linux の FD は渡さない。末端ごとの最後の参照がなくなるまで対向側に切断を通知しない。ゲスト内のハンドル枠はプロセスあたり通算 64 個。別プロセス指定での複製、権限変更、明示的な継承リスト、実 ACL は未対応。

親の初期化で ARM64 の `stp q1,q1,[sp,#96]` が停止した。[単体試験](../tests/parallel.c) で再現後、[Arm DDI0602 A64](https://developer.arm.com/documentation/ddi0602/latest/) の SIMD ペア転送を実装。2 レジスター合わせて最大 32 バイトの範囲を検査し、アドレス更新と S・D 読み込み時の上位クリアを試した。[共有ページ末尾](../tests/mapping.c) でも範囲内で完了する。

[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) の独立したオープンごとに仲介側で 64 ビットの現在位置を確保する。複製と継承の場合は元のハンドルと同じ現在位置を参照する。元のプロセスの終了後も位置は残る。[SetStdHandle](https://learn.microsoft.com/en-us/windows/console/setstdhandle) と [GetStdHandle](https://learn.microsoft.com/en-us/windows/console/getstdhandle) は標準ハンドル表の値を更新・取得し、実際の I/O でハンドルの有効性と権限を検査する。明示的な子のリダイレクトでは仲介側の権限検査も維持する。既定の標準ストリーム自体の複製は対象外。

## 手元で確定した日本語の入力

2026-12-26 確認。Windows 11 の Unicode ウィンドウに対する [WM_CHAR](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-char) の wParam は UTF-16 単位。確定済みの文字を直接キューに入れ、キーの再変換を避ける。繰り返し数は 1 で、実キーボードのスキャンコードやキーの上下を再現しない。ローマ字をゲストの IMM で変換する別経路は従来通り。手元の IME の変換候補や辞書をゲストの互換機能として数えない。

ブラウザーの入力欄、または端末の行頭 `0:` と `1:` を使い、1 回に 16 文字まで送る。先頭バイトは 0xc0 または 0xc1、次は予約値 0、末尾 2 バイトはリトルエンディアン。1 文字 1 レコードとして扱える BMP 範囲に限定し、サロゲート、C0/C1 制御文字、DEL、U+FFFE、U+FFFF を拒否する。メモは 1 文字ずつ描画するため、補助平面の文字の対応時には UTF-16 の対を保持してからの再描画が別途必要になる。

[OpenType 1.9.1 の欠字表示の推奨](https://learn.microsoft.com/en-us/typography/opentype/spec/recom) を参照し、IB16 にない字は自作の中空の四角で描く。測定と描画の幅は共に 16 画素。診断はセッションで一度だけ出し、入力文字は表示しない。文字列とファイルは変更しない。

### CPU のアクセス違反

2026-12-26 に [Windows 11 のページ保護](https://learn.microsoft.com/en-us/windows/win32/memory/memory-protection-constants)、[EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record)、[VirtualProtect](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotect) を確認した。ハンドラーがあるとき、ゲスト命令のメモリアクセス拒否を 0xC0000005 として通知する。パラメーターは操作種別（読 0、書 1、実行 8）と対象アドレス。命令位置は失敗した命令の先頭。ハンドラーは保護変更後の再試行、または CONTEXT に指定した実行可能な位置への復帰を選べる。

オペランドの範囲は書き込み前にすべて検査する。x64 の命令取得は必要なバイトずつ進め、読み書き命令はフラグやレジスター変更前に両権限を検査する。ARM64 のペア転送も両方を一括で調べる。境界での実 CPU の部分書き込みを再現する保証はない。ゲストの実行権は命令解釈器だけが判定し、ホストのデータページに実行権を付けない。ゲスト命令以外の API 引数やローダーの境界検査、未実装の命令、ハンドラーなしの違反は引き続き診断して停止する。

[試験 PE](../tests/faults/client.c) で保護を変更して同じ読み出しと書き込みをやり直す。実行不可ページに制御が移った際には、そのページに実行権を付けずに同一 PE 内の既存関数を再開先に指定する。[単体試験](../tests/parallel.c) はページ境界、失敗したスタック操作、フラグやレジスターの維持、SIMD も検査する。

### ガードページ

[Windows 11 の PAGE_GUARD](https://learn.microsoft.com/en-us/windows/win32/memory/creating-guard-pages) を 2026-12-26 に確認した。ゲストの VirtualAlloc と VirtualProtect は読取、読書、実行、実行読取と組み合わせられる。PAGE_NOACCESS との併用と書込実行は拒否する。CPU からの初回アクセス時に該当する 4 KiB だけガードを解除して 0x80000001 を配送し、ハンドラーが VirtualQuery で変更を確認できるようにする。再試行時には残った保護で改めて判定する。スタックの自動伸長とシステムサービスからのアクセスに伴うガード解除は未対応。

### イメージと私有領域の照会

2026-12-26 に [VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery)、[64 ビットのアドレス範囲](https://learn.microsoft.com/en-us/windows/win32/memory/memory-limits-for-windows-releases)、[ページ保護](https://learn.microsoft.com/en-us/windows/win32/memory/memory-protection-constants) を確認した。照会ページから先で同じ割り当て、状態、現在の保護が続く長さを返す。EXE と DLL はそれぞれの配置先を AllocationBase とする MEM_IMAGE。両 Windows 補助環境で観測した AllocationProtect は 128 で、現在の権限はイメージの各ページから取得する。イメージの書き込み可能データはプロセスごとに独立した領域にある。

スタック、TEB・PEB の領域、ヒープの固定領域、予約とコミットは MEM_PRIVATE。ブローカー経由の共有ページは MEM_MAPPED。空き範囲の終端は次の割り当てまたは仮想上限。試作の上限は両 ISA で 128 TiB から 64 KiB を除いた値とした。これはゲスト側のモデルで、ARM64 の正確な上限、非 LARGE_ADDRESS_AWARE、システム DLL のメモリ配置は未対応。空き範囲すべてを予約できるわけではない。ヒープ内の解放済みブロックや共有ビュー外への実アクセスは引き続き拒否する。

[Intel SDM 版 093 Vol.2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の SSE と SSE2 で XMM の展開、並べ替え、各要素最上位ビットの抽出を実装した。A64 は [LLVM 18.1.3 の命令定義](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/lib/Target/AArch64/AArch64InstrInfo.td#L2339) と手元の llvm-mc 出力で BFM、SBFM、UBFM の符号化を照合。32・64 ビットの合法な即値計 15,360 組を、異なる計算法の [単体試験](../tests/bits.c) と照合する。

### 仮想ファイルのマッピング

2026-12-26 に [CreateFileMappingW](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-createfilemappingw)、[MapViewOfFile](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile)、[FlushViewOfFile](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-flushviewoffile) を確認した。ファイルを指定すると、同じ仮想ファイルを基にした別々のセクションもデータと書き込み世代を共有する。読み取りには元ファイルの読み取り権限、読み書きには両方を要求する。最大長 0 は元の長さ、空ファイルで最大長も 0 ならエラー 1006。拡張には書き込み可能なセクションが必要で、上限は合計 65,536 バイト。拡張部分はこのボリュームではゼロで初期化する。

[SetEndOfFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setendoffile) と切り詰めての再オープンはマッピングが残っていれば拒否する。ファイルとマッピングのハンドルを閉じても、最後のビューの解放まで元データを保持する。仲介側はファイルの削除に伴う管理表の詰め直し時にも参照先を更新し、インストール済み PE の実行を許可する前に書き込み可能なマッピングの有無を検査する。

FlushViewOfFile は呼出元のビューと範囲を仲介側で検査する。書き込みは命令完了時に仲介側へ反映し、永続領域を指定した場合はフラッシュ時に変更済みのスナップショットを同期する。Windows での永続化試験は FlushFileBuffers と併用する。更新時刻、キャッシュと通常の入出力の順序、ネットワークファイル、大きなファイル、削除共有を含む名前変更は未検証。マッピング中の削除と改名は保守的に拒否する。

### 日本語の暦と時刻

2026-12-26 確認。Windows 11 の [FILETIME](https://learn.microsoft.com/en-us/windows/win32/sysinfo/file-times) を 1601-01-01 UTC からの 100 ns 単位として、[SYSTEMTIME](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-systemtime) の 16 バイトに変換する。[逆方向](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetofiletime) は入力曜日を無視してグレゴリオ暦を検査し、[順方向](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-filetimetosystemtime) は最上位ビット 1 を拒否する。[CompareFileTime](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-comparefiletime) では 100 ns の値を比較する。システム時刻はブローカーから取得し、[GetLocalTime](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlocaltime) の既定値は [日本標準時](https://www.nict.go.jp/sts/jst.html) とした。利用者によるタイムゾーン変更、夏時間、歴史上の時差、うるう秒は未対応。[TIME_ZONE_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/ns-timezoneapi-time_zone_information) を明示した[現地時刻への変換](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltime)と[UTC への変換](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtime)は固定時差のほか [切替日と年指定](#日本時間と夏時間の比較条件) を扱う。

[GetLocaleInfoEx](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getlocaleinfoex)、[GetDateFormatEx](https://learn.microsoft.com/en-us/windows/win32/api/datetimeapi/nf-datetimeapi-getdateformatex)、[GetTimeFormatEx](https://learn.microsoft.com/en-us/windows/win32/api/datetimeapi/nf-datetimeapi-gettimeformatex) と LCID 指定の W 版で、日本語の書式と曜日名・月名、午前午後を扱う。[日付の書式](https://learn.microsoft.com/en-us/windows/win32/intl/day--month--year--and-era-format-pictures)、[時刻の書式](https://learn.microsoft.com/en-us/windows/win32/intl/hour--minute--and-second-format-pictures)、[Windows の日本語暦](https://learn.microsoft.com/en-us/windows/win32/intl/era-handling-for-the-japanese-calendar)、[令和の改元と元年](https://learn.microsoft.com/en-us/windows/apps/design/globalizing/japanese-era-change) を参照。和暦は 1868 年から令和までの 5 元号。長さは終端を含む UTF-16 コード単位。入力書式は 255 単位までで、他のロケール、利用者の書式変更、一部のフラグや引用符規則は未対応。DATE_MONTHDAY は公開仕様に記載があるが、補助環境の両方で値 128 を指定した結果に合わせ、現状はエラー 1004。日本語 26H2 での再確認が必要。

### ウィンドウの再描画

2026-12-26 に [WM_PAINT](https://learn.microsoft.com/en-us/windows/win32/gdi/wm-paint)、[InvalidateRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-invalidaterect)、[ValidateRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-validaterect)、[UpdateWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-updatewindow) を確認した。ポップアップを表示した際に全域を無効化する。メッセージ取得では適合する投稿と入力を優先し、更新領域があればタイマーより先に WM_PAINT を返す。取り出しただけでは更新要求が消えない。UpdateWindow は更新が残る可視ウィンドウの手続きへ同期的に配送する。入力の即時照会で空の入力ストリームを見つけても、保留中の描画を進める。レコード途中の切断はエラーのまま。

[BeginPaint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-beginpaint) で仲介側が更新領域を描画クリップに移す。[PAINTSTRUCT](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-paintstruct) は両 ABI で 72 バイト。消去が必要なら [WM_ERASEBKGND](https://learn.microsoft.com/en-us/windows/win32/gdi/wm-erasebkgnd) の結果を fErase に反映する。[EndPaint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-endpaint) でクリップを外し、そのウィンドウの変更を公開する。描画中に受けた次の更新要求は別に保つ。背景ブラシを登録しないクラスだけに対応し、任意のリージョンオブジェクト、別スレッドの描画、複数ウィンドウ、非クライアント領域は未対応。

[GetUpdateRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getupdaterect) と [GetClipBox](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getclipbox) は各領域を囲む最小矩形を返す。領域は画素ごとに 1 ビットを割り当て、離れた矩形や除外された部分を保つ。仲介側が FillRect、TextOutW、[GetPixel](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getpixel) と [PtVisible](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-ptvisible) で同じ範囲を検査する。

### 同じデスクトップ内のウィンドウ間通信

Windows 11 の Win32 公開仕様を 2026-12-26 に参照。[FindWindowW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-findwindoww)、[IsWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-iswindow)、[GetWindowThreadProcessId](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowthreadprocessid)、[GetClassNameW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassnamew) に使う一覧はセッションの仲介プロセスだけが保持する。ウィンドウは各プロセス 1 個。破棄後の番号は再利用しない。クラス名とタイトルは各 63 UTF-16 単位までで、検索時の大小文字同一視は ASCII のみ。[GetWindowTextW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowtextw) は所有スレッドでは WM_GETTEXT を送り、別プロセスには保存したタイトルを返す。[SetWindowTextW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowtextw) による変更は所有スレッドのみ。

[SendMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendmessagew) のプロセス間送信では、送信した実行プロセス全体が返信を待つ。相手はメッセージ取り出し時に、通常の投稿に先立ってウィンドウ手続きを実行する。[InSendMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-insendmessage) と [InSendMessageEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-insendmessageex) はこの配送中の所有スレッドだけで送信を示す。応答は専用パイプの送信元へ 64 ビットのまま返す。送信中の相互呼出しはエラー 1131、5 秒無応答でセッションを診断終了する。通常の Windows の再入や送信元の別スレッドの並行動作は未対応。

[WM_COPYDATA](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-copydata) では [COPYDATASTRUCT](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-copydatastruct) の 24 バイトを両 ISA 共通の配置で読む。送信元のアドレスを転送せず、最大 1024 バイトを受信側の一時領域へ移し、ゲストの参照先を組み立て直す。この範囲は受信手続きの間だけ読み取り可能。送信元 HWND が非零なら送信チャネルとの対応を検査する。[PostMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postmessagew) でこのメッセージは送れない。WM_APP から 0xBFFF のスカラー値は同期と非同期に対応し、非同期は配送先ごとに 16 件まで保留する。UIPI、子ウィンドウ、ブロードキャスト、登録メッセージ、完全なウィンドウ間順序は未検証。

### プロセス内ロックと条件変数

Windows 11 の Win32 公開仕様を 2026-12-26 に確認。[クリティカルセクション](https://learn.microsoft.com/en-us/windows/win32/sync/critical-section-objects) は所有スレッドと再帰深度を管理する。[スピン回数の変更](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setcriticalsectionspincount) は設定を保存して旧値を返す。現在のインタープリターでは、同じプロセスの他のスレッドは実行権が移るまで進まないため、空回りを省く。[SRW ロック](https://learn.microsoft.com/en-us/windows/win32/sync/slim-reader-writer--srw--locks) は複数の共有所有者または排他的な 1 所有者を許す。取得を待つスレッドへの割り当ては要求順とした。この順序を Windows の保証として仮定するアプリの動作は保証しない。

[条件変数](https://learn.microsoft.com/en-us/windows/win32/sync/condition-variables) での待機は [CS](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleepconditionvariablecs)、[SRW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleepconditionvariablesrw) ともに、待ち行列への追加と解放の間に割り込ませない。単独通知、全員通知、時間切れを区別し、元のモードでの再取得後に API から戻る。通知が来た後で再取得に時間がかかっても期限切れには変更しない。無期限のロック待ちにはブローカーへの定期照会が不要。期限があるときだけ既存の一括待機へ時刻を渡す。アプリは通知後も条件を再確認する。

管理対象は 1 プロセスあたり計 64 個まで。8 バイト境界の私有領域で使用する。ゲスト側の CS は 40 バイト、SRW と条件変数は 8 バイト。デバッグ用の非公開構造や内部ビット列の完全一致、スレッド強制終了時の回復、コールバック内での競合待ち、SRW の再帰取得と共有から排他への昇格は未対応。使用中の初期化や他者が所有するロックの解放は診断して止める。

インポート用の仮想アドレスには 16 バイト間隔で 65,536 番号を予約した。ローダーやウィンドウからの復帰先はこの範囲外に置き、API 数の増加と衝突しないようコンパイル時に確認する。実メモリや実行ページは確保せず、実際に解決したインポート番号にだけ遷移できる。

### Linux の起動時に引き継ぐ資源

2026-12-26 に Linux man-pages と Linux v6.8 の [x86-64 番号表](https://github.com/torvalds/linux/blob/v6.8/arch/x86/entry/syscalls/syscall_64.tbl)、[AArch64 用共通番号表](https://github.com/torvalds/linux/blob/v6.8/include/uapi/asm-generic/unistd.h) を確認。inchiki と seat は起動時に標準 3 FD 以外を [close_range](https://man7.org/linux/man-pages/man2/close_range.2.html) で閉じる。Linux 5.9 以降に相当するこの機能が使えない場合は起動しない。設定前から持つファイルやソケットの寿命も短くする。さらに全プロセスで [PR_SET_DUMPABLE](https://man7.org/linux/man-pages/man2/PR_SET_DUMPABLE.2const.html) を 0 とし、[RLIMIT_CORE](https://man7.org/linux/man-pages/man2/getrlimit.2.html) の上限を 0 に設定した。仲介側が必要な状態ファイルは実行プロセスの生成後に開く。

seat が生成する仲介プロセスと、仲介プロセスが生成する各実行プロセスは [PR_SET_PDEATHSIG](https://man7.org/linux/man-pages/man2/PR_SET_PDEATHSIG.2const.html) を SIGKILL に設定して再読し、親がすでに変わっていれば処理を進めない。クライアントの切断だけでは seat は終了しない。親が強制終了した場合、保留中の保存完了は保証できない。ホスト特権、他の同 UID プロセス、共有カーネル、起動時の引数や環境変数を信頼しない運用には、引き続き専用 UID、名前空間、秘密情報を渡さない起動器、Pod 保護とアクセス制御の検証が必要。

[境界の試験](../tests/boundary.c) は自作の単体試験プロセスで、継承済みソケットの閉鎖、標準 FD としてのソケット拒否、コア上限を確認する。続いて本体と同じ seccomp フィルタを適用し、制限前にテスト用に開いたローカルソケット、複製、ネットワーク、プロセス・共有メモリ・メッセージキュー関連の呼出しが EPERM となることと、専用の通信路を使えることを両役で検査する。既存の自作 PE の syscall と svc 拒否は別に試す。OS に依存する全操作やカーネル内の隔離を実証したものではない。

Pod 試験器は、読み取り専用の ConfigMap から開いてハッシュを照合した同一ファイルを `/proc/self/fd/N` として渡す。そのため inchiki は起動引数で指定された PE とフォントを先に読み、子プロセスと通信パイプを作る前に close_range を実行する。信頼した起動側から明示的に与えたパスだけを扱う。PE ヘッダーの解析と実行は親子の制限が完了した後。seat と保存先の初期化では、入力ファイルを開く前に余分な FD を閉じる。

[セッション間試験](../tests/tenants) の保存先は自作の一時ボリューム 8 個。ホストは全員が同名と固有名の資源を持った時点で 1 回、全員が参照を試みた後に 1 回、標準入出力で同期する。名前が見えない理由から起動順や閉鎖時刻の影響を除く。保存後は他の ISA の PE からボリュームを開き、同一のファイル名と HKCU キーから前回の値を読み出す。再起動時の入力は訪問番号と識別子 2 字だけ。Linux 上の仮想セッションの境界を測る目的で、実 Windows の共有 HKCU や通常の作業フォルダーには実行しない。

### アドレス待機と 1 回限りの初期化

2026-12-26 に Windows 11 の [API セット](https://learn.microsoft.com/en-us/windows/win32/apiindex/windows-apisets) と [ローダーの処理](https://learn.microsoft.com/en-us/windows/win32/dlls/api-set-loader-operation) を確認。現状は `api-ms-win-core-synch-l1-2-0.dll` の [WaitOnAddress](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitonaddress)、[WakeByAddressSingle](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-wakebyaddresssingle)、[WakeByAddressAll](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-wakebyaddressall) を解決する。1、2、4、8 バイトを比較し、一致した場合のみ期限付きまたは無期限で待つ。単独通知は同じプロセス内でそのアドレスに最初に並んだスレッドを再開し、全員通知はアドレスの異なる待機を残す。共有ページでも他のプロセスを起こさない。

[InitOnceExecuteOnce](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-initonceexecuteonce) はゲストの関数をスレッドの通常の命令ループで実行する。x64 はシャドウ領域と戻り先、ARM64 は 16 バイト整列した SP と X30 を用意する。初期化中もイベントで待機できる。失敗時はそのスレッドだけに失敗を返し、先頭の 1 スレッドが再試行する。[InitOnceBeginInitialize](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-initoncebegininitialize) と [InitOnceComplete](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-initoncecomplete) は確認のみ、同期、非同期を区別する。成功したコンテキストを下位 2 ビットを除いて保持する。待機中のオブジェクトの破棄、コールバック中の強制終了・例外巻き戻しは未検証。初期化コールバックの入れ子は各スレッド 8 段まで。

[Armv8-A A64 ISA Overview、2015 年 9 月版](https://developer.arm.com/-/media/Files/pdf/graphics-and-multimedia/ARMv8_InstructionSetOverview.pdf#page=21) と LLVM 18.1.3 のアセンブル結果を確認。可変シフトはレジスター幅でシフト量の剰余をとり、算術右シフトは移動後に残った符号ビットを上位に拡張する。

### 複数の静的 DLL

2026-12-26 に [PE32+ エクスポート表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-edata-section-image-only)、[MSVC 17 系の EXPORTS](https://learn.microsoft.com/en-us/cpp/build/reference/exports?view=msvc-170)、[ロード時の結合](https://learn.microsoft.com/en-us/windows/win32/dlls/load-time-dynamic-linking)、[DLL の探索順](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order) を確認。単独 EXE に同一 ISA の自作 DLL を 4 本まで明示できる。各イメージの再配置、例外関数表、メモリ属性を個別に検査し、エクスポート表にあるモジュール名を識別に使う。名前は ASCII、1 表 64 序数まで。転送先は明示した DLL の関数名または `#序数` のみ。参照する DLL の重複、空き序数への参照、転送の循環、依存関係の循環、無関係な DLL は実行前に拒否する。ホストの PATH、カレントディレクトリ、ゲスト指定の外部ファイルは探索しない。

DLL を提示した順と実行時の通知順を分離した。[2 本の DLL と EXE の試験](../tests/chain) では、プロセス開始時は依存先から初期化し、新規スレッド開始では参照元から通知した。終了時はどちらもプロセスの初期化順を逆にたどった。各モジュールでは TLS コールバックが DllMain に先行し、EXE の TLS 通知は最後だった。補助環境のこの依存関係での観測に基づく。複数の分岐・合流がある場合の順序、データのエクスポートと複数の別名は未確認または未対応。追加の DLL と初期化失敗は [動的読み込み](#実行中の-dll-の読み込みと解放) を参照。

### システムモジュールの検索とエクスポート

2026-12-26 に Win32 デスクトップ版の [GetModuleHandleW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandlew)、[GetModuleHandleExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandleexw)、[LoadLibraryExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw)、[FreeLibrary](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary)、[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress)、[GetModuleFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulefilenamew) を確認。仮想パスは EXE と同梱 DLL に C:\Inchiki、組み込み API に C:\Windows\System32 を使う。A 版は CP932。未提供 DLL、関数名の大小文字違い、短い出力のエラーはそれぞれ 126、127、122。アドレスからの検索、参照数を変更しない検索、固定と動的参照の解放を分けた。許可済みの DLL と独自実装だけを対象にし、ゲストの文字列でホストの探索やファイル読込は行わない。LoadLibraryEx の検索フラグは 0 と 0x800 に限定した。

[PE32+ の公開仕様](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-edata-section-image-only) に沿い、[自作 API 表](../src/services.def) から [読み取り専用のイメージ](../src/sysimage.h) を組み立てる。名前表を辞書順に並べ、IAT、名前、表に書いた序数が同じゲストアドレスを返す。序数、版情報、転送先、API セットの配置は純正ビルドとの一致を保証しない。ntoskrnl.exe はユーザー空間の検索から除外した。未参照のイメージはメモリを節約するため入口を直接解決する。内容を参照した後は x64 の RIP 相対分岐、ARM64 のリテラル読込と間接分岐を命令として解釈する。ホスト側は常に実行不可。ARM64 の符号拡張と命令形式は LLVM 18.1.3 の [命令表](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/lib/Target/AArch64/AArch64InstrInfo.td#L3061-L3075)、[ビット配置](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/lib/Target/AArch64/AArch64InstrFormats.td#L3397) と同版の llvm-mc で照合した。

### 同一プロセスのモジュール列挙

2026-12-26 に Windows 11 向けの [TEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-teb)、[PEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-peb)、[PEB_LDR_DATA と LDR_DATA_TABLE_ENTRY](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-peb_ldr_data) を確認。[ゲスト側](../tests/loaded/client.c) は x64 の GS または ARM64 の X18 から PEB をたどる。64 ビットの公開フィールドに合わせて InMemoryOrderModuleList の双方向リンク、DllBase と FullDllName を作成する。実際のモジュール一覧は[ランタイム側](../src/loaderlist.h)で維持し、先頭を EXE とする。ゲストの表示用領域は最初の参照まで書かず、ロード・解放後に更新する。リスト上のポインターはゲストが書き換えられるため読み込み、名前解決、列挙には使わない。

[PSAPI v2 の列挙](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumprocessmodules)、[拡張版の選択条件](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-enumprocessmodulesex)、[MODULEINFO](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-moduleinfo)、[モジュール名](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmodulebasenamew)、[フルパス](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmodulefilenameexw) を使用。K32 API のプロセス対象は現在の疑似ハンドルのみ。必要な出力バイト数と実際に渡したハンドル数を区別する。32 ビットの実行、他プロセスの照会、予約領域、純正 DLL との件数・順序の一致は未対応。

### 未処理例外と続行処理

2026-12-26 に [SetUnhandledExceptionFilter](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-setunhandledexceptionfilter)、[AddVectoredContinueHandler](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredcontinuehandler)、[RemoveVectoredContinueHandler](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-removevectoredcontinuehandler) を確認。先頭・末尾への登録、実行中の削除、例外ハンドラーと続行ハンドラーの独立性を保つ。ゲストの例外がハンドラーを通過すると、[x64](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170) または [ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170) の CONTEXT 複製で呼び出し元を最大 64 段探索する。行がない場所ではリーフ関数の復帰を試す。スレッドの入口に到達した場合に限ってトップレベルのフィルターを呼ぶ。再開できる場合は続行ハンドラーを経た元のコンテキストを復元する。シグナル、ホストのデバッガーや Windows Error Reporting は利用しない。

[SetErrorMode](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-seterrormode)、[SetThreadErrorMode](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-setthreaderrormode)、[子プロセス作成フラグ](https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags) を確認。0x8003 の範囲でプロセスのモードを子へ渡し、CREATE_DEFAULT_ERROR_MODE なら初期値を使う。各スレッドの明示設定は別に保持する。新しいスレッドに対する GetThreadErrorMode が 0 になる点は両 Windows 補助環境で確認した。エラーダイアログ、デバッガー介入、言語固有の例外処理はこの試験の範囲外。

### C の構造化例外処理

2026-12-26 に MSVC 17 系の [try-except](https://learn.microsoft.com/en-us/cpp/cpp/try-except-statement?view=msvc-170)、[try-finally](https://learn.microsoft.com/en-us/cpp/cpp/try-finally-statement?view=msvc-170)、Windows 11 の [言語ハンドラー](https://learn.microsoft.com/en-us/windows/win32/devnotes/--c-specific-handler2) と [例外コード](https://learn.microsoft.com/en-us/windows/win32/debug/getexceptioncode) を確認。LLVM 18.1.3 の `-funwind-tables -fasync-exceptions -fms-extensions` が生成した自作 PE の .pdata、.xdata と逆アセンブル結果を両 ISA で照合した。x64 の NOP、PAUSE、XCHG、即値 PUSH は Intel SDM Vol. 2 版 093 と最小試験に基づく。

[読込時の検証](../src/scopes.h) では例外表の位置、保護範囲、ゲスト命令の実行権限、言語ハンドラーへの分岐と読み取り専用の IAT を照合する。対応するのは ntdll の `__C_specific_handler` が指す C のスコープ表。内部のマーカーは巻き戻し中だけ使用し、ゲストからの直接呼出しは診断停止する。Windows の DLL や CRT のコードは含めない。

[例外処理](../src/seh.h) は保存したコンテキストを複製し、実際の復帰先と親フレームをたどってフィルターをゲスト命令で実行する。負なら例外発生箇所から継続、0 なら外側の検索、正なら抜ける範囲の終了処理を内側から行って例外ハンドラーに移る。x64 ではフレームポインターのバイアスを補正し、ARM64 では対象関数の X29 をフィルターに渡す。1 関数の範囲数、探索段数、保留する終了処理は各 64 まで。C++ 例外、任意の言語ハンドラー、巻き戻し中に次の巻き戻しが競合する場合、動的に登録した関数表は未対応。

### RtlVirtualUnwind の追加出力

2026-12-26 に [RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind) と、公開ヘッダーのフィールド定義 [x64](https://github.com/microsoft/win32metadata/blob/7c49607e21cdfa37d302f651bfa031beb7b81760/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h#L4357-L4400)、[ARM64](https://github.com/microsoft/win32metadata/blob/7c49607e21cdfa37d302f651bfa031beb7b81760/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h#L6891-L6917) を確認した。参照したのは公開 ABI の宣言のみ。ヘッダーと SDK は取り込まない。XMM と汎用レジスター、または X19〜X30 と D8〜D15 のうち、実際に復元に使用したスロットのゲストアドレスを書き出す。値をスタックに退避していないレジスターの欄は変更しない。関数本体の C ハンドラーとデータを取得できる。x64 は要求した種類と UNWIND_INFO のフラグを照合する。ARM64 は種類による選択がない。プロローグ・エピローグ中の部分的な復元も [単体試験](../tests/frames.c) に含めた。

### 浮動小数点演算と ABI

2026-12-26 に [IEEE 754-2019](https://standards.ieee.org/ieee/754/6210/)、[Intel SDM 版 093](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)、[Arm DDI 0602 A64](https://developer.arm.com/documentation/ddi0602/latest/)、MSVC 17 系の [x64 呼出規約](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170#mxcsr) と [ARM64 呼出規約](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170) を参照。命令のビット配置は LLVM 18.1.3 の llvm-mc と自作の PE で照合した。

[演算部](../src/float.h) は binary32 と binary64 を符号・仮数整数・2 の指数に分解する。積は 106 ビットまで保持し、加減算は桁合わせで落ちた非ゼロの桁を 1 ビットにまとめ、最後に丸める。除算と平方根は整数演算。ホストの丸め設定や数学ライブラリを使わず、命令で指定した丸めとゲストの制御レジスターを使う。負のゼロ、無限大、非正規数、NaN、範囲外の整数変換を区別する。スレッド切替と CONTEXT にはゲストの MXCSR または FPCR・FPSR を含める。

[x64](../src/ssefloat.h) は従来の SSE と SSE2 のスカラー・パック演算、比較、変換、MXCSR のロードと保存に対応。スカラーロードとレジスター転送で上位の保持方法が異なる。[ARM64](../src/armfloat.h) は単精度・倍精度のスカラー算術、積和、比較・条件付き選択、整数との変換、丸め、FPCR と FPSR を扱う。[命令試験](../tests/floatops.c) は最初に停止した MOVSD と SCVTF、レジスター上位の値、同一レジスターでの拡張、丸め変更、NaN 比較等を確認する。

[ホスト側試験](../tests/ieee.c) は各ゲストの初期設定で境界値 28×28 組と疑似乱数 5 万組をホストの通常の計算と比較する。積和は実行可能なホストのみ。乱数試験は NaN 同士のペイロードの違いを許し、優先順位の代表例を別に検査する。全 NaN の伝播、極小値境界での例外フラグ、トラップ許可、x87、AVX、半精度は一致を保証しない。マスクを外す設定や未対応命令は診断停止する。

### ベクトル演算中の丸め方向

[Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) と LLVM 18.1.3 の llvm-mc で A64 の 2S・4S・2D 形式を確認した。[実装](../src/neonfloat.h) は演算結果を一時配列に書き、全入力を使ってから出力に反映する。下半分だけを使う場合の上位クリア、FCVTL と FCVTN、隣接する要素の和、累算先と入力の重複も [単体試験](../tests/floatops.c) で検査する。

### プロセスの環境変数

2026-12-26 に Windows 11 向け Win32 の [環境ブロック](https://learn.microsoft.com/en-us/windows/win32/procthread/environment-variables)、[子プロセス用の構成](https://learn.microsoft.com/en-us/windows/win32/procthread/changing-environment-variables)、[CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw)、変数の [取得 W](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getenvironmentvariablew)・[A](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getenvironmentvariablea)、[変更](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-setenvironmentvariablew)、[展開](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-expandenvironmentstringsw)、[複製](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getenvironmentstringsw)・[解放](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-freeenvironmentstringsw) を確認した。

初期値には [自作のプロファイル](../src/variables.h) を使う。Linux の環境やホストのパスを読み込まない。名前と値は UTF-16LE で保持し、A 版では CP932 に変換する。環境全体の取得には寿命を独立させた読み取り専用の複製を返す。変更は新しいブロックを検査してから反映する。[プロセス引数](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-rtl_user_process_parameters) の非公開部分にある環境ポインターの位置は実験用であり、対象ビルドでの直接参照は未検証。

親の CreateProcessW 呼出時に初期値を確定し、起動保留中も更新しない。明示指定は CREATE_UNICODE_ENVIRONMENT で UTF-16LE、それ以外で CP932。仲介側も [データ長・二重終端・昇順・重複](../src/envblock.h) と起動許可を照合してから引き継ぐ。変数は Linux の起動引数やパス解決に使わない。試験用の上限は環境全体 2,048 バイト、展開後 4,096 UTF-16 単位。比較時の大小文字の同一視は ASCII と全角の英字を扱う。ドライブ固有の =C: 形式、完全な大文字小文字変換、ユーザープロファイルの読込み、両 ISA 間での環境の自動補正は未対応。

### 作業ディレクトリ、ファイル列挙、時刻

対象は Windows 11 日本語版。2026-12-26 に [ファイル名と名前空間](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file)、[作業ディレクトリの照会](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getcurrentdirectory)・[変更](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setcurrentdirectory)、[GetFullPathNameW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfullpathnamew)、[作成](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createdirectoryw)・[削除](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-removedirectoryw) を確認した。

[パスの解決](../src/location.h) はプロセスごとに行う。作成時の表記を残して ASCII の英字を区別せず検索する。作業領域は `C:\Inchiki` の下に限定し、この範囲の絶対パス、相対名、区切り、ピリオド 1 個と 2 個の要素を扱う。範囲外の親、UNC、別ドライブへの移動は許可しない。パイプと仮想装置は別の名前空間。仲介側は [正規化済みの相対名](../src/paths.h) を改めて検査する。親が存在すること、予約名、重複、他プロセスも含む作業中のディレクトリかどうかを確認する。相対名全体で 63 UTF-16 単位まで。ドライブと共有の完全な意味、再解析ポイント、ディレクトリの改名は未対応。

[FindFirstFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findfirstfilew)、[FindNextFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findnextfilew)、[FindClose](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findclose)、[WIN32_FIND_DATAW](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-win32_find_dataw) を参照。[仲介側](../src/folder.h) は対象ディレクトリ直下の一致分だけを最大 4,096 バイトで通知する。[呼出元](../src/find.h) は検索時の複製を最大 8 個保持し、終了時に解放する。列挙順を仮定しない。パターンは * と ?、拡張子の有無を問わない *.* に限定。短い別名、すべての DOS ワイルドカード、別スレッドでの変更中の列挙は未検証。

[GetFileTime](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfiletime)・[SetFileTime](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfiletime) は 64 ビットの FILETIME を保持する。作成・書込み・明示設定を扱い、NTFS の更新保留、最終アクセスの遅延、全ビットが 1 の特殊な更新抑制は扱わない。旧保存形式の時刻は未記録なので 0。新形式はファイル長の 0x4000 が時刻あり、0x8000 がディレクトリを示す。パスの後に作成・アクセス・書込み時刻を各 8 バイトで保存する。新しい実装は旧形式を読める。**時刻を記録した保存先は旧実装では開けない**。旧版でも使う保存先は複製してから試す。

### 子プロセスの作業ディレクトリ

2026-12-26 に [CreateProcessA](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessa)、[CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw) と [GetCommandLineA](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinea) を確認した。ANSI 版は CP932 で受け付け、Unicode 版と共通のプロセス作成処理を通す。GetCommandLineA 用の変換結果は初期化時に独立して用意し、実行イメージの照合に使わない。

作業ディレクトリは親からの継承か明示指定を選ぶ。仲介側は環境ブロック、作業ディレクトリ、起動対象と継承する資源を起動前に照合する。指定先が存在しなければ子にハンドルを渡さない。CREATE_SUSPENDED 中にもディレクトリを保持し、終了時に解放する。指定した 2 本目の PE 以外の検索や Linux への子パスの転送は行わない。

### 画面の寸法と書き込み範囲

[寸法](../src/geometry.h)は起動時に 2 通りから固定する。[ブローカー](../src/display.h)は確保だけ行った匿名領域に行間の空きなしで書き込み、表示要求時は送り手の領域だけを公開画面に反映する。更新のビットマップも有効な範囲だけをコピーする。小画面の常駐メモリ増加を抑え、ゲストから任意の画像サイズやストライドを指定できないようにした。矩形の座標は 12 ビットずつにまとめて渡し、領域の種類は上位 16 ビットに置く。ゲストの RECT は各辺 32 ビットのまま。内部形式と[転送プロトコル](remote.md)は本プロジェクト独自。

### 日本語文書と入力

[文机の自作 PE](../tests/folio/folio.c) は Windows 11 の [仮想キー](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes)、[WM_KEYDOWN](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-keydown)、[TranslateMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-translatemessage) に基づいて移動キーと文字入力を分ける。矢印、Page Up/Down、Home、End、Delete では文字を投稿しない。ボタンを押している間はマウスを捕捉し、切断時は押下を取り消す。保存後は別の CPU 用プロセスのウィンドウに WM_APP 範囲のメッセージを送って一覧を再取得する。

[文書の保存](../tests/folio/files.h)では [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) の CREATE_NEW で空き番号を確保する。既存文書は共有モード 0 の OPEN_EXISTING で開き、読み込んだ原本と全バイトが一致する場合だけ先頭に書き戻し、[SetEndOfFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setendoffile) で末尾をそろえる。更新の途中で電源断が起きた場合のアプリ単位の原子性は未保証。

同じ PE で停止した命令語を [最小試験](../tests/bits.c) に追加した。Arm の [A64 ISA Overview のアドレス計算](https://developer.arm.com/-/media/Files/pdf/graphics-and-multimedia/ARMv8_InstructionSetOverview.pdf#page=18) と [整数演算](https://developer.arm.com/-/media/Files/pdf/graphics-and-multimedia/ARMv8_InstructionSetOverview.pdf#page=25) を参照。ADR は命令位置からのバイト差、ADRP は 4096 バイト単位。MADD/MSUB と SDIV/UDIV は 32・64 ビットの各幅で処理し、最小負数を −1 で割る場合もホストの符号付き除算を避ける。[Intel SDM 2A 253666-089 の BT](https://cdrdv2-public.intel.com/868140/253666-089-sdm-vol-2a.pdf#page=230) では、レジスター内のビット番号は幅で折り返す。メモリとレジスターの組合せでは符号付きのビット位置からオペランドのアドレスを求めてからアクセス権を確認する。以上の資料は 2026-12-26 確認。

### 起動引数とウィンドウ間の操作

2026-12-26 に Windows 11 向けの [GetCommandLineW](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinew) を確認。Linux のオプション `--args '文字列'` は起動する最初の PE だけに適用する。仮想ファイル名を二重引用符で囲み、空白を 1 個挟んで指定済みの文字列を結合する。空文字列なら空白を付けない。必要な引用符は呼出側で含めておく。合計は終端を除き 511 UTF-16 コード単位まで。ホストの実行ファイル名・他の引数や環境変数は含めない。オプションを省略した既存のコマンドラインと子の CreateProcessW 引数を維持する。

[操作用 PE](../tests/postdoc/client.c) は専用のテストデスクトップで [FindWindowW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-findwindoww) により自作アプリのクラス名とタイトルを検索し、[GetWindowThreadProcessId](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowthreadprocessid) でプロセス ID を各操作の前に検査する。Windows 補助試験では [WaitForInputIdle](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.process.waitforinputidle?view=net-10.0) で起動を待つ。Linux ではセッション内の仮想 PID を使う。

[PostMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postmessagew) のうち [WM_CHAR](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-char)、WM_KEYDOWN、[WM_LBUTTONDOWN](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-lbuttondown) などの一部のマウスメッセージと [WM_CLOSE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-close) を同一セッション内のキューに非同期配送できる。ポインター付きの WM_SETTEXT、WM_GETTEXT、WM_COPYDATA を別プロセスに投稿すると 1159。実際のポインター位置と押下状態の変更は外部からの入力専用。UIPI の整合性レベルや異なるユーザーのデスクトップ間配送は未実装。

## 描画の順序と仲介の往復

2026-12-26 に Windows 11 向けの [FillRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-fillrect)、[GetPixel](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getpixel)、[GdiFlush](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gdiflush)、[GdiSetBatchLimit](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gdisetbatchlimit) を参照。公開 API のスレッド別 GDI バッチと、仲介までの内部転送は区別する。

単一ウィンドウ DC の有効期間内で、描画命令の色、座標、文字列を呼出時に検査・複製する。取得元のブラシを削除してもゲストのバッファを変更しても記録は変化しない。文字幅は検査済みの同じ IBF1 表を実行側でも使う。画素の読出し、DC の解放、ペイントの終了、容量到達で仲介に送り、適用数を照合する。公開前の描画面は仲介プロセスの顧客別領域に置く。

[転送形式](../src/drawlist.h) は最大 4,096 バイト、96 命令。宛先はパイプで決まり、命令数と UTF-16 の長さを従来どおり通信上限から差し引く。仲介で全境界、種別と色を確認してから順に適用し、文字列やクリップも再検査する。単純な矩形なら交差領域の先頭行を残りの行へ複製し、穴のある領域では画素ごとの検査を続ける。[単体試験](../tests/drawlist.c) は全 65,536 通りの長さ、打切り、不正命令、上限、元文字列の上書き、両サイズと両側の画素を検査する。

## 画面外のビットマップ

2026-12-26 に Windows 11 の Win32 GDI を参照した。ハンドル、構造体、アドレスの形式は両 64 ビット ABI で共通とした。

- [CreateCompatibleDC](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createcompatibledc)、[CreateCompatibleBitmap](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createcompatiblebitmap)、[SelectObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-selectobject) に従い、初期選択の単色 1 画素と、選択後に変わる形式を区別する。ビットマップの二重選択を拒否する。DC、ブラシ、ビットマップはプロセス単位で管理する。[GetObjectType](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getobjecttype) が削除済みの型を返しても実物を再利用できない。
- [CreateDIBSection](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createdibsection)、[BITMAPINFOHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfoheader)、[GetObjectW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getobjectw) を参照。24・32 bpp の BI_RGB、直接書込み用のページ、上下両向き、行の 4 バイト境界を扱う。高さは記憶順を保持しつつ構造体の照会では正の値を返す。セクションハンドル指定、圧縮、パレットは対象外。ゲストの CPU から読み書きできる範囲は確保した DIB のページだけで、実行は拒否する。1 プロセスあたり計 2 MiB、16 ビットマップ、8 メモリ DC、32 自作ブラシまで。
- [色](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getpixel)、[BitBlt](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-bitblt)、[PatBlt](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-patblt)、[三項ラスター演算](https://learn.microsoft.com/en-us/windows/win32/gdi/ternary-raster-operations) を参照。メモリ間は転送先の切り取り、重なる領域の走査順、32 ビット目までの論理演算を扱う。[試験](../tests/surfaces.c) の 256 表 × 8 組は論理式の全数検査。全形式の色変換や Windows の全 ROP コードとの照合は残る。既定単色面への直接描画や任意のフォント、座標変換は未対応。
- [GdiGetBatchLimit](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gdigetbatchlimit) の既定 20 は補助機での観測。設定はスレッド別に保持する。メモリ DC は同期描画し、ウィンドウへの内部転送は明示フラッシュと件数上限にも応答する。Windows 内部の遅延実行順やエラー通知を完全には再現していない。
- [Arm Neon Intrinsics Reference A64](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) と LLVM 18.1.3 で REV16・REV32・REV64 のレーン順と命令語を確認した。入力と出力が同じレジスターでも各要素内のバイト順は保つ。予約された幅は停止する。

### メモリと画面の間の転送

[BitBlt](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-bitblt) の転送先クリップと [GetPixel](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getpixel) の可視性を区別する。既存の描画を反映後、画面とメモリの間では余白を除去した BGR を最大 4,096 バイトずつ送る。1 要求に加えて 256 バイト単位で通信枠から差し引く。画面間のコピーは同じクライアント内でのみ許可する。表示プロセスとの共有マッピングは使わない。[仲介側](../src/screenblt.h) は所有者をパイプから決め、座標・寸法・積・長さを検査後に画素へ触れる。範囲を外れた転送元、負の寸法、変換行列、CAPTUREBLT は未対応。

## 対話時の資源上限

2026-12-26 に Linux man-pages の [getrlimit と prlimit](https://man7.org/linux/man-pages/man2/getrlimit.2.html)、[ppoll](https://man7.org/linux/man-pages/man2/poll.2.html) を確認した。信頼された起動側が `--interactive` をデスクトップに付けた場合だけ、[対話用の計数](../src/quota.h) を使う。既定の CLI と `--session`、サービス、ドライバーには適用しない。ホストから継承した厳しい上限を維持する。

| 1 実行プロセスあたり | 既定 | 対話指定 |
|---|---:|---:|
| 同時に使える命令枠 | 1,000,000 | 1,000,000 |
| 同時に使える仲介要求枠 | 65,536 | 65,536 |
| 実際に届いた外部入力 1 件の補充 | なし | 命令 200,000、要求 16,384 まで |
| 通算命令数 | 1,000,000 | 128,000,000 |
| 通算要求 | 65,536 | 8,388,608 |
| CPU 秒の上限 | 2 | 30 |
| 仮想空間上限 | 32 MiB | 32 MiB |

通常のファイル等は 1 要求とデータの各バイトを 1 単位ずつ数える。描画リストは個々の命令と文字データ、画素転送は 1 要求と 256 バイト単位で数える。対話時は 1 プロセスごとに 8,192 件まで、セッション全体は仲介ループの単調時計で 900 秒まで。入力をまとめて与えても同時枠を超えて蓄積できない。単なるポーリング、タイマー、ゲストの PostMessage、他のペインへの入力では補充しない。仲介側が入力を取り出す際に子ごとの通番を発行し、子は次の通番だけを受け付ける。CPU 秒と仮想空間は仲介プロセスにも個別適用し、対話起動の `seat serve` にも適用する。

仲介の期限はブロック中の標準出力、信頼するホストの FD やストレージでの停止を強制中断しない。総資源と絶対期限には cgroup、Pod の上限および外側の監督も必要である。期限到達で未保存の内容は失われ得る。

## 同期ファイルを ntdll から開く

Windows 11 26H2 の 64 ビット向けに 2026-12-26 に確認した公開仕様に基づく。[OBJECT_ATTRIBUTES](https://learn.microsoft.com/en-us/windows/win32/api/ntdef/ns-ntdef-_object_attributes) と [UNICODE_STRING](https://learn.microsoft.com/en-us/windows/win32/api/ntdef/ns-ntdef-_unicode_string) を両 ABI とも 48、16 バイトとして読み取る。`\??\C:\Inchiki\` の下の絶対名または同一プロセスのディレクトリハンドルからの相対名、明示した大文字小文字無視、既定のセキュリティだけを受け付ける。末尾の NUL を探さず、偶数のバイト長、上限、名前空間を検査し、仲介側でも構成要素を検査する。`..` や Linux のパスへの展開は許可しない。

- [NtCreateFile](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntcreatefile)、[NtOpenFile](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntopenfile) の非警告同期 I/O を対象とし、既存の共有検査、ハンドル表、[NtClose](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntclose) に接続する。FILE_SUPERSEDE、EA、独自 ACL、追記専用アクセスは未対応。
- [NtReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntreadfile)、[NtWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntwritefile) の位置は、既存のカーソル、明示値、末尾への書き込みを区別する。位置決定と転送を 1 回の要求にまとめ、複製ハンドルとカーソルを共有する。通常ファイルのイベントとユーザー APC は下記の非同期オープンに対応する。保留のまま返す転送と NT 経由のパイプは未対応。
- [NtQueryInformationFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntqueryinformationfile)、[NtSetInformationFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntsetinformationfile) の [クラス](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ne-wdm-_file_information_class) 5、6、7、8、9、34、35、59 の照会、4、14 の照会・変更、13、20 の変更を扱う。末尾の変更はカーソルを変えない。[標準情報](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_standard_information) の割当量は仮想ボリュームの 4096 バイト単位で切り上げる。ハードリンクは未実装。[フラッシュ](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwflushbuffersfile) では永続化指定時に仲介側が状態を保存する。
- 実装は [src/nativefile.h](../src/nativefile.h) と [src/ntname.h](../src/ntname.h)。[NTSTATUS](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) と [IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block) を返し、Win32 の LastError を維持する。`tools/host && tests/native-entrypoints` で両 PE を照合できる。NT システムコール番号の直接実行、対象版の失敗時の全副作用とファイルシステム固有の挙動は未検証。

## NT からの待機と状態の変更

同じゲスト内で ntdll と Win32 がハンドル、オブジェクトの状態、待機集合を共有する。[src/nativesync.h](../src/nativesync.h) は匿名イベントとセマフォの作成、通知、解除、直前の状態、複数待機と時刻を扱う。要求権限は仲介側が [オブジェクトごとの有効なビット](https://learn.microsoft.com/en-us/windows/win32/sync/synchronization-object-security-and-access-rights) に制限する。権限ゼロの明示指定を既定の全権と区別する。セキュリティ記述子や NT の名前付き同期オブジェクトは対象外。

Windows 11 26H2 の両 64 ビット ABI に対して 2026-12-26 に確認。ユーザーモードの [NtWaitForSingleObject](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntwaitforsingleobject) と [NtQuerySystemTime](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntquerysystemtime) は 2024-02-22 版。ほかのエントリーは公開仕様にある [イベント種別](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-keinitializeevent)、[通知前の状態](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-kesetevent)、[セマフォ上限](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-releasesemaphore)、[複数待機](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-kewaitformultipleobjects)、[遅延](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-kedelayexecutionthread) と自作 PE による観測を組み合わせた。カーネルの Ke 関数を実行したという意味はない。

- 100 ns 単位の符号付き値を受け、負は相対、正は UTC の絶対時刻、ゼロは即時、待機の省略値は無期限として扱う。単調時計の期限に一度だけ変換し、ほかのスレッドが動いた後も同じ期限を使う。待機開始後の壁時計の補正は未対応。
- 期限到達は、オブジェクト待ちなら STATUS_TIMEOUT、NtDelayExecution なら成功。RtlNtStatusToDosError による STATUS_TIMEOUT の変換結果 1460 は、待機関数の戻り値 258 と区別する。ブロック後に失敗した場合も NTSTATUS を返し、LastError を書き換えない。

### 名前付き同期と権限

Windows 11 26H2 向け、2026-12-26 確認。[CreateEventA](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventa)、[CreateEventExW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventexw)、[CreateMutexExW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createmutexexw)、[CreateSemaphoreExW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createsemaphoreexw) 等の A/W で同じ名前表を使用する。ANSI 名は CP932、比較は大文字小文字を区別する。無指定か [Local\ 接頭辞](https://learn.microsoft.com/en-us/windows/win32/termserv/kernel-object-namespaces) のある短い名前をセッション内で扱う。Global\、独自 ACL、別セッションへのアクセスは未対応。既存の同名オブジェクトでは初期状態を変更しない。拡張版の要求権限はハンドルごとに保持する。

[SignalObjectAndWait](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-signalobjectandwait) はイベントの通知、セマフォ 1 個の解放、ミューテックス所有権の解放を扱う。仲介側は待機先を先に検査して同じ要求で通知と待機開始を扱う。Windows 全体での不可分性や FIFO 順を仮定しない。[SleepEx](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleepex)、[複数待機の拡張版](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjectsex) では通常の待機と APC を受け取れる待機を区別する。

### 同一プロセス内のユーザー APC

2026-12-27、対象は Windows 11 26H2 x64 と ARM64。[非同期プロシージャ呼び出し](https://learn.microsoft.com/en-us/windows/win32/sync/asynchronous-procedure-calls)、[QueueUserAPC](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-queueuserapc)、[PAPCFUNC](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nc-winnt-papcfunc) に従い、スレッドごとに通常のユーザー APC を登録順に渡す。ワーカー内では 1 本につき保留 64 件、実行中の入れ子 8 段まで。キューが満杯のときはエラー 8 を返す。過剰な再帰、実行不可のアドレス、不正な戻り先やスタックは診断して停止する。

- [登録](../src/apc.h) で認めるのは [現在のスレッド](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthread) と同じワーカーの有効なスレッドハンドル。開始前の通知はローダー通知後、スレッド本体の先頭命令より前に処理する。スレッド終了時は残りを破棄する。Windows 側の比較 PE でも自分のプロセスで作成したスレッドだけを使う。
- [単一待機](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobjectex)、複数待機、通知と待機、SleepEx で通知を許すと、保留中の APC が WAIT_IO_COMPLETION を返す契機になる。[待機集合](../src/sync.h) はハンドルと権限を先に検査する。通知と待機を同時に要求したときは通知を行い、待機先の自動リセットイベントやセマフォは消費しない。待機中に届く場合は仲介側の同じ通信路とスレッド番号にある登録だけを解除する。仲介側にはアドレスや引数を渡さない。
- [ゲストの呼び出し](../src/apcframe.h) はレジスターと浮動小数点状態をワーカー内に保存し、x64 では RCX と 32 バイトのホーム領域、ARM64 では X0 と X30 を使う。ハンドラーを通常の命令ループで動かすため、ハンドラー内でも別スレッドの動作を待てる。再び通知を許す待機に入った場合は入れ子で処理する。ゲストコードが設定した最終エラーは同じスレッドに残る。
- [NtWaitForSingleObject](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntwaitforsingleobject) と同様に、[NT の待機](../src/nativesync.h) で APC を処理した場合は [STATUS_USER_APC](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/waits-and-apcs) を返す。時間ゼロで処理を譲るときは [SwitchToThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-switchtothread) も含め、同じワーカーの別スレッドが実際に選ばれたかを調べる。NT のゼロ遅延で相手がいない場合は [STATUS_NO_YIELD_PERFORMED](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) を返す。ホストや他セッションの実行状況は見せない。
- 特別なユーザー APC、カーネル APC、他プロセスへの登録、ローダー通知内で待つ動作、優先度を考慮したランダムな割り込みタイミングは対象外。比較は [独立した試験の順序と戻り値](../tests/apcqueue) に限定する。

### 通常ファイルの完了通知

2026-12-27、Windows 11 26H2 x64 と ARM64 が対象。[同期と非同期 I/O](https://learn.microsoft.com/en-us/windows/win32/fileio/synchronous-and-asynchronous-i-o)、[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) と [OVERLAPPED](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-overlapped) を参照した。既存の仲介プロセスが保持する通常ファイルに限定した。

- [オープン単位](../src/session.h) に `FILE_FLAG_OVERLAPPED`、共有位置と完了状態を持つ。複製・継承で共有する。明示位置から転送し、[SetFilePointerEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) で設定した位置は非同期ハンドルなら維持する。上下とも全ビット 1 の書き込みは仲介側で末尾位置の確定と転送を続けて行う。
- [ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile) と [WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile) のイベントは、自プロセスの有効な変更可能イベントを仲介側で照合してからデータに触れる。成功時はイベントに通知し、発行元ワーカーが 32 バイト構造体の先頭に状態と実バイト数を書く。ゲストアドレスをホストのポインターに変換して仲介要求に渡す経路はない。
- [ReadFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfileex) と [WriteFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefileex) は `hEvent` を参照せず、[完了関数](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/nc-minwinbase-lpoverlapped_completion_routine) に渡すエラー、実バイト数、構造体アドレスを発行スレッドのキューに置く。入力バッファー、実行先とキューの空きを先に検査する。x64 は RCX、RDX、R8、ARM64 は X0、X1、X2。末尾からの読み取りでの完了エラー 38 と、書込み権の不足での発行エラー 5 を分けた。
- [GetOverlappedResult](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getoverlappedresult) と [拡張版](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getoverlappedresultex) は完了時に構造体から状態を取り出す。[仮想ディスクの転送](../src/overlapped.h) は呼び出し中に完了できる。未完了を示す構造体を待機なしで照会すると 996、有限の待機で時間切れになると 258。通常の待機と通知を許す待機の両方で、ゲストスレッドごとに転送量の出力先を保持する。通常ファイルのキャンセル競合、非同期のディレクトリと装置は未実装。

### NT のオープンと I/O 通知

2026-12-27、Windows 11 26H2 の x64 と ARM64 向け。[NtCreateFile](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntcreatefile)、[FILE_MODE_INFORMATION](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_mode_information)、[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block) と自作 PE を根拠に実装した。

- [オープン](../src/nativefile.h) では同期指定がない場合、通常ファイルの明示位置による転送を認める。同期非通知モードの指定は 32。モード照会はクラス 16、位置はクラス 14 で区別。同期指定のないオープンではデータの転送権とハンドル自体を待機する権限を独立に扱う。
- NT の通知先にはコンテキスト、状態ブロックのアドレスと予約引数を渡す。Win32 の完了関数とは引数の意味が異なる。非同期ハンドルでイベントを明示した場合はイベントを通知する。イベントを省略した場合はファイル自体を待機できる。
- 同期アラート可能モード、非同期の装置とディレクトリ、ファイルロック用キーは未対応。

### I/O 完了ポート

2026-12-27、Windows 11 26H2 x64 と ARM64。Microsoft の [完了ポートの処理順と参照](https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports)、[作成と関連付け](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport)、[手動の送信](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-postqueuedcompletionstatus) を参照。

- [仲介側](../src/completion.h) はプロセスごとに 16 ポート、各 64 件を上限にする。送られた順に取り出し、待機者を選ぶときは直近で待ち始めたスレッドを優先する。空きが必要な場合はファイル変更前に確かめる。ポートの参照は自身のハンドルと関連付けたオープンが持つ。複製したファイルハンドルは関連付けも共有する。別プロセスとの共有に使うハンドルには関連付けない。
- ポートが同時に起こせるスレッド数は、当該ポートを使っている実行可能スレッドから計算し、引数 0 ではゲストの CPU 数 1 を採る。待機の解除時に結果を予約しておき、復帰したスレッドが受け取る。ホストのスケジューラーや実機の割り込み時刻は再現しない。
- [単一](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus)、[複数](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatusex) の取り出しを区別。[OVERLAPPED_ENTRY](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-overlapped_entry) は両方で 32 バイト。アプリが手動送信したコンテキストは、ポインターの値に関わらずデータとして転記する。仮想ディスクが受理した保留中の読み取りには、取り出し時にだけ状態を書き戻す。ファイルの再利用による誤通知を避けるため、関連付けに連番を設けた。
- [通知モード](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes) は即時成功のパケット抑制、ファイル自体の通知抑制を別々に記録。明示イベントの下位ビットによる抑制も区別する。完了関数とポートを同じファイルで併用する要求はエラー 87。初回実装のディスクでは、明示イベントを使わず完了ポートを使う Win32 の読み取りに保留を使う。転送対象のメモリは完了まで有効であることを前提とする。

### パイプでの NT の完了通知

2026-12-27、Windows 11 26H2 の x64・ARM64 向け。[NtReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntreadfile)、[NtWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntwritefile)、[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block)、[NTSTATUS の重大度](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/using-ntstatus-values) と [完了関数](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/nc-minwinbase-lpoverlapped_completion_routine) を参照。

- Win32 で非同期オープンしたローカルのパイプに NT の転送も受け付ける。NT の保留時は 259 を返し、受理時には状態ブロックを変更しない。完了時は下位 4 バイトの状態と 8 バイト目からの転送量を記録し、間の 4 バイトは保持する。Win32 の `OVERLAPPED` の操作とは書き込む範囲が異なる。
- [ゲスト側](../src/pipeasync.h) に状態ブロックと完了関数を置く。ポートで取り出すまで公開を遅らせる要求には、[仲介側](../src/completion.h) が要求番号を予約し、取り出し、キュー破棄、待機者の終了時に解放する。パケットのアプリ指定値はアドレスとして解釈しない。手動投稿と NT の通知を区別する内部情報は PE に転記しない。
- 短いメッセージ読み取りでは `STATUS_BUFFER_OVERFLOW` と転送長を保存する。Win32 の完了関数に渡す警告はエラー 0、結果照会では 234。同期したパイプの NT 転送、NT からのパイプ作成、すべての取り消し競合の再現は今後の課題。取り消しパケットの順番は観測した範囲だけに基づく。

## 4 KiB を超える文書

2026-12-26、Windows 11 26H2 の 64 ビット向け。[ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile)、[SetFilePointerEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) と [SetEndOfFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setendoffile) を基に実装した。ファイルを合計 64 KiB の領域に並べる。伸縮時は先に空き容量を検査し、成功時に後続データを移動する。ファイルを指すハンドルとセクションから毎回最新の格納位置を参照する。解放部分は消去し、末尾を越えた位置までの隙間はゼロにする。

- [同期転送](../src/files.h)は 4096 バイトを超える通常ファイル要求に専用の固定長領域を使う。要求全体の読み込みが完了してから、仲介側でカーソルと内容をまとめて更新する。通常のメッセージや保留中のパイプが使う領域は増やさない。既存のプロセス単位の通信量制限も継続する。要求長と呼び出し回数の合計が残り枠を超えると停止するため、容量いっぱいの 64 KiB を 1 回で送る試験は既定枠では完走できない。
- [ファイルに対応するセクション](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-createfilemappingw) は 1〜65,536 バイト。先頭からの [マッピング](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile) に限る。照会サイズは仮想ページ単位で、アクセスは要求範囲内に限定する。匿名マッピングは 4,096 バイトまで。
- [状態ファイル](../src/state.h) は 128 KiB のスロット 2 個のまま、4,096 バイト以下は従来の記録形式を維持する。大きいファイルはフラグ 0x6000 の直後にリトルエンディアン 32 ビットの実長を置く。旧実装はこの記録を拒否する。以前の名前と内容が読めること、フラグ矛盾、長さの上限、複数ファイルの合計量を CRC の検査後にも試験する。

## NT と Win32 で共有する仮想メモリ

Windows 11 26H2 向けに 2026-12-26 に確認。[NtAllocateVirtualMemory](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntallocatevirtualmemory)、[NtFreeVirtualMemory](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntfreevirtualmemory)、[NtQueryVirtualMemory](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntqueryvirtualmemory) の呼び出しと [NTSTATUS](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) は公開仕様に合わせる。NT の入出力ポインターとサイズは 8 バイト、保護属性は 4 バイト。ホストの仮想アドレスを返さず、ゲスト内のポインターを検査する。

- [NT 側](../src/nativememory.h)と [VirtualAllocEx](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualallocex) 系は [同じページ表](../src/virtual.h) を使う。対象は現在のプロセスの擬似ハンドル、予約単位は 64 KiB、コミットは 4 KiB。照会は MemoryBasicInformation のみ。ZeroBits の指定、他プロセス、巨大ページ、書き込みと実行の同時許可、予約範囲の分割解放は未対応。ホストのコード実行権限を変更しない。
- [VirtualProtect](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotect) の変更範囲に未コミットのページを含むとき、全ページの属性を維持して失敗する。両補助 Windows の観測に基づき、同一予約内では旧保護を受け取る変数に 1 を書く。予約解除、再コミットのゼロ初期化、戻り値、エラー、隣接ページの内容も [自作試験](../tests/ntmem/client.c) で確認する。

### セクションの作成、ビューの配置と解除

2026-12-26、Windows 11 26H2 向け。[ZwCreateSection](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwcreatesection)、[ZwMapViewOfSection](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwmapviewofsection)、[ZwUnmapViewOfSection](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwunmapviewofsection) のユーザーモード用 Nt エントリーポイントと [MapViewOfFileEx](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffileex) を [同じ仲介処理](../src/sections.h) に接続した。ビューの配置先は専用の 8 枠内。64 KiB 境界に揃った指定を受け、別のビューとの重複を拒否する。

- 匿名の内容はセッションの仲介プロセスだけが持つ。初めて使う範囲と再利用する範囲をゼロにし、最大 8 領域分の全ページを起動時に書き込む必要をなくした。ファイルを基にした領域は既存のファイルの内容を参照する。ハンドルのマップ権と領域の保護に別々の検査を設けた。Win32 の A 版と W 版の名前はイベントと共通の規則で扱う。
- [NT 側](../src/nativeview.h)は名前のない SEC_COMMIT、読み取りまたは読み書き、現在のプロセス、オフセット 0、ViewUnmap のみ。ビュー内のアドレスから全体を解除できる。NtOpenSection、NT の名前空間、SEC_IMAGE、継承するビュー、ファイル末尾の端数ページ全体へのアクセスは未対応。ファイルの永続化は FlushViewOfFile でも実行する。

## システム情報とプロセスの識別

2026-12-26、Windows 11 26H2 向け。対象の PE 自身と同じ CPU の Windows を比較先とするため、[仮想 CPU 情報](../src/platform.h) はプロセスごとにモデル化する。どちらの Linux ホストでも AMD64 PE は AMD64、ARM64 PE は ARM64 として観測される。別々の PE が一つのデスクトップを共有しても、単一の Windows on Arm が内部で x64 をエミュレートする構成とは観測範囲が異なる。WOW64、ARM64EC、ARM64X の対応を示すものではない。

- [SYSTEM_INFO](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-system_info)、[GetNativeSystemInfo](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getnativesysteminfo)、[GetActiveProcessorCount](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getactiveprocessorcount)、[GetProcessAffinityMask](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getprocessaffinitymask) は 1 プロセスの命令を 1 CPU で順に処理する実装に合わせる。1 グループ、1 CPU、マスク 1。ページサイズは 4 KiB、予約単位は 64 KiB。物理 CPU の識別子や Linux のアドレスは公開しない。
- [IsWow64Process2](https://learn.microsoft.com/en-us/windows/win32/api/wow64apiset/nf-wow64apiset-iswow64process2) と [GetProcessInformation](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessinformation) は自プロセスの Machine を返す。後者は ProcessMachineTypeInfo のみ。[GetMachineTypeAttributes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getmachinetypeattributes) は同じ ISA のゲストプロファイルのみ。KernelEnabled ビットは Windows のマシン属性で、Linux へのドライバーロードや実ドライバーの動作を許可する機能はない。
- [NtQueryInformationProcess](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryinformationprocess) は ProcessBasicInformation と ProcessWow64Information のみ。親のある CreateProcess の子では仮想の親 PID を返す。[GetCurrentThreadStackLimits](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadstacklimits) と現在スレッドの擬似ハンドルはスケジューラーの実行対象に追従する。
- 取得した上下限の検査で停止した `66 A9 FF 0F` を [最小試験](../tests/bits.c) に残した。[Intel SDM Vol. 2 版 093](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の TEST に合わせ、AL・AX・EAX・RAX 形式のオペランド幅、即値の符号拡張、フラグと入力レジスターの保持を検査する。

## キー入力とホイール

2026-12-26、Windows 11 26H2 向け。[キューごとのキー状態](../src/keyboard.h) を [GetKeyboardState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeyboardstate)、[SetKeyboardState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setkeyboardstate)、[GetKeyState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeystate) から操作できる。キューから入力を取り出す時に更新する。PM_NOREMOVE、アプリによるメッセージの送信、別スレッドや別プロセスの入力は変更しない。AttachThreadInput による状態共有は未対応。

- リモート側は一つの組み合わせを一つのレコードで送る。仲介側が Ctrl、Shift、対象キーの順で [WM_KEYDOWN](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-keydown)、逆順で [WM_KEYUP](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-keyup) を発生させる。切断中に解放だけが届かずキーが残るのを避ける。実行命令と通信の追加枠は組み合わせごとに 1 回。[TranslateMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-translatemessage) は Ctrl と英字から制御文字、Shift・Caps Lock と英字から大文字小文字を生成する。
- [MapVirtualKeyW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeyw) の対象を英数字、カーソル、F1〜F12、編集用の一部に限定。矢印の拡張ビットはメッセージに設定する。押し続け、同時に複数の主キー、Alt、JIS 配列の記号、スキャンコードの全変換は未対応。未登録の変換はエラー 50。従来の 2 バイト入力は簡易入力として保持した。
- [WM_MOUSEWHEEL](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousewheel) は画面座標と符号付きの ±120 を使う。左右の区画をまたぐ座標を保持する。ホスト OS のキーボードやマウスに入力を注入しない。

## 実行中の DLL の読み込みと解放

2026-12-26、Windows 11 26H2 向け。[実行時の動的リンク](https://learn.microsoft.com/en-us/windows/win32/dlls/run-time-dynamic-linking)、[LoadLibraryW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryw)、[DllMain](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain)、[FreeLibrary](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary)、[GetModuleHandleExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandleexw) を参照。`--dynamic` を明示したとき、指定されたファイルのうち EXE の静的な依存先でないものを読み込み候補とする。既定の起動は無関係な DLL を引き続き拒否する。

- ローダーが[全候補](../src/pe.h)の命令セット、ディレクトリ、再配置、依存先、エクスポートの転送、循環、TLS とコールバック先をゲスト起動前に検査する。未使用の候補も検査失敗で起動を止める。読み込み時は指定済みの仮想名だけを検索する。Linux のディレクトリ、PATH、ネットワーク、追加のファイル記述子にはアクセスしない。
- [動的な読み込み](../src/dynamic.h)では依存元と依存先を公開してから、依存先の順に TLS の通知と DllMain を呼ぶ。動的な初期化と解放時の予約引数は NULL。初期化失敗時は失敗したモジュールを含めて逆順に通知して解放し、1114 を返す。明示的な参照、固定指定、静的リンクされた DLL とそれらの依存先は保持する。解放時はアドレス、PEB の一覧、TLS スロット、ARM64 の排他予約と組み込み API の参照状態を更新する。
- 3 DLL 分の領域を追加予約すると、手元で 32 MiB の制限に達した。上限を保ち、[既存の領域](../src/thread.h)のゲストから見えない部分に書き込み可能かつ全ゼロでないページのみ退避する。再読込時にこれを復元し、初期値ゼロのページは消去する。DLL 1 本の SizeOfImage と退避ページの合計は最大 2 MiB。領域を超えるものは診断して拒否する。
- 対象は単一 EXE と最大 4 本の同一 ISA の自作 DLL。実行中のロードの重複、別の参照元が残る場合、DLL が明示的に初期化を拒否する場合を試験した。ローダー通知中の再帰的な読み込み・解放、遅延ロードの事前バインド、任意の探索パス、依存の循環、FreeLibraryAndExitThread は未対応。

## PE に含まれるリソース

2026-12-26、Windows 11 26H2 向け。[PE/COFF の .rsrc](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-rsrc-section)、[STRINGTABLE](https://learn.microsoft.com/en-us/windows/win32/menurc/stringtable-resource)、[RCDATA](https://learn.microsoft.com/en-us/windows/win32/menurc/rcdata-resource) を参照。ユーザーモードの EXE と DLL が対象。

- [起動時検査](../src/rsrc.h) は種類、名前、言語の 3 段。ディレクトリ先頭からの相対位置と、データのモジュール相対位置を区別する。木の辺の総数は最大 4,096、名前は最大 127 UTF-16 単位、言語は数値。読み取り専用でディレクトリ領域内に収まる非空データを扱う。並び、重なり、循環、16 個の長さ付き文字列も検査する。名前は複数箇所からの参照を許す。
- [検索と読み込み](../src/resources.h) は [FindResourceExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-findresourceexw) と [FindResourceW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-findresourcew) の識別番号、`#` と十進数、名前に対応。ASCII の英字の大小を区別しない。明示した言語、主言語、言語中立を順に照合する。言語未指定時は中立、日本語、英語、残る先頭の順。外部 MUI とスレッドごとの UI 言語は未対応。
- [LoadResource](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadresource)、[LockResource](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-lockresource)、[SizeofResource](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-sizeofresource) ではゲストからの値が読み込んだモジュールに属することを照合する。[LoadStringW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-loadstringw) は長さゼロ指定で直接文字列を指すゲストアドレスを返す。A 版は CP932 の文字境界までを返す。
- [種類](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-enumresourcetypesw)、[名前](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-enumresourcenamesw)、[言語](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-enumresourcelanguagesw) をコールバックで列挙する。言語列挙の第 5 引数は x64 の呼び出し先 RSP+40 または ARM64 の X4。名前の一時領域はゲストスタック。中止を要求した呼び出しは 15106 を記録する。マニフェストの適用、ダイアログやアイコンの解釈は今後の課題。

## PE ファイルの版情報

2026-12-26、Windows 11 26H2 向け。version.dll で公開する [独自 API](../src/version.h) が対象。参照先はプロセスの EXE と明示した DLL に限る。読み込みを保留した DLL も検査済みのデータから参照でき、版情報の取得で DllMain は実行しない。外部の MUI、サイドバイサイドの解決、未指定のホストファイルの検索は対象外。

- [VERSIONINFO](https://learn.microsoft.com/en-us/windows/win32/menurc/versioninfo-resource) の [VS_VERSIONINFO](https://learn.microsoft.com/en-us/windows/win32/menurc/vs-versioninfo)、[VS_FIXEDFILEINFO](https://learn.microsoft.com/en-us/windows/win32/api/verrsrc/ns-verrsrc-vs_fixedfileinfo)、[StringTable](https://learn.microsoft.com/en-us/windows/win32/menurc/stringtable)、[String](https://learn.microsoft.com/en-us/windows/win32/menurc/string-str)、[Var](https://learn.microsoft.com/en-us/windows/win32/menurc/var-str) を [4 バイト境界ごとに確認](../src/versioninfo.h)する。数値情報を含む形式のみ。ゲストが変更できるコピーを検索するたびに、親子の長さと文字列の終端を確認する。
- [GetFileVersionInfoSizeW](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfosizew)、[GetFileVersionInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfow)、[GetFileVersionInfoExW](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfoexw)、[VerQueryValueW](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verqueryvaluew) と A 版を扱う。両補助機の PE の観測では必要なバッファーは根の長さの 2 倍に 4 バイトを加えた大きさ。後半に ANSI 変換の結果を置く。ファイル内の版番号と対象 OS のビルド番号は独立した値。
- 短いバッファーに対しては [連続試験](../tests/versionedge) と [書き込んだバイト](../tests/versionbytes) に従い、92 バイト未満はエラー 122、92〜95 は一部を書きエラー 13、96 以上は固定情報を書き込む。この範囲でも任意の検索に必要な長さがあるとは限らない。使用側はサイズ取得 API の返す全量を用意する。切れたブロックの再検索は拒否する。補助機の観測を基にした範囲であり対象ビルドでの再検証が必要。

## アプリが観測する Windows の版

2026-12-26、Windows 11 26H2、ビルド 26300、日本語のワークステーションを想定。製品種別 1、スイート 0x100 を使う。この値は [OSVERSIONINFOEXW](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-osversioninfoexw) に合わせた構成例であり、対象 SKU の実測は保留。UBR 10253 はこれらの API の出力には含まれない。

- [宣言の仕様](https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests) と [対象 OS の識別子](https://learn.microsoft.com/en-us/windows/win32/sysinfo/targeting-your-application-at-windows-8-1) に従い、EXE の RT_MANIFEST、ID 1 を DLL 初期化前に読み取る。[自作の解析器](../src/manifest.h) は [XML 1.0 第 5 版](https://www.w3.org/TR/xml/) と [名前空間 1.0 第 3 版](https://www.w3.org/TR/xml-names/) の一部を扱う。UTF-8、64 KiB、深さ 6、要素あたり 16 属性まで。名前空間と親要素を検査し、コメントや説明に現れた GUID は採用しない。外部文書、実体参照、昇格、未対応の宣言は停止。外付けマニフェスト、SxS 解決、DPI 宣言、署名確認は未実装。
- [GetVersion](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getversion) と [GetVersionExW](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getversionexw) は 10/11 対応宣言で 10.0.26300、8.1 対応宣言で 6.3.9600、両方がない場合は 6.2.9200。複数なら新しい方を選ぶ。[RtlGetVersion](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlgetversion) は宣言に依存しない。公開 WDK の記述を参考に、ntdll のユーザーモードでの差を自作 PE で測った。
- [VerSetConditionMask](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-versetconditionmask)、[VerifyVersionInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-verifyversioninfow)、[RtlVerifyVersionInfo](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlverifyversioninfo) は [共通の比較](../src/osversion.h) を使う。Win32 には宣言に応じた版を渡し、NT には対象ビルドを渡す。ビルド番号、プラットフォーム、製品種別、スイートは個別に、メジャー、マイナー、サービスパックは階層順に比較する。
- 比較用 x64 PE の `44 0F AB E7` で停止したため、[最小試験](../tests/bits.c) を追加。2026-12-26 に確認した [Intel SDM 版 093 Vol. 2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の BT、BTS、BTR、BTC に従い、レジスター指定のメモリビット位置は符号付きで扱う。即値はオペランド幅でマスクし、更新前のビットを CF に入れる。書き込み権がなければ CF を変えずに例外にする。LOCK はメモリ更新形式のみで許し、共有ビューではほかの命令と同じく 1 命令終了まで仲介側が排他する。
- [全ビットの比較条件](../tests/vercondition/client.c) では最上位ビットを含むマスクを使う。下位は各項目 3 ビットで、上位項目に等号以外の演算子があれば後の項目にも適用する。マイナー SP より前に比較が終わる場合、等値での厳密な大小判定にも注意した。公開 API で作成しない [手動マスク](../tests/verorder/client.c) のうち、[位置を確認できたもの](../tests/verlayout/client.c) はマイナー、メジャー、ビルドの順に 2、4、16 ビット移動して読む。それ以外の手動指定は条件なしとして処理。未知の比較演算子の組合せや過去の版の全形式は未検証。

## ポップアップの座標と状態

2026-12-26 に確認した Windows 11 向けの Win32 仕様。1 プロセス 1 ウィンドウ、親も所有者もない [WS_POPUP](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles) が対象。

- [GetWindowRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowrect) は画面上の矩形、[GetClientRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclientrect) は左上を原点とする領域を返す。右下は含まない。[MapWindowPoints](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapwindowpoints) は 1〜4,096 点、1 点は 32 ビット符号付き整数 2 個。画面、同一セッションの 2 つのウィンドウ間で変換できる。左右反転、DPI 仮想化、子ウィンドウは未対応。
- [MoveWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-movewindow) と [SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos) では [変更前の通知](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-windowposchanging) が参照する [WINDOWPOS](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-windowpos) をゲストスタック内に置く。アプリが変更した位置と寸法、フラグを再検査する。[クライアント領域の計算](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-nccalcsize) は枠なしのみ。[変更後の通知](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-windowposchanged) が既定処理に渡ると [移動](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-move) と [サイズ変更](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-size) を通知。移動の再入や DC 使用中の変更はエラー 170。
- [GetWindowLongPtrW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowlongptrw) と [SetWindowLongPtrW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowlongptrw) のうち、書き換え可能なのは GWLP_USERDATA。手続きのアドレスやアプリ専用データを他プロセスへ転送しない。
- [EnableWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enablewindow) は無効化のたびに [WM_CANCELMODE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-cancelmode)、変更があれば状態を更新して [WM_ENABLE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-enable) を送る。[ShowWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow) は [WM_SHOWWINDOW](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-showwindow) の後で表示を切り替える。非アクティブ表示と非表示の繰り返しを確認。最小化、最大化、すべての表示フラグやアクティブ化の順序は未検証。
- [仲介側](../src/desk.h) は送信元の専用パイプとウィンドウの ID を照合し、他プロセスからの位置変更を拒否する。[GetWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindow) は同じセッションの窓だけを列挙。[WindowFromPoint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-windowfrompoint) は非表示と無効状態を除外する。寸法は各描画面の範囲内に制限し、拡大部分を初期化。固定配置モードは位置と寸法を維持する。

### 画面合成と入力

2026-12-26 に確認した Windows 11 向け Win32 仕様。[GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics) のモニターは 1 台で、`--workspace` では 1024×384 画素。原点は左上。デスクトップと各アプリの座標の変換には [ClientToScreen](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-clienttoscreen) などを使う。

- [合成処理](../src/workspace.h) は各アプリの確定済み画像だけを Z 順の後ろから重ねる。移動時には以前の画面に直接書き足さず、背景から合成し直す。負の座標や右端、下端で切り取り、影はゲストの描画領域と分離する。可動モードに限り RGB 2 枚分を追加で確保。
- ボタンを押すとヒットした窓を前面へ移動し、キー入力先を決める。移動中に [SetCapture](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcapture) を使うかは各 PE が決める。[ReleaseCapture](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasecapture) と切断時の解除に対応。押下、解放、中断を渡した直後の後続入力は同じ窓の次のメッセージ要求まで保留する。待ち時間は 100 ms とし、応答しない相手が入力を占有できないようにする。ただし押下を根拠とした前面切替で仲介側が同期的に合成・出力する 1 画面の時間は除く。操作の許可は 1 回で消費し、追加の描画では期限を延ばさない。この時間は本実装の方針。期限後の遅い処理では捕捉が間に合わない可能性がある。
- 通常の枠、他プロセスの子ウィンドウ、常に最前面の窓、透過、複数モニター、DPI 変更、Windows のシェルは未実装。各プロセス内で 1 個のポップアップ、最大 512×384。`HWND_TOP` と `HWND_BOTTOM` の順序に対応。Linux の実デスクトップや同じホストの別のセッションへは入力しない。

### 入力スレッドとフォーカス

2026-12-26 に参照した Windows 11 の Win32 仕様を基に [入力状態](../src/focus.h) を実装した。

- [GetActiveWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getactivewindow) と [GetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getfocus) は呼び出したスレッドが所有する窓を返す。[GetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getforegroundwindow) は同じセッション内でキーボードを受け取る窓を仲介側から照会する。
- [SetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setfocus) と [SetActiveWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setactivewindow) を区別する。通常の [WM_ACTIVATE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-activate) は既定処理でフォーカスを移す。[非クライアント領域の通知](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-ncactivate) と [フォーカス取得](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-setfocus)・[喪失](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-killfocus) の通知は再入可能なゲスト呼び出しになる。別スレッドのキューへの接続は未実装。
- [GetGUIThreadInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getguithreadinfo) の [72 バイト構造体](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-guithreadinfo) は固定のゲストオフセットで処理する。仲介側は窓を登録したパイプからの更新だけを受け付ける。通知値は自スレッドの窓、セッション内の登録済み GUI スレッド、または前面の窓のアクティブ、フォーカス、捕捉状態。メニュー、システムによるサイズ変更、システムキャレットは未実装。

### クリック時のアクティブ化

2026-12-26 に確認した Windows 11 の [WM_MOUSEACTIVATE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mouseactivate) では、ボタンを押した先の窓がアクティブ化と押下メッセージの配送を個別に選択できる。`--workspace` はクライアント領域のヒットを確認し、4 種類の応答を処理する。直前の前面ウィンドウにはそのスレッドのメッセージ取得時に非アクティブ化を通知する。相手のスレッドとゲストスタックは共有しない。

- [SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) のアプリからの要求はセッション内で前面が空または自分のとき、表示中かつ有効な自プロセスの窓に制限した。Windows の前面制御にあるデバッグ、起動元、前面ロックのタイムアウト等の全条件は未実装。利用者のクリックで窓を切り替えるときは、仲介側が物理入力として受け取った押下と宛先を照合する。`PostMessageW` による押下の送信では前面を取得できない。
- アクティブな窓にフォーカスがない場合の [WM_SYSKEYDOWN](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-syskeydown)、[WM_SYSKEYUP](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-syskeyup)、[WM_SYSCHAR](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-syschar) を追加。Alt、メニューバー、システムコマンドは未実装。

### NT の文字列と数値変換

2026-12-26 に確認した Windows 11 向け winternl と WDK の仕様を使用。[NTDLL の RtlInitUnicodeString](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlinitunicodestring) と [ドライバー用の同名の関数](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlinitunicodestring) をモジュールと名前で区別し、検証済みのゲストアドレスに対する初期化を共用する。

- [文字列処理](../src/rtl.h) は 16 バイトの構造体からバイト長、容量、ポインターを取り出す。[コピー](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlcopyunicodestring)、[追記](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlappendunicodestringtostring)、[比較](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlcompareunicodestring) は終端の有無を区別する。大小文字は ASCII と全角英字、日本語の一部に限定。未対応の Unicode 大小変換は文字の値を報告して停止する。
- [RtlUnicodeStringToInteger](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlunicodestringtointeger)、[RtlCharToInteger](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlchartointeger)、[RtlIntegerToUnicodeString](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlintegertounicodestring) は基数、符号、32 ビットでの桁あふれ、出力先が足りない場合の動作を個別に扱う。
- [ANSI からの変換](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlansistringtounicodestring) と [逆変換](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlunicodestringtoansistring) では日本語 CP932 を使用。[割り当てたバッファの解放](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-rtlfreeunicodestring) は所有元を検査する。マップできない文字の最適近似は未実装。
- [RtlUTF8ToUnicodeN](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlutf8tounicoden) と [RtlUnicodeToUTF8N](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlunicodetoutf8n) は 64 KiB までの入力に対応。[変換処理](../src/rtlconvert.h) では長さの問い合わせ、部分出力、不正列の U+FFFD 置換を検証する。ネットワーク入力に使う UTF-8 検査は引き続き不正列を拒否する。

### プライベートヒープ

2026-12-26 に確認した Windows 11 向け [HeapCreate](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapcreate)、[HeapDestroy](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapdestroy)、[GetProcessHeaps](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-getprocessheaps)、[HeapValidate](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapvalidate) を [同じアロケーター](../src/heap.h) で扱う。ゲストのアドレスとヒープの識別子を分け、ヒープを消した後の同じ管理スロットには新しい識別子を割り振る。

- NT 側は WDK の [RtlCreateHeap](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlcreateheap)、[RtlDestroyHeap](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtldestroyheap)、[RtlAllocateHeap](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlallocateheap)、[RtlFreeHeap](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlfreeheap) を参考にした。ここでの対象はユーザーモードの ntdll。ほかのネイティブ関数も含め、[自作 PE](../tests/ntheap) で Win32 と交互に呼び出して検証する。
- 最大サイズを指定した場合、ゲストのページ単位に丸めた上限と 16 バイト単位の使用量を比較する。再確保に失敗しても元のデータを保持する。破棄で対象の全割り当てを無効にする。ヒープ検査はアドレス順、整列、重なり、ブロックの所有先、合計バイト数を検証する。
- 同一プロセス内では 1 命令列ずつ実行し、ヒープ操作中に他のゲストスレッドへ切り替えない。低断片化ヒープ、区画ヒープ、実行可能ヒープ、メモリ不足例外、NT 呼び出し側で指定する格納場所・ロック・追加パラメーターには未対応。初期サイズと予約サイズは上限を検査する。実ページの確保は共有のプロセス内プールからオンデマンドで行い、Windows の予約領域配置や内部管理費までは再現しない。

[LocalAlloc](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localalloc) と [GlobalAlloc](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globalalloc) は同じ初期ヒープを使う。アプリが API 系列を取り違えた場合は拒否する。固定領域では [LocalUnlock](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localunlock) と GlobalUnlock の結果が異なる。[LocalReAlloc](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localrealloc) と [GlobalReAlloc](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globalrealloc) では移動の許可、ロック数、元の所有者を検査する。クリップボードへ所有権を渡した領域の再確保は拒否する。属性だけを変更する MODIFY と旧 16 ビット環境向けのフラグは未対応。

### NT と Win32 のレジストリ

2026-12-26 に確認した Windows 11 向け WDK の [ZwCreateKey](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwcreatekey)、[ZwOpenKey](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwopenkey)、[ZwDeleteKey](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwdeletekey) と独自のユーザーモード試験を基に、[NTDLL の呼び出し](../src/nativekey.h) を同じ [セッション内の HKCU](../src/registry.h) に接続した。

- [ゲストの構造体](../src/ntname.h) から取り出した親ハンドル、相対名、アクセス権を渡す。親は要求元のプロセスで開いたキーに限定。NT 側での作成では存在しない中間キーを自動生成しない。ハンドルを閉じる前にキーを削除したときは参照が消えるまで管理情報を保つ。NT の絶対パス、ユーザー SID、HKLM、独自のセキュリティ記述子、リンクとトランザクションは未対応。
- [値の設定](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwsetvaluekey)、[照会](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwqueryvaluekey)、[削除](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwdeletevaluekey) は Win32 と同じデータを使う。照会の [情報クラス](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ne-wdm-_key_value_information_class) に従い、ヘッダーのみのバッファとヘッダーも入らないバッファを区別する。[状態値一覧](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) とゲストの最終エラーを区別する。
- [NT の列挙](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwenumeratevaluekey) と [RegEnumValueW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumvaluew) には最初に登録した名前を返す。英字の大小を無視するのは検索時だけ。既に小文字化された旧セッションの元の表記は復元できない。順序は仲介側のスロット順であり Windows の並び順は保証しない。
- 現在の上限はセッション内で 24 キー、32 値、名前・相対パスを含むキー全体は 63 UTF-16 コード単位、値は各 1,024 バイト。対象文字は ASCII の印字文字とひらがな、カタカナ、漢字の一部。キーを開ける回数は 1 プロセス当たり 64 回。Windows の実ハイブもホストの設定ファイルも開かない。

## コンパイラーが生成したベクトル化ループ

合計は [ゲスト側 C](../tests/sum.c) のまま、1 回の読み取りの上限を O0 と Oz で 16、O2 で 64、O3 で 128 バイトとした。LLVM 18.1.3 の最適化で異なるループと端数処理を通すため。最適化だけの速度差を比較する構成ではない。全設定で EOF まで読み、受け取った長さに限って加算する。

- x64 は RVA 0x1075 の 11 バイトの整列用 NOP で未対応になった。複数の 66、2e の付く NOP を最長 15 バイトまで扱う。他の命令への接頭辞の無視を許さない。[Intel SDM 093 Vol. 2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の NOP と [境界試験](../tests/bits.c) を参照。
- ARM64 は RVA 0x10bc の 4e041f20、短い入力では 0x1150 の fc408542 で停止した。INS、DUP、符号付き・なしの加減算で幅を広げる命令、ベクトルの前後更新・レジスター変位を追加。重なるレーンは更新前に読み、アクセス違反のときはベースレジスターを進めない。[Arm DDI0602](https://developer.arm.com/documentation/ddi0602/latest/)、[Advanced SIMD の命令対応表](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) と [命令試験](../tests/parallel.c) を参照。
- [全長試験](../tests/sum-range) はビルド後に生成したバイト列の各接頭部をパイプで渡し、出力全体と終了値を独立に照合する。従来の 4 本で測定した記録には当時の一覧を添え、現行試験では常に 8 本を要求する。

## 2 プロセスのアトミック更新

[Intel SDM 093 Vol. 2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の CMPXCHG8B / CMPXCHG16B、[Arm DDI0602](https://developer.arm.com/documentation/ddi0602/latest/) の A64 CAS、CASP、SWP、LDADD 等と [Arm 102336](https://developer.arm.com/documentation/102336/latest/) を参照した。比較対象の自作 PE は x64 の CX16 と ARMv8.1-A の FEAT_LSE をそれぞれ前提とする。[Windows のプロセッサ機能番号](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-isprocessorfeaturepresent) は 14 と 34。[128 ビット比較交換](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-interlockedcompareexchange128) に必要な 16 バイト境界も検査する。Linux ホストの同名拡張には依存しない。

- x64 で RVA 0x1321 の LOCK CMPXCHG16B、ARM64 で 0x13a8 の CASPAL が初回に停止した。x64 は比較成否を ZF に反映し、失敗時はメモリの値を RDX:RAX に入れる。8・16 ビットの XADD、XCHG と CMPXCHG、`66 F0` と `F0 66` も扱う。
- ARM64 は比較と交換、加算、ビット操作、符号別の最大・最小を 1〜8 バイト、CASP と排他ペアを 8・16 バイトで処理。元のアドレスと書き込む値を確定してから戻りレジスターを更新する。命令内でのアクセス権違反を [単体試験](../tests/atomic.c) で検査する。
- 共有ページでは 1 命令に 1 回の排他取得で両半分を覆う。ARM64 の排他ペアでは別命令の間にページが変われば予約を失う。直列処理のため acquire/release を超える順序も維持される。実 CPU の弱い順序が許す全実行列、ページ外への非整列アクセスの例外配送は未検証。

## キーの列挙、更新時刻と最大長

Windows 11 向け WDK の [ZwQueryKey](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwquerykey)、[ZwEnumerateKey](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwenumeratekey)、[情報クラス](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ne-wdm-_key_information_class) と、[RegQueryInfoKeyW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryinfokeyw)、[RegEnumKeyExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeyexw)、[RegEnumKeyW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regenumkeyw) を 2026-12-26 に確認した。

- キー情報には KEY_QUERY_VALUE、列挙には KEY_ENUMERATE_SUB_KEYS を要求。直下の子キーの名前を ASCII について大文字小文字を区別せず、UTF-16 コード単位の順で比較する。Windows 一般の列挙順は保証しない。
- [Basic](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_key_basic_information)、[Node](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_key_node_information)、[Full](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_key_full_information) は両 NT 呼び出しで扱う。Cached は照会のみを扱い、配置は両補助機の記録から検査した。NT の長さはバイト、Win32 の文字列長は UTF-16 のコード単位。カスタムクラス、セキュリティ記述子の長さ、SID を含む完全なキー名は未対応。
- 子キーと値の最大長は別々に保持する。短い値で置換した場合や最大の要素を削除した場合にも、その集合が空になるまで残った。各キーの直下の子の作成・削除、値の変更で仲介側の UTC を記録。名前長の最上位ビットで [保存形式](../src/regstate.h) を拡張し、更新時刻 8 バイトと最大長 3 個を追加した。旧形式からは保存済みの名前とサイズを用いて再構成し、未知の更新時刻は次の変更まで 0。旧版は拡張したキーを読み込めない。既存の保存ファイルは複製してから新しい版を試す。

## ファイルの属性と識別子

Windows 11 26H2 の x64 と ARM64 を対象に 2026-12-26 に確認。Win32 の [従来の情報](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileinformationbyhandle) と [クラス別の照会](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getfileinformationbyhandleex) は、[NT の照会](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwqueryinformationfile) と同じ仲介処理を使う。仲介側が 1 回の操作で時刻、属性、削除待ち、サイズ、名前、ID を取得する。ゲスト側は [DWORD 境界の従来形式](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information) と 8 バイト境界の [基本情報](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_basic_information)、[ネットワーク用情報](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_network_open_information) などに分けて整形する。名前はボリューム内の UTF-16 バイト長を返す。

[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) の同期オープンと NtOpenFile で [アクセスマスク](https://learn.microsoft.com/en-us/windows/win32/fileio/file-security-and-access-rights) を区別する。複製したハンドルでも、データの読み書き、属性の読み書き、削除の権限は独立する。[属性の変更](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfileattributesw) は通常ファイルの読み取り専用、隠し、システム、アーカイブ、通常の各属性に限定する。[ハンドルからの変更](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfileinformationbyhandle) と [NT の変更](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwsetinformationfile) は属性と時刻、削除予約と取消、末尾を扱う。ACL、再解析ポイント、代替データストリーム、時刻の自動更新抑止、ハードリンクは未対応。

[FILE_ID_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_info) のボリューム番号を作成時に Linux の [getrandom(2)](https://man7.org/linux/man-pages/man2/getrandom.2.html) で決める。認証には使用しない。ゲストにホストのデバイス番号や inode は渡さない。ファイル ID は 64 ビットの連番をゼロ拡張する。名前変更では維持し、新規コピーには新しい ID を割り当てる。保存形式の末尾の `IBFILES` の版 1 では、24 バイトのヘッダーにボリューム番号と採番上限を置いた。版 2 はここに作成日時を 8 バイト追加する。各項目は両版とも 20 バイトの ID・変更時刻・属性を持つ。従来の保存データには初回読込時に採番する。CRC が一致しても ID の重複、上限超過、不正な属性や長さを拒否する。旧版プログラムからの読込は保証しない。

## ディレクトリを開いて順に読む

対象は Windows 11 26H2、x64 と ARM64。2026-12-26 に [NtCreateFile のファイル種別と RootDirectory](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntcreatefile)、[CreateFileW の FILE_FLAG_BACKUP_SEMANTICS](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) を確認した。ディレクトリのハンドルを独立に開き、同一プロセスのハンドル表から相対名を解決する。仮想ドライブの入口は `C:\Inchiki`。その ID は 64 ビットの全ビット 1 を予約する。相対名からはドライブやデバイスを選択できない。パス要素と結合後の長さを仲介側でも検査する。ディレクトリへの本文転送、ファイル長変更、マッピングを拒否し、削除予約中は子を新たに作れない。バックアップ特権は付与しない。

- [NtQueryDirectoryFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntquerydirectoryfile) と [拡張版](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntquerydirectoryfileex) の同期呼び出しで、複製・継承したハンドル間で検索条件と読み取り位置を共有する。仲介側は現在の一覧から前回の最終名より後を選ぶ。個別オープンの位置は独立。単一項目指定と先頭からの再開に対応する。
- [名前](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_names_information)、[基本](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_directory_information)、[拡張属性長付き](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_full_dir_information)、[短縮名欄付き](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_both_dir_information)、[ID と短縮名欄付き](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_id_both_dir_information)、[ID と拡張属性長付き](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_id_full_dir_information)、[128 ビット ID 付き](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_extd_dir_info) をゲストのオフセットで返す。[GetFileInformationByHandleEx](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getfileinformationbyhandleex) のクラス 10、11、14、15、19、20 も同じ列挙処理に接続する。
- [公開仕様でファイルシステムによる差がある箇所](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwquerydirectoryfile) は Windows 補助環境での観測に従う。途中の条件変更は再開フラグがあるときに有効になる。名前が途中で切れた場合は長さと接頭部を返し、次の要求で同じ項目を返す。複数件の読み取りで先頭の `.` だけが収まる場合、次は `..` を通過した位置になる。専用の [境界試験](../tests/scanstep) と [再開試験](../tests/scanreset) を置く。
- 列挙は ASCII の大小を同一視し、他の名前は対象範囲の UTF-16 コード単位で並べる。NTFS 全体の照合順序、8.3 名生成、DOS 特殊ワイルドカード、変更通知、非同期 I/O、フィルタードライバー、列挙中の同時変更の完全な一致は未検証または未対応。

## パスからの属性照会とハンドルによる改名

Windows 11 26H2 向けに 2026-12-26 に確認した [NtQueryAttributesFile](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntqueryattributesfile)、[ZwQueryFullAttributesFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwqueryfullattributesfile)、[ZwDeleteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwdeletefile) を参照した。`NtQueryAttributesFile` と `NtQueryFullAttributesFile` は絶対名または RootDirectory からの相対名を解決し、追加ハンドルを消費せず同一時点の属性を返す。`NtDeleteFile` は通常ファイルについて、読み取り専用、共有違反、削除予約中、名前なし、中間ディレクトリなしを区別する。ルートやディレクトリの NT 経由の削除は未対応。

[NT の名前変更情報](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information)、[ファイルシステムの改名規則](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fsa/87f86c9b-6c2a-4803-84b7-131a74a434fa)、[Win32 の名前変更情報](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_rename_info) に従って両 ABI とも名前の先頭を 20、構造の最小サイズを 24 バイトとする。通常ファイルを対象に、NT のクラス 10、65 はバイト長を用いる。単一の名前だけなら元の親の中、ディレクトリハンドル付きならそこからの相対名、`\??\C:\Inchiki\` で始まれば仮想領域内の絶対名とする。Win32 のクラス 3 は終端を申告領域内だけで探し、作業ディレクトリを基準にする。RootDirectory 付きの Win32 呼び出しは補助機の結果に従い拒否する。

[仲介側](../src/byname.h) で DELETE 権限、予約状態、宛先の存在、開いている置換対象などを確認してから更新する。識別子は移動元のものを維持する。ディレクトリの移動、POSIX 置換、開いたまま置換できる条件の網羅は未対応。[予約文字](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file) を除く印字可能 ASCII を追加した。末尾の空白とピリオド、デバイス名、通常名でのワイルドカードは引き続き受け付けない。

## 仮想ドライブと容量

Windows 11 26H2 x64、ARM64 向けに 2026-12-26 に Microsoft Learn の次の仕様を確認した。

- [ドライブのビットマスク](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getlogicaldrives)、[複数文字列](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getlogicaldrivestringsw)、[種類](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdrivetypew)、[マウントパス](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumepathnamew) は `C:\` だけを公開する。ファイル操作の範囲は `C:\Inchiki` 以下に保つ。
- [パス指定](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumeinformationw) と [ハンドル指定](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumeinformationbyhandlew) は同一の仮想ボリュームを参照する。名前を保存する Unicode ファイルシステム `InchikiFS`、ラベルなし、単一成分の最大長 63。現状は相対パス全体にも 63 UTF-16 単位の制限がある。番号はファイル ID 照会と共通。旧形式の読込時は初回の移行時刻を作成時刻として保存する。ホストのパス、容量、ファイルシステム種別は含めない。
- [GetDiskFreeSpaceExW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw) はセッション内のファイル本文に使用可能な 65,536 バイトと残量を返す。[GetDiskFreeSpaceW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespacew) は 1 セクター 512 バイト、1 クラスター 8 セクターで残量を切り捨てる。本文はバイト単位で詰めてあるため、各ファイルの割当サイズの合計から空き領域は推定できない。ファイル数の上限は別にある。
- [NtQueryVolumeInformationFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntqueryvolumeinformationfile) のクラス 1 [ボリューム](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_fs_volume_information)、3 [容量](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_fs_size_information)、4 [装置](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_fs_device_information)、5 [属性](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_fs_attribute_information)、7 [利用者別容量](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_fs_full_size_information)、11 [セクター](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_fs_sector_size_information) に対応する。最小長未満の拒否時は完了情報を保存しない。可変長の末尾だけが不足した場合は格納長と STATUS_BUFFER_OVERFLOW を返す。複数のドライブ、ラベルの変更、再解析ポイント、ネットワーク共有、個々の利用者に異なるディスク割当量を設定する機能は未対応。

## ハンドルから最終パスを取得する

Windows 11 26H2 x64、ARM64 向けに 2026-12-26 に [GetFinalPathNameByHandleW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfinalpathnamebyhandlew) と [A 版](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfinalpathnamebyhandlea) を確認した。ディスクのスナップショットから DOS 拡張名、GUID 名、NT 名、ボリュームからの相対名を組み立てる。いずれも `\Inchiki` を含む。通常の改名後は同一ファイルを開いていたどのハンドルからも新しい名前が見える。ハードリンク、短縮名、ジャンクションはまだ提供していない。`FILE_NAME_OPENED` と正規化された名前がこれらによって異なる場合は未検証。

[マウント先からの GUID](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumenameforvolumemountpointw)、[対応するパス一覧](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumepathnamesforvolumenamew)、[QueryDosDeviceW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-querydosdevicew) には独自の名前空間を使う。番号の 64 ビットを埋め込んだ GUID で保存後も同じ仮想ボリュームを識別する。認可には使わない。DOS 名の列挙範囲はドライブとボリュームに限定する。`\\?\C:\Inchiki\` と自分の GUID から始まる同じ領域の拡張名は再度開ける。異なるドライブ、GUID、UNC、親参照やデバイス領域に進む拡張名は拒否する。拡張名も現段階では入力上限 260 単位と保存領域の名前制限を適用する。

補助環境で観測した最終パスの必要長は、バッファ不足時に W 版が終端を含み、A 版が含まない。後者は公開説明と異なるため [実行試験](../tests/fschar) を残す。A 版は終端込みで収まるまで出力に触れない。日本語の変換とバイト長の扱いは [CP932 の単体試験](../tests/aliases.c) でも確認する。成功時の最終エラー値も補助環境と比較するが、一般のアプリがその値に依存できることは意味しない。

## 装置ハンドル、同期 I/O と要求元

Windows 11 26H2 の両 ABI 向けに 2026-12-26 に WDK の [IRP](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_irp)、[スタック位置](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_stack_location)、[ファイルオブジェクト](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_object)、[セキュリティコンテキスト](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_security_context) を確認した。試験で使用する構造の一部分をゲストメモリ内に置く。アクセス、共有モード、同期フラグ、位置とドライバーの FsContext を区別する。セキュリティ記述子、トークン、AccessState の実装は未完。[IoGetRequestorProcessId](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-iogetrequestorprocessid) は有効な要求に限り、要求元の仮想 PID を返す。アプリ終了後に仲介側が開始した処理は 0。

- [NtDeviceIoControlFile](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntdeviceiocontrolfile) は要求がドライバーまで到達する前の失敗と、ドライバーが完了させた IRP のエラーを分ける。仲介側が拒否したら IO_STATUS_BLOCK を変えず、完了時にはドライバー固有の NTSTATUS と実際の転送量を返す。Win32 では既知のエラーを変換する。[転送方式](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwdeviceiocontrolfile) と権限は仲介側で再検査する。
- [読み取り](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwreadfile) と [書き込み](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwwritefile) の位置は明示した 64 ビット値または共通の現在位置。成功時に転送済みバイト数だけ進める。従来の Win32 呼び出しと共有する。NtFlushBuffersFile と FlushFileBuffers は書き込み権限がある場合に [IRP_MJ_FLUSH_BUFFERS](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/irp-mj-flush-buffers) を発行する。末尾追記、イベント、APC、非同期の完了は未対応。
- [同一プロセス内の複製](../src/devhandles.h) ではオープンを共有し、閉鎖保護はハンドルごとに管理する。同時に 64 個まで開ける。閉じた枠は別の番号で使用する。継承ビットは保持するが、装置モードでの子プロセス起動は未対応。最後のハンドルを閉じた時点またはプロセス終了時に一度だけ [CLEANUP](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/irp-mj-cleanup) と CLOSE を送る。アプリから両要求を直接選ぶことはできない。

### 名前付きの仮想装置を NT から開く

対象は同じ Windows 11 26H2 x64 / ARM64。2026-12-26 に [名前付き装置](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/named-device-objects)、[DOS 名](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/introduction-to-ms-dos-device-names)、[ZwOpenFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwopenfile) と [NtCreateFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntcreatefile) の公開仕様を確認。

- `--device` または `--driver-service` のときだけ、RootDirectory が空の NT パスに `\Device\` と `\??\`、`\DosDevices\` を許す。前者は装置本体、後二者は DOS リンクと仲介側で照合する。長さ付きの一要素だけを取り、入れ子、親、埋め込み NUL は拒否する。ファイル用のマウントは先に判定する。ホスト上の機器やパスは開かない。
- FILE_OPEN と FILE_SYNCHRONOUS_IO_NONALERT に限定し FILE_NON_DIRECTORY_FILE を許す。共有、アクセス、オプションを作成 IRP に渡し、名前解決での拒否とドライバーからの完了を区別する。独自の失敗値も NT 呼び出しにそのまま返す。ドライバーの情報欄を使う特殊なオープンは未対応。
- [FilePositionInformation](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_position_information) と [SetFilePointerEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) の位置を同じファイルオブジェクトで管理する。各 IRP に操作前の位置と要求位置を個別に渡す。装置の終端は定義していないため末尾基準を拒否。複数同時オープン、一般の名前空間、アクセス制御リストは未対応。

## 仮想ドライバーサービス

Windows 11 26H2 x64 / ARM64 を想定し、2026-12-26 に確認した。`--driver-service [NAME] controller.exe page.sys` は起動側が選んだ SYS のみを解釈する。名前を与えると登録済み、外すと未登録で始まる。

- [CreateServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew) では SERVICE_KERNEL_DRIVER、要求時開始、自作の仮想パスと管理側のファイル名が一致する場合に限定する。通常の Win32 サービスと種別を取り違えた要求は仲介側でも拒否。SCM の権限と装置ハンドルを別々に検査する。登録はセッション内でのみ有効。
- [StartServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew) の応答を [DriverEntry](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-driver_initialize) と仮想装置・リンクの登録まで保留する。登録名を組み込んだ UTF-16 の RegistryPath を渡す。初期化失敗時に Unload は呼ばない。エラー変換表にない NTSTATUS は診断して停止する。
- [ControlService](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlservice) の照会と停止に対応。[アンロード条件](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/unload-routine-environment) に従い、開いた参照を残したまま Unload を呼ばない。同期呼び出し中に同じ制御側が参照を閉じられないため、ここでは ERROR_BUSY を返して再試行可能にする。停止後はリンクと装置本体が消えたことを確認。`DeleteService` の[削除予約](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-deleteservice)と区別する。
- 再開では、同じ syscall 制限内で、再配置後に保存した書き込み可能ページ、レジスター、スタック、仮想カーネルのデータを初期状態に戻す。セッションの命令・通信上限と使用済みハンドル番号は保持する。このモードでは物理ドライバー、永続登録、起動時ロード、一般のシステムレジストリ、PnP は未対応。異種 ISA の同時試験は独自の拡張である。

この試験で使う A64 の CMTST と CMEQ は [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の vtst 系と LLVM 18.1.3 の llvm-mc に基づく。要素ごとに共通ビットの有無と等値を別に判定し、D 形では上位 64 ビットを消去する。

## 日本語の読みと候補を取得する IMM32

2026-12-26 に Windows 11 26H2 向けに [変換中のデータ](https://learn.microsoft.com/en-us/windows/win32/intl/composition-string)、[取得項目](https://learn.microsoft.com/en-us/windows/win32/intl/ime-composition-string-values)、[Unicode 版](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionstringw) と [ANSI 版](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionstringa) を確認。取得長は終端を含まないバイト数。文節境界、カーソル、変更開始位置の単位は W で UTF-16 の要素、A で CP932 のバイト。A の属性は 2 バイト文字なら 2 個。出力容量が不足したときにバッファーを変更しない方針は独自の試験で検査する。

- [ImmGetCandidateListW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcandidatelistw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcandidatelista) は変換対象の 1 文節を [CANDIDATELIST](https://learn.microsoft.com/en-us/windows/win32/api/imm/ns-imm-candidatelist) に詰める。[一覧の個数と必要量](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcandidatelistcountw) も同じ計算を使う。候補のオフセットは構造体先頭からのバイト数で、文字列は各々終端付き。辞書、カタカナ、元の読みの順で重複を外す。未登録部分は連続して残す。
- [ImmNotifyIME](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immnotifyime) で選択、リストの開閉、確定、取消、変換、復帰を扱う。左右で文節を移し、空白で対象文節の候補を送る。更新を [WM_IME_NOTIFY](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-notify) と WM_IME_COMPOSITION で通知する。必要なキューの空きを変更前に確認する。
- [変換モードの取得](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetconversionstatus) と [設定](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetconversionstatus) は [ローマ字入力のひらがな、カタカナ、直接の半角英数](https://learn.microsoft.com/en-us/windows/win32/intl/ime-conversion-mode-values) を区別する。変換途中の変更、未対応のモードや文章予測はエラー。辞書、通知順、取得失敗時の状態は日本語版 Windows との比較が必要。

## 日本語コードページとカーソル移動

2026-12-26 に Windows 11 26H2 向けの公開契約を確認した。実測は別途 [結果](results.md) に版とロケールを記す。

- [コードページ番号](https://learn.microsoft.com/ja-jp/windows/win32/intl/code-page-identifiers)、[GetOEMCP](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getoemcp)、[IsValidCodePage](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isvalidcodepage) を基に、[実装](../src/codepages.h) では 932 と 65001 を利用可能とした。ACP、OEMCP、THREAD_ACP は変換時に 932 に解決する。UTF-8 をシステムの既定値にするオプションは未対応。
- [GetCPInfo](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getcpinfo)、GetCPInfoEx の [A](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getcpinfoexa) と [W](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getcpinfoexw) では [基本型](https://learn.microsoft.com/en-us/windows/win32/api/winnls/ns-winnls-cpinfo) と [ANSI](https://learn.microsoft.com/en-us/windows/win32/api/winnls/ns-winnls-cpinfoexa)、[Unicode](https://learn.microsoft.com/en-us/windows/win32/api/winnls/ns-winnls-cpinfoexw) の拡張型をそれぞれ 20、284、544 バイトとして検査する。幅、代替文字、先頭バイト範囲、番号を個別に符号化する。表示名は自作。言語と初期化順による最終エラーの差は対象ビルドでも確認が必要。
- [IsDBCSLeadByte](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isdbcsleadbyte) と [Ex](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isdbcsleadbyteex) では後続バイトを検査しない。CharNext の [A](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-charnexta) と [ExA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-charnextexa) は最後の先頭バイトに続く NUL で止める。CharPrev の [A](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-charpreva) と [ExA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-charprevexa) は 2 バイト目が別の先頭バイトにもなる場合を区別する。[前進](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-charnextw) と [後退](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-charprevw) の W 版では、UTF-16 の結合記号、一部の異体字セレクター、サロゲートでの位置を観測した。全 Unicode の書記素境界の検査には使えない。
- [MultiByteToWideChar](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar) と [WideCharToMultiByte](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-widechartomultibyte) に対し [変換](../src/convert.h) の戻り値、出力長、置換の有無、最終エラーを分離した。入力は最大 65,536 単位。変換中は同一ゲストの別の API を呼ばない。結果は実行プロセス内で一度だけ生成し、実際に書き込む領域の検査後に転送する。共有メモリの別ビューを経由して入力が変わっても、再変換で確保量を超えない。長さの照会では出力先に触れない。
- CP932 への近似変換は通貨記号、濁点等の限定された文字を扱う。未実装の近似はエラー 50。明示的な WC_NO_BEST_FIT_CHARS では直接変換できない文字に代替文字を使う。ファイル名、権限、NT の文字列にはこの近似を使わない。

## 日本語のロケールと文字列検索

2026-12-26 に Windows 11 26H2 向けに確認。[MS-LCID 16.0](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-lcid/) と Win32 の [ロケール名](https://learn.microsoft.com/en-us/windows/win32/intl/locale-names)、[識別子](https://learn.microsoft.com/en-us/windows/win32/intl/locale-identifiers)、[個別 LCID がない場合](https://learn.microsoft.com/en-us/windows/desktop/Intl/locale-custom-constants) を参照した。

- [システム](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getsystemdefaultlocalename)、[利用者](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getuserdefaultlangid)、[スレッド](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getthreadlocale) と [UI 言語](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getthreaduilanguage) の初期値にはゲスト定義の ja-JP、0x411 を使う。Linux の環境変数には依存しない。言語パック、スレッド単位の切替、複数 UI 言語の優先順は未対応。
- [名前から LCID](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-localenametolcid)、[LCID から名前](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-lcidtolocalename)、[名前解決](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-resolvelocalename)、[名前の検査](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isvalidlocalename) と [番号の検査](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isvalidlocale) を別々に扱う。[実装](../src/localeid.h) は ja、en、ja-JP、en-US とインバリアントの範囲。言語中立名を許すフラグ、システム既定名、区切り文字、未指定、空の名前と長さ不足時の終端を区別する。
- [GetLocaleInfoEx](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getlocaleinfoex) と [W](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getlocaleinfow)、[A](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-getlocaleinfoa) の [項目](https://learn.microsoft.com/en-us/windows/win32/intl/locale-information-constants) では、日付、時刻、言語、国、通貨等の一部を扱う。数値は 4 バイトで W の容量は 2、A の容量は 4 が必要。CP932 は 2 バイト文字の途中で切らない。公開仕様で確認できない項目 0x999 から OEM コードページの番号が返ったのは、両補助環境の観測に基づく暫定動作。英語の 437、1252 は数値情報だけを提供する。
- [LCMapStringEx](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-lcmapstringex)、[W](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-lcmapstringw)、[A](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-lcmapstringa) は [幅と文字種の変換](../src/width.h) を分け、濁点の結合と分解に伴う長さの増減を許す。大小文字の変換は英字、一部のラテン文字、ギリシャ文字、キリル文字など。全言語の正規化、照合キーや言語ごとの並べ替えは未対応。
- [CompareStringOrdinal](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringordinal) と [FindStringOrdinal](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-findstringordinal) は UTF-16 の単位で比較する。[検索](../src/ordinal.h) は一致する接頭辞の長さを使う KMP 法。ゲスト共有メモリ上のパターンは 1 回読み出し、照合中は実行プロセス内の値だけを参照する。最大 65,536 単位の入力で、連続して重なる一致を先頭・末尾のどちらから指定しても計算量は線形。未実装の文字の大小比較ではエラー 50。
- 変換、幅変更、検索の一時領域は実行プロセス内で同じ 256 KiB を再利用する。同期呼出中に別スレッドへの切替やコールバックが起きないことが前提。再入可能にする際は呼出ごとの分離が必要。顧客やプロセスをまたぐ共有はない。[計測器](../tools/nls-usage) は比較用に 3 領域を独立させた ELF も一時的に生成し、両 ELF で同じ PE を実行する。順序は試行ごとに交替し、戻り値、エラー、出力が変われば失敗させる。

`ja-Jpan` と `ja-Jpan-JP` は同じ 0x1000 で報告されても、GetLocaleInfoEx の名前は別々に扱う。名前から得た内部の添字は LCID 引数としては無効。数値 0x1000 自体の名前照会は既定名に解決する。

## Windows 比較用 PE の実行手順

2026-12-26 確認。対象 Windows と補助機で [自己完結した観測 PE](../tests/record-reference.ps1) に限り、[一意の試験用ディレクトリ](https://learn.microsoft.com/en-us/dotnet/api/system.io.directory.createtempsubdirectory?view=net-9.0) を作成し、同じパスに毎回新しいコピーを置く。作業ディレクトリは別途試験ごとに確保する。コピー前と [読み取り共有だけを許した状態](https://learn.microsoft.com/en-us/dotnet/api/system.io.fileshare?view=net-9.0) で SHA-256 を再照合し、終了までハンドルを保持する。複数の EXE や同梱 DLL が必要な試験と合計プログラムは従来のパスで実行する。

[送受信の遮断規則](https://learn.microsoft.com/en-us/powershell/module/netsecurity/new-netfirewallrule?view=windowsserver2025-ps) を同じパスに対して 1 組作成し、各起動前に [適用中の規則](https://learn.microsoft.com/en-us/powershell/module/netsecurity/get-netfirewallrule?view=windowsserver2025-ps) の個数、有効状態、アクション、プロファイル、方向と [プログラムのパス](https://learn.microsoft.com/en-us/powershell/module/netsecurity/get-netfirewallapplicationfilter?view=windowsserver2025-ps) を照合する。失敗時は実行を拒否し、作成した規則だけを撤去する。外部ネットワークを必要とする試験、顧客からのバイナリ、DLL の探索を行う試験には使わない。変更は正規の Windows 比較機内に限定した。

## ウィンドウクラスと手続きの切替

2026-12-26 に Windows 11 向け Win32 デスクトップ API を確認。新しい [クラス表](../src/classes.h) はゲストプロセスごとに 32 個まで。[WNDCLASSW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-wndclassw) と [WNDCLASSEXW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-wndclassexw) を 72 と 80 バイトで読み込む。構造体中のアドレスは常にゲストの 64 ビット値。コードは実行権限と ARM64 命令の整列を確認し、呼出先もインタープリターで実行する。

- [登録](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassw) と [拡張登録](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassexw) はインスタンスと名前の組で重複を検査し、16 ビットのアトムを発行する。[クラス情報](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassinfow) と [拡張情報](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassinfoexw) は名前とアトムの両方に対応。[登録解除](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-unregisterclassw) は生きている窓がある間はエラー 1412。未登録の名前、廃止したアトム、重複登録を区別する。アトムの有効範囲はプロセス内で、OS 全体の共有、DLL の自動登録解除、システムクラスは未実装。
- [クラス追加領域の取得](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclasslongptrw) と [設定](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclasslongptrw)、[窓の追加領域の取得](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowlongptrw) と [設定](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowlongptrw) には、クラスと窓それぞれ最大 256 バイトの初期化済み領域を使用する。32 ビットの [クラスの設定](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclasslongw) と [窓の設定](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowlongw) も同じ領域に対し、バイト位置で境界を検査。新しい窓の領域サイズと手続きは作成時に複製する。既存の窓の手続きは個別に交換し、[以前の手続きの呼出し](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-callwindowprocw) では 64 ビットの引数と戻り値を維持する。
- [CREATESTRUCTW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-createstructw) は各呼出しのゲストスタックに確保する。[WM_NCCREATE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-nccreate) と [WM_CREATE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-create) の生成拒否は異なる破棄通知を伴う。クラス名はアトム形式を保つか文字列を複製する。タイトルは後者の通知で複製を使う。処理中に窓が破棄された場合は、後から作られた窓に残りの通知を送らない。
- [クラス名](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassnamew)、[実際のクラス名](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-realgetwindowclassw)、[Unicode 判定](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-iswindowunicode) は独自登録した W 版の範囲。名前は 63 UTF-16 単位までで、大文字小文字の同一視は ASCII。クラススタイルは横・縦の再描画、メニュー、カーソル、背景ブラシ、アイコンは指定なしに限定。ANSI と Unicode をまたぐ手続き変換やシステムクラスの置き換えは未対応。

## 子ウィンドウの階層と通知

2026-12-26 に Windows 11 のデスクトップ向け公開仕様を確認。[WS_CHILD](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles) が付いた [CreateWindowExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowexw) は既存の親と同じゲストプロセス・UI スレッドで処理する。別プロセスと共有する窓は引き続き仲介側が所有する最上位の窓だけ。[子の表](../src/wintree.h) は合計 32 個、深さ 6 まで。親の差替えを許さず、HWND にはプロセス位置と再使用しない通番を含める。

- [親](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getparent)、[祖先](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getancestor)、[親子関係](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-ischild)、[兄弟](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindow)、[先頭](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-gettopwindow) を関係ごとに調べる。新規の子は同じ親の末尾。[SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos) で兄弟の前後を変更。各窓の座標を親のクライアント領域相対で持ち、[移動](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-movewindow) 後も画面座標と親の表示状態は祖先をたどって求める。
- [直下の検索](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-findwindowexw) と [点での検索](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-childwindowfrompoint) には孫を含めない。[フラグ付き](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-childwindowfrompointex) で非表示・無効の除外を分ける。[列挙](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumchildwindows) は子孫全体の HWND を開始時に記録し、コールバックで破棄された窓は飛ばす。途中で同じ記憶域を再使用した窓は次回から列挙する。デスクトップ全体の列挙は未実装。
- [ID](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdlgctrlid) は子の作成時の hMenu から取得。[ID 検索](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdlgitem)、[送信](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-senddlgitemmessagew)、[読出し](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdlgitemtextw) と [設定](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setdlgitemtextw) は直接の子を対象にする。[GetMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagew) と [PeekMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-peekmessagew) で親を指定した場合は子孫も対象。
- [実装](../src/childapi.h) は [WM_PARENTNOTIFY](https://learn.microsoft.com/en-us/windows/win32/inputmsg/wm-parentnotify) の作成・明示破棄の通知に ID と HWND を含め、[拡張スタイル](https://learn.microsoft.com/en-us/windows/win32/winmsg/extended-window-styles) で抑止する。[DestroyWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroywindow) は [WM_DESTROY](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-destroy) を親から順に送り、全ての通知が終わってから子を先に WM_NCDESTROY と無効化の対象にする。破棄中の作成・位置変更・別の破棄要求は制限する。

## 子のフォーカスと描画範囲

2026-12-26 に Windows 11 向けの公開仕様を確認。親と子を合わせて一つの UI スレッドで処理する。

- [SetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setfocus) の [入力先](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getfocus) は子や孫を指定可能。[アクティブな窓](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getactivewindow) は最上位の窓。変更先を先に記録し、以前の窓への WM_KILLFOCUS の間に再度変更された場合は古い要求の WM_SETFOCUS を送らない。[有効化](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enablewindow) の確認は対象から親へさかのぼる。[GUI スレッドの照会](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getguithreadinfo) で子を識別できるのは同じプロセスだけ。
- [捕捉](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcapture) と [解除](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasecapture) はデスクトップ上では仲介側でプロセスを選ぶ。実行側は同じ UI スレッド内の対象を保存する。別の窓への変更と同じ窓への再指定で発生する [通知](https://learn.microsoft.com/en-us/windows/win32/inputmsg/wm-capturechanged) を比較。スタンドアロンでの照会・変更は自分のプロセス内に限る。
- [子の更新範囲](https://learn.microsoft.com/en-us/windows/win32/gdi/child-window-update-region) は祖先のクライアント領域と交差する部分に制限する。親の [無効化](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-invalidaterect) は子に伝播する。子だけを無効化した場合、親の更新範囲を増やさない。[領域の検証](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-validaterect) と [更新範囲の取得](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getupdaterect) は窓ごとに管理。[UpdateWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-updatewindow) は受信側とその子孫を親から順に検査する。
- [BeginPaint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-beginpaint) は [背景](https://learn.microsoft.com/en-us/windows/win32/gdi/window-background) の消去要求と実際に消去したかを区別し、[PAINTSTRUCT](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-paintstruct) に保存する。[GetDC](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdc) は更新範囲を消費しない。各窓につき表示 DC は一つまで。[EndPaint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-endpaint) と [ReleaseDC](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasedc) で解放方法と HWND を照合する。
- [描画先の管理](../src/paintarea.h) は各プロセスの最上位窓と子 32 個について、更新用と描画用の画素ビット集合を別々に持つ。最大サイズで 1 窓あたり 48 KiB。仲介側だけに確保する匿名領域で、実際に使用する窓と画面サイズの分だけ触る。[矩形と点](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getclipbox) の判定には [PtVisible](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-ptvisible) と [GetPixel](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getpixel) を併用。色・文字・転送の宛先はパイプに対応する領域内で再検査する。単体起動時は画面外も切り取り、デスクトップでは移動で再表示できるように窓単位の裏面を保持する。
- 位置と寸法は [SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos) と [MoveWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-movewindow) を比較した。同じ寸法で兄弟と重ならず、全体が見えている場合は [画素の転送](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-bitblt) で表示内容を移し、親の露出部分を更新する。一般の重なり、WS_CLIPCHILDREN、WS_CLIPSIBLINGS、非クライアント領域、別の窓 DC を転送元にした直接コピーは未対応。

## 入力欄が孫にある場合の日本語入力

2026-12-26、Windows 11 向けの公開仕様を確認。最上位の選択は仲介側で行い、子の対象決定はその窓を所有する実行プロセスで行う。

- [WindowFromPoint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-windowfrompoint) と [ボタンの押下](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-lbuttondown) に共通の [探索](../src/wintree.h) を使う。同一アプリで表示中かつ有効な子を兄弟の Z 順にたどり、各段階で祖先からはみ出す領域を除く。別アプリで判定できるのは最上位まで。STATIC の透過判定などは対象外。
- [親への通知](https://learn.microsoft.com/en-us/windows/win32/inputmsg/wm-parentnotify) には各祖先のクライアント座標を渡す。[前面化](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mouseactivate) の既定処理は親に問い合わせる。[ホイール](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousewheel) は画面座標のまま入力先へ渡し、未処理なら親に渡す。捕捉中に切断したときはボタンを操作中の子に WM_CANCELMODE を送る。
- [入力コンテキストの取得](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcontext) と [解放](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immreleasecontext) は HWND ごとに回数を照合する。UI スレッドにコンテキストは 1 個。[変換開始時の窓](../src/ime.h) を記録し、フォーカスの移動で未確定の文字を取り消す。独自の候補辞書に限る。
- [試験 PE](../tests/postcard/client.c) は自作のボタンから親への [WM_COMMAND](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-command) と、同じセッションにいる相手への [WM_COPYDATA](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-copydata) を使う。捕捉中の外への移動と、受信欄だけの更新を別々に確認する。
- [画面の送信](../src/paint.h) は子があるときに限り、最外の DispatchMessageW または UpdateWindow が戻る時点まで保留する。各 DC の書込みは従来どおり閉じる時点で仲介側へ反映し、GetPixel で参照できる。途中で最上位の窓を破棄した場合は以前の HWND の保留分を発行しない。

## 標準ボタンとラベル

2026-12-26 に Windows 11 デスクトップ向け公開仕様を確認。対象は同じプロセスの子窓。API を介した操作と、キーボード・マウスからの操作の両方を試す。

- [システムのクラス](https://learn.microsoft.com/en-us/windows/win32/winmsg/about-window-classes) はアプリの登録分と別の表に置く。[クラスのスタイル](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-class-styles) と、各 HWND が持つ [ウィンドウのスタイル](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles) を区別する。アプリが個別のプロシージャを置き換えたときは [CallWindowProcW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-callwindowprocw) で元の処理を呼べる。元のプロシージャを指す値はゲスト内の識別子で、呼出しのたびにクラス、HWND、所有スレッドを照合する。プロセス外の手続きやホストの関数ポインターを渡さない。
- [ボタンの種類](https://learn.microsoft.com/en-us/windows/win32/controls/button-styles) によって選択できる値と [ダイアログコード](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-getdlgcode) が異なる。[押下](https://learn.microsoft.com/en-us/windows/win32/controls/bm-setstate) と [チェック](https://learn.microsoft.com/en-us/windows/win32/controls/bm-setcheck) は独立して保存し、[状態](https://learn.microsoft.com/en-us/windows/win32/controls/bm-getstate) と [選択値](https://learn.microsoft.com/en-us/windows/win32/controls/bm-getcheck) を返す。[スタイルの変更](https://learn.microsoft.com/en-us/windows/win32/controls/bm-setstyle) は種類に限定する。
- [BM_CLICK](https://learn.microsoft.com/en-us/windows/win32/controls/bm-click) はゲストが差し替えたプロシージャにも押下・解放を送り、自動チェックやラジオ選択、捕捉解除を経て [BN_CLICKED](https://learn.microsoft.com/en-us/windows/win32/controls/bn-clicked) を送る。通知先が窓を破棄したときはその HWND の処理を終える。BS_NOTIFY では [フォーカスを得たとき](https://learn.microsoft.com/en-us/windows/win32/controls/bn-setfocus)、[失ったとき](https://learn.microsoft.com/en-us/windows/win32/controls/bn-killfocus)、[ダブルクリック](https://learn.microsoft.com/en-us/windows/win32/controls/bn-dblclk) の通知も実装した。
- [STATIC](https://learn.microsoft.com/en-us/windows/win32/controls/static-control-styles) は文字、矩形、枠に対応する。SS_NOTIFY を設定した子は [クリック](https://learn.microsoft.com/en-us/windows/win32/controls/stn-clicked)、[ダブルクリック](https://learn.microsoft.com/en-us/windows/win32/controls/stn-dblclk)、[有効化](https://learn.microsoft.com/en-us/windows/win32/controls/stn-enable)、[無効化](https://learn.microsoft.com/en-us/windows/win32/controls/stn-disable) を親に知らせる。[表示処理](../src/controlpaint.h) は自前の配色で、文字描画には IB16 が必要。[既定のフォント](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-getfont) だけを使う。個別フォント、オーナー描画、テーマ、折返し、ニーモニック、画像付きのボタンは未実装。ダブルクリックの時間判定は未実装で、試験では該当メッセージを直接送っている。

## ダイアログ項目を操作する API

2026-12-26 に Windows 11 デスクトップ向け公開仕様を確認。通常の親窓と子窓を使い、各 API がどのメッセージをどこへ送るかを [自作のコントロール](../tests/dlgcheck) でも比較した。

- [CheckDlgButton](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-checkdlgbutton) と [IsDlgButtonChecked](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-isdlgbuttonchecked) は ID で子を検索して送信する。[CheckRadioButton](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-checkradiobutton) の対象は指定の ID 範囲。[Tab の移動順](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getnextdlgtabitem) は表示中で有効な WS_TABSTOP を、[グループ内の移動](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getnextdlggroupitem) は WS_GROUP の境界を使う。どちらも子の Z 順を使う。WS_EX_CONTROLPARENT による再帰は扱わない。
- [GetDlgItemInt](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdlgitemint) と [SetDlgItemInt](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setdlgitemint) はゲストスタックに作業領域を取り WM_GETTEXT、WM_SETTEXT を使う。符号付きの下限を含め、演算を符号なし 32 ビットで行う。ASCII・全角・アラビア系の数字 2 範囲と〇を比較した。補助 Windows での限界値の扱いは対象の日本語版で追試する。

## 単一行の入力欄

2026-12-26 に Windows 11 向けの [標準 EDIT](https://learn.microsoft.com/en-us/windows/win32/controls/about-edit-controls) と [スタイル](https://learn.microsoft.com/en-us/windows/win32/controls/edit-control-styles) の公開仕様を確認。親、子、サブクラスの処理を [同じゲストスレッド](../src/window.h) に戻す。複数行、Rich Edit、独自フォント、縦書き、複雑な文字の整形には未対応。

- [文字列の保持](../src/editbuffer.h) は 1 欄最大 32,767 UTF-16 符号単位。入力の [設定上限](https://learn.microsoft.com/en-us/windows/win32/controls/em-limittext) は初期 30,000 で、[取得値](https://learn.microsoft.com/en-us/windows/win32/controls/em-getlimittext) と内部容量を区別する。`WM_SETTEXT` は設定上限を超えても入るが、内部容量を超える場合は失敗を返し、親に `EN_ERRSPACE` を送る。[行の取得](https://learn.microsoft.com/en-us/windows/win32/controls/em-getline) と通常の文字列取得では終端の扱いが違う。
- [選択](https://learn.microsoft.com/en-us/windows/win32/controls/em-setsel) と [照会](https://learn.microsoft.com/en-us/windows/win32/controls/em-getsel) の位置は符号単位。入力、削除、[置換](https://learn.microsoft.com/en-us/windows/win32/controls/em-replacesel) ごとに変更前後の選択範囲を持つ。連続して打った文字と連続削除はそれぞれまとめ、[取消](https://learn.microsoft.com/en-us/windows/win32/controls/em-undo) は 1 段で再適用もできる。上限変更後の復元も未選択部分は保持する。
- [最大長](https://learn.microsoft.com/en-us/windows/win32/controls/en-maxtext)、[更新前](https://learn.microsoft.com/en-us/windows/win32/controls/en-update)、[変更](https://learn.microsoft.com/en-us/windows/win32/controls/en-change) の通知から親が同期的に再入できる。通知前にゲスト入力を読み切り、通知中の破棄・再作成で別の子を更新しないよう HWND と変更番号を照合する。最終エラー値も親から読めるように TEB に反映する。
- [コピー](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-copy)、[切り取り](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-cut)、[貼り付け](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-paste) は [セッション専用の仲介](../src/editclip.h) で行う。扱う形式は CF_UNICODETEXT、終端込み 4,096 バイト。所有者通知の宛先は最上位窓。ホストやブラウザのクリップボードには届かない。[パスワード](https://learn.microsoft.com/en-us/windows/win32/controls/em-setpasswordchar) は表示を隠しコピーを抑止するが、ゲストや同じアプリからの取得を防ぐ機構には使えない。
- [余白](https://learn.microsoft.com/en-us/windows/win32/controls/em-setmargins)、[文字位置](https://learn.microsoft.com/en-us/windows/win32/controls/em-posfromchar)、[逆引き](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos) には描画と同じ IB16 の幅を使う。フォント指定は `--font fonts/IB16.ibf`。[単語境界](https://learn.microsoft.com/en-us/windows/win32/controls/em-setwordbreakproc) が登録されていると Ctrl と矢印で [ゲスト関数](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nc-winuser-editwordbreakprocw) に一時的な複製を渡す。既定の区切りは空白など一部だけ。クリック位置や折返し位置の Windows との画素単位の比較、全書記素の移動規則は未検証。

### 実行側のメモリ予約

[実行側](../src/main.c) と [仲介側](../src/broker.h) のアドレス空間上限はそれぞれ 32 MiB。起動元が指定したさらに低い上限も維持する。4 本の DLL と EXE の展開先を分離前に確保していたため、子窓の描画領域を増やした後、仲介側が自分の領域を確保できないケースを手元で再現した。

実行側だけが使う展開先、ヒープ、スタック、システムイメージと検索カーソルはプロセス分離後にまとめて予約する。入力欄は履歴と作業用領域を含め約 4.1 MiB の匿名領域を別に予約し、必要なページだけ使う。この予約だけが失敗した場合は入力欄の生成時にエラー 8 を返す。必須領域の確保失敗は仲介側の起動通知を消費してから報告し、パイプ切断で診断が失われるのを防ぐ。PE ヘッダーの解析とゲスト実行は従来どおりシステムコール制限の有効化後に行う。

## プロセスごとの DLL

2026-12-27 確認、Windows 11 26H2 向け。[DLL のアドレス空間](https://learn.microsoft.com/en-us/windows/win32/dlls/about-dynamic-link-libraries)、[初期化と解放](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-entry-point-function)、[Windows の検索順](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order) を参照。同じファイル名でも実行プロセスごとにコード、可変データ、参照数、TLS、モジュール一覧とパスを持つ。Windows の検索順全体の再現は未完。試験アプリが参照できる自作 DLL は運用者がプロセスごとに選んだ最大 4 本に限定する。

- [入力の割り当て](../src/images.h) で先に 32 MiB のアドレス空間上限を適用し、EXE と DLL を別々の無名マッピングに読み込む。既存の低い上限は維持する。Linux の [子プロセスのメモリ継承](https://man7.org/linux/man-pages/man2/fork.2.html) と [munmap の範囲](https://man7.org/linux/man-pages/man2/munmap.2.html) に従い、各実行プロセスはもう片方の入力領域を解放。仲介側にはインストール済み EXE と DLL の照合に必要な原本だけを残す。`munmap` の番号は Linux v6.8 の [x86-64](https://github.com/torvalds/linux/blob/v6.8/arch/x86/entry/syscalls/syscall_64.tbl) と [arm64 が採用する汎用定義](https://github.com/torvalds/linux/blob/v6.8/include/uapi/asm-generic/unistd.h) で確認。隔離後に解放や再マップを試みても拒否する。
- PE ヘッダーの解釈は seccomp 適用後に開始。`--dll` は先の EXE、`--peer-dll` は後の EXE のみに許可。`--dynamic` は両方の候補に適用し、起動時に到達しない DLL の初期化を遅らせる。SYS に対する DLL 指定は拒否する。インストール済み EXE の DLL は専用ディレクトリ内にある承認済みのものだけを読み込む。1 プロセスに別 ISA の DLL を加えると Machine 不一致で停止する。ARM64EC、ARM64X の混在規約は未実装。
- [GetModuleFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulefilenamew) と [GetModuleHandleW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandlew) は呼び出し元の EXE と DLL を参照。[CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw) の対象は指定済みの子 EXE と照合する。DLL 一覧に同名の別実体があっても優先順位に影響しない。
- [ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess) の終了値は親が [GetExitCodeProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess) で読む。ランタイムの実行失敗は別の診断フラグで知らせる。片側のロードに失敗した場合、他方の終了値が非ゼロでも CLI は診断付きで 255 を返す。

## ビット位置、個数と並び替え

2026-12-27 確認。[Intel 64 SDM 093 Vol.2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)、[LZCNT](https://cdrdv2-public.intel.com/868140/253666-089-sdm-vol-2a.pdf#page=686)、[TZCNT](https://cdrdv2-public.intel.com/671110/325383-sdm-vol-2abcd.pdf#page=1455)、[MSVC 17 のビット検索](https://learn.microsoft.com/en-us/cpp/intrinsics/bitscanforward-bitscanforward64?view=msvc-170) と [POPCNT](https://learn.microsoft.com/en-us/cpp/intrinsics/popcnt16-popcnt-popcnt64?view=msvc-170)、[Armv8-A A64 ISA Overview 2015 年版](https://developer.arm.com/-/media/Files/pdf/graphics-and-multimedia/ARMv8_InstructionSetOverview.pdf#page=23)、[Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) と LLVM 18.1.3 の命令エンコードを使用。

- [x64](../src/x64.h) は BSF、BSR、POPCNT、LZCNT、TZCNT の 16、32、64 ビットのレジスターとメモリ、BSWAP の 32、64 ビットを実装。入力ゼロで BSF と BSR は ZF を立て、値が未定義の宛先は維持する。LZCNT と TZCNT は入力ゼロのとき幅を返して CF を立て、出力ゼロのとき ZF を立てる。試験 PE には POPCNT、LZCNT と BMI1 の TZCNT を要求する。これらの拡張を持たない参照機での別解釈は対象外。
- [A64](../src/arm.h) は W と X の CLZ、CLS、RBIT、REV、REV16 と X の REV32 を実装。入力ゼロで C の未定義演算に到達しない。[Advanced SIMD](../src/neon.h) は CNT、UADDLV、SADDLV を実装。集計後に宛先の残りを消去し、ソースと同じレジスターも処理する。予約幅は診断で停止する。
- コンパイラーが出力した `popcnt r11,r10` と `clz x12,x11` で実行停止を再現し、[そのままの機械語](../tests/countbits/unit.h) を単体試験に追加した。ビット境界、ゼロ入力、フラグ、PC 相対参照、ページ末尾を越える読み取りの失敗、XZR、符号付き集計も検査する。

## 演算フラグと Windows の実行状態

2026-12-27、Windows 11 26H2 向け。[Intel 64 SDM 093](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) の Vol.1・2、[RFLAGS の転送](https://cdrdv2-public.intel.com/843827/253665-sdm-vol-1-dec-24.pdf#page=197)、[Armv8-A A64 ISA Overview 2015 年版](https://developer.arm.com/-/media/Files/pdf/graphics-and-multimedia/ARMv8_InstructionSetOverview.pdf#page=28)、[A64 条件付き選択](https://developer.arm.com/community/arm-community-blogs/b/architectures-and-processors-blog/posts/the-a64-isa-and-compilers)、Microsoft の [x64 CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context) と [ARM64_NT_CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-arm64_nt_context) を参照。ゲストの命令とフラグをホストの状態から独立に保持する。

- 桁上がりを含む加算と借りを含む減算を [共通処理](../src/flags.h) とした。減算の借りは x64 で CF、ARM64 で C の反転。入力を加えた右辺が幅を越えても桁上がりと符号付きオーバーフローを区別する。AF は下位 4 ビットの桁上がり・借りを表す。
- x64 の PUSHFQ、POPFQ と 16 ビット形式、LAHF、SAHF、CLC、STC、CMC、CLD、STD を実装。ユーザーモードで IF と IOPL は変更させない。未対応の TF、NT、AC、ID の設定は診断して停止。スタック参照に失敗した命令は RSP とフラグを維持する。
- ARM64 で NZCV の読み書き、ADC、ADCS、SBC、SBCS と CSEL、CSINC、CSINV、CSNEG の W・X 形式を実装。条件が成立したときは変形前の第 1 オペランドを使う。
- スレッド別に AF と DF を保存し、[CONTEXT の記録](../src/context.h) と [例外復帰](../src/exception.h) に同じ定義を使用する。[実際の命令列](../tests/flagstate) は各スレッドで異なるフラグを設定し、状態を読む前に 1,040 命令を実行する。切り替え間隔は 512 命令。外部 API を呼んだ後のフラグ保持は仮定しない。

## 反復命令と複数レジスターの転送

2026-12-27 確認。[Intel SDM 093 Vol.2](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)、090 版の [REP、REPE](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf#page=1851) と [REPNE](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf#page=1853)、Armv8-A の [A64 DDI0602](https://developer.arm.com/documentation/ddi0602/latest/) と [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) を使用。命令のバイト列は LLVM 18.1.3 の `llvm-mc -show-encoding` と照合した。

- [x64](../src/x64.h) は MOVS、STOS、LODS、CMPS、SCAS の 1・2・4・8 バイト形式と、REP、REPE、REPNE の組み合わせを実装。既定の 64 ビットアドレスに限定。RCX がゼロの反復はメモリに触らない。1 要素ずつ実行枠を消費し、続きは同じ PC で再開する。転送できた要素だけ DF に従って RSI や RDI を進める。繰り返す比較でアクセス違反が発生したときに開始時のフラグを保つため、比較結果のフラグは最後に反映する。
- [ARM64](../src/neon.h) は Advanced SIMD の LD1〜LD4 と ST1〜ST4 の複数構造体形式を実装。順次配置と交互配置、レジスターの 31 から 0 への折り返し、64 ビット幅での上位消去を検査する。後置加算は全体が成功してから行う。単一レーン形式と複製ロードは対象外。
- [メモリ検証](../src/memory.h) では最大 64 バイトの全域にアクセス権を要求。共有ビューの仲介は 1 回 32 バイト以内を維持し、複数区間全体の原子性は保証しない。MOVS と CMPS は 2 つの共有ビューを同時に保持せず、読み取り後に最初の区間を返す。SIMD の書き込みがビュー端を越える場合は最初の区間から保存しない。実 CPU で起こり得る途中までの書き込みとメモリ順序の全パターンは未検証。

## 文字列の一覧と選択

2026-12-27 確認、Windows 11 26H2 の Win32 デスクトップを対象とする。[LISTBOX](https://learn.microsoft.com/en-us/windows/win32/controls/about-list-boxes)、[スタイル](https://learn.microsoft.com/en-us/windows/win32/controls/list-box-styles)、[メモリ予約](https://learn.microsoft.com/en-us/windows/win32/controls/lb-initstorage)、[項目の値](https://learn.microsoft.com/en-us/windows/win32/controls/lb-setitemdata)、[選択範囲](https://learn.microsoft.com/en-us/windows/win32/controls/lb-selitemrangeex)、[位置指定](https://learn.microsoft.com/en-us/windows/win32/controls/lb-itemfrompoint)、[Windows エラー番号](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--1300-1699-) と独自の Windows 試験を使用。

- [記憶領域](../src/listbuffer.h) は固定行高・単一列、512 項目、終端込み計 49,152 符号単位、1 件の本文は最大 32,767 符号単位。EDIT と同じ予約域を共用し、未使用の項目は触らない。文字列を内部に複製し、項目データは解釈せず 64 ビットのまま保持する。削除時は文字列と添字を詰め直す。予約を超えて追加すると 32 件ずつ拡大し、上限を超える予約は LB_ERRSPACE。容量と境界は [単体試験](../tests/listunit.c) でも検査する。
- [メッセージ](../src/listbox.h) は単一・単純複数・拡張選択を区別し、選択、フォーカスを示す行、選択開始行、表示開始行を独立に管理する。空の領域、表示外、挿入・削除とリセットも比較した。[前方一致](https://learn.microsoft.com/en-us/windows/win32/controls/lb-findstring) と完全一致では、扱える文字の大文字小文字を区別しない。整列は ASCII 英数字だけに限定し、未対応の文字はエラー 50。日本語の照合順や正規化の完全な一致は未検証。
- [キーとポインター](../src/listinput.h) は [仮想キーの親通知](https://learn.microsoft.com/en-us/windows/win32/controls/wm-vkeytoitem) の戻り値で既定処理、親側の処理、行指定を区別する。[文字の親通知](https://learn.microsoft.com/en-us/windows/win32/controls/wm-chartoitem) は文字列なしのオーナードローが対象。通常の文字列リストで文字検索は自分で行う。[選択変更](https://learn.microsoft.com/en-us/windows/win32/controls/lbn-selchange) の途中に親が項目を削除したり、子を破棄したりする再入も検査する。
- [描画](../src/listview.h) は自作の色・枠と IB16 で行う。実装していないオーナードロー、複数列、スクロールバー付きの作成等は失敗する。複合キー、項目間の自動スクロール、連続文字検索の時間制御と Windows テーマの一致は残る。

### 文書一覧を使う DLL と乗算

[仕分け箱](../tests/tray) は専用 DLL の `FindFirstFileW`、`FindNextFileW`、`ReadFile`、`MoveFileW` でセッションの文書を扱う。移動後の `PostMessageW` は相手に再読込を知らせ、相手は自分の DLL でファイルを開き直す。相手のポインターを渡さない。起動時と再開時に EXE ごとの DLL を承認する。

ARM64 版 DLL の `ListFiles` で停止した `9bad4ec0` を [命令試験](../tests/bits.c) に追加した。[Armv8-A A64 ISA Overview 2015 年版 p.25](https://developer.arm.com/-/media/Files/pdf/graphics-and-multimedia/ARMv8_InstructionSetOverview.pdf#page=25) と LLVM 18.1.3 の命令語を 2026-12-27 に照合。UMADDL、UMSUBL、SMADDL、SMSUBL と別名命令では乗数と被乗数の下位 32 ビットを符号またはゼロ拡張し、64 ビットの積を X レジスターの値に加減する。NZCV を変更しない。

## 保存先に置いた DLL の照合

Windows 11 26H2 向け、2026-12-27 確認。[検索順](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order) と [GetModuleFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulefilenamew) を参照。同名の DLL を ISA ごとに別の場所に置けるよう、`--image-dir` と `--peer-image-dir` でそれぞれ `C:\Inchiki\` 直下の仮想ディレクトリを 1 つ指定する。`--installed` と `--volume-child` のうち保存先から実行する側でのみ使用できる。

- [起動処理](../src/images.h) は UTF-8 の指定を BMP に限って受け付け、区切り文字、親参照、ドライブ名、DOS 予約名、末尾の空白やピリオドを拒否する。ファイル名込みで相対パスは UTF-16 で最長 63 単位。モジュール名の位置、コマンドラインと PEB に渡すパスを合わせる。ホストのディレクトリはゲストに渡さない。
- 運用者が選んだ EXE と最大 4 本の DLL をプロセスごとに [仲介側](../src/disk.h) が全バイト照合する。書き込み中、削除待ち、重複などのエラーは一式を固定する前に返す。子の起動に失敗しても一部だけが固定されたまま残らない。デスクトップを開くときは両組の照合後に実行を許可する。
- 各プロセス専用の要求路で 0 は EXE、1～4 は DLL を表し、受領はそれぞれ 1 回に限る。実行に使うバイトは保存先から渡す。欠損時は終了し、照合用の原本から補わない。`--dynamic` 指定時にも初期化前に一式を固定し、プロセス終了時に解除する。この照合の前提は原本と選択者の信頼性であり、署名、PE の正当性やホスト側での改変までは保証しない。

[自作セットアップ](../tests/traysetup/setup.c) は [CreateDirectoryW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createdirectoryw) で「仕分け64」と「仕分けARM」を作る。[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) の CREATE_NEW で各 EXE と IBCatalog.dll を展開し、[書き出し](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers) を確認する。起動指定時には絶対パスで子を起動し、子が「受信」と「保管」と文書 8 件を準備する。子の作成に失敗した場合は今回作成したファイルとディレクトリを戻す。起動後に子が失敗した場合は利用中のファイルを残す。明示的な削除は 4 本をすべて比較してから実行し、最後に [ディレクトリを削除](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-removedirectoryw) する。削除途中の電源断からの復旧は未実装。

## 閉じたハンドルと開いたままのオブジェクト

Windows 11 26H2、x64 と ARM64 向け。2026-12-27 に [CloseHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-closehandle)、[DuplicateHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-duplicatehandle)、[継承](https://learn.microsoft.com/en-us/windows/win32/procthread/inheritance) と [NtQueryDirectoryFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntquerydirectoryfile) を確認。文書一覧を何度も開くと、閉じた参照にも 64 個の上限を適用していたため、空きがあっても失敗した。

- [共通の番号規則](../src/handleid.h) は同時に使える枠を各表 64 個に保つ。未使用の枠から順に使い、使用済みの枠は閉じたときだけ再割り当てする。32 ビット正数のうち下位 2 ビットを 0 にして、種類、世代と添字を照合する。再割り当ては 1 枠につき最大 262,144 回で、その後は枠を退役させる。プロセスは要求の届いたパイプで決める。Windows の具体的な番号や再利用順を推定したものではない。
- [ファイルと同期オブジェクト等](../src/handles.h) は複製、待機、子への継承に対応する。継承対象には同じ番号、権限と参照を渡す。開き直したファイルの位置は 0。複製・継承した参照同士は元の位置と列挙カーソルを共有し、最後の参照が閉じるまで別のオープンに割り当てない。パイプと子の作成には、空いた 2 枠を先に探す。隣接は不要で、足りないときは片方も消費しない。
- [レジストリ](../src/registry.h) は [RegCloseKey](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regclosekey) と [RegOpenKeyExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeyexw) を参照。NT の親キー、照会と終了も同じ表で検査する。[サービス](../src/scm.h) は [CloseServiceHandle](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-closeservicehandle) と [DeleteService](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-deleteservice) に従い、管理用の参照と個別のサービス参照を区別する。削除待ちはサービス停止後かつ参照がなくなった時点で処理する。
- [仮想装置](../src/devhandles.h) は同じ仲介プロセス内のドライバー再起動にまたがって番号の世代を保持する。[IRP_MJ_CLOSE](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/irp-mj-close) を参照。複製を残して元の番号を閉じた段階ではまだ使用中として扱う。
- [ドライバーの次の要求](../src/devbus.h) を待つパケットでは、受信容量 272 は転送量を示さない。SYS 専用の経路で正しい容量の要求に限り要求時に 1、送出前に位置情報 16 バイトと実際の入力長 0～256 バイトを計上する。完了時の要求と返送データの計上は別に行う。転送上限、命令上限、期限を変更しない。

### 部分的な再描画と送信

[描画時の座標変換](../src/display.h) を終えてアクセスした行を所有者ごとに記録する。子ウィンドウの原点、クリッピング、上下の重なりを考慮する前の座標で範囲を決めると更新を取り落とす。読み取りも含めて印を付け、確定時に 16 バイトずつ従前の画像と比較する。実際に変わった行だけを確定し、画面上の行に直して [合成](../src/workspace.h) する。隠れた部分も確定画像に残す。初回、移動、表示の切替、Z 順の変更は影を含む全画面を作り直す。差分が空の場合も応答の連番を進める。

[差分試験](../tests/compose.c) は別に保持した全行を毎回合成して確定画像・画面・差分復元結果を照合する。両プロセスが描画中の状態、同じ値の上書き、子の 1 行、画面外、最終画素を含む。全画面の PPM と行単位の送信をそれぞれ検査する。`tools/composition-usage` では同じ ELF で全行確定・全行合成と部分確定・部分合成を比較し、1 回 512 フレームを 3 組実行する。どちらも出力は同じ差分形式とし、比較対象は送信量を保ったまま削減できる処理時間。画面への出力を含むホスト単体の合成試験で、ゲスト命令、ブラウザーや回線は計測に含めない。

### 選択式コンボボックスと一時表示

2026-12-27 確認。Win32 の [スタイル](https://learn.microsoft.com/en-us/windows/win32/controls/combo-box-styles)、[項目の追加](https://learn.microsoft.com/en-us/windows/win32/controls/cb-addstring)、[項目のデータ](https://learn.microsoft.com/en-us/windows/win32/controls/cb-setitemdata)、[一覧の幅](https://learn.microsoft.com/en-us/windows/win32/controls/cb-setdroppedwidth)、[表示範囲](https://learn.microsoft.com/en-us/windows/win32/controls/cb-getdroppedcontrolrect) を参照。対象は日本語版 Windows 11 26H2。以下の版依存の観測は [補助環境](results.md#配送手配と選択式コンボボックス) に限る。

- [COMBOBOX](../src/combobox.h) の `CBS_DROPDOWNLIST` を扱う。閉じた欄と一覧の高さ、幅、選択、先頭行、ホイールの端数を個別に保持。固定行高の LISTBOX と文字列・64 ビットの項目データの格納を共用する。上限は 512 行、UTF-16 で合計 49,152 符号単位、1 件 32,767 符号単位。自動整列は大文字小文字を区別しない英数字の比較に限定する。日本語の照合順序が必要な整列はエラーにする。
- [CB_SETITEMHEIGHT](https://learn.microsoft.com/en-us/windows/win32/controls/cb-setitemheight) の説明には選択欄を指定する値として 1 がある。両補助環境の [実測](../tests/cbsize/client.c) では `WPARAM` の全 64 ビットが 1 のとき選択欄を変更する。1 と [ゼロ拡張した 0xffffffff](../tests/cbheight/client.c) は行の指定となった。[文字列の取得](../tests/cbtext) は終端分を確保して書き込み、切り詰め時の戻り値とバッファの実際の内容を別々に比較する。
- [CB_SETCURSEL](https://learn.microsoft.com/en-us/windows/win32/controls/cb-setcursel) での選択は親に通知しない。[入力](../src/comboinput.h) では閉じたときの矢印による選択で [CBN_SELENDOK](https://learn.microsoft.com/en-us/windows/win32/controls/cbn-selendok)、[CBN_SELCHANGE](https://learn.microsoft.com/en-us/windows/win32/controls/cbn-selchange) の順に送る。開いた状態の矢印による選択では変更を通知し、Enter で確定、Esc で取消の通知を送って [CBN_CLOSEUP](https://learn.microsoft.com/en-us/windows/win32/controls/cbn-closeup) を送る。フォーカス喪失時の順序と、同期通知の途中で親が選択・削除・全消去する場合も試験する。
- 一覧を子の領域外に表示するため、[描画側](../src/comboview.h) と入力側が同じ親のクライアント座標で上開き・下開きを決める。仲介側はパイプで所有者を決め、[一時表示](../src/transient.h) を各プロセス 1 枚に制限する。検査した矩形を消去し、確定する間だけ元の画像と交換する。元の画像を戻した行は次の更新対象にする。確定中にゲストを呼び出さない。デスクトップで 2 枚合わせ最大 1,179,648 バイトの画素領域を予約し、要求時に処理面積も課金する。[単体試験](../tests/transient.c) は互いに未確定の描画、裏での更新、画面端、不正な矩形、前回の残像を検査する。

編集式・常時展開式、オーナー描画、別の窓にはみ出す一覧、個別の ComboLBox ハンドル、テーマや DPI による寸法の違い、支援技術は未対応。拡張 UI やポインター操作の全通知順序は未照合。

### 画素演算の整数 SIMD

2026-12-27。参照は [Intel SDM Vol.2 版 093](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)、[Arm A64 DDI0602](https://developer.arm.com/documentation/ddi0602/latest/)、[Arm Neon Intrinsics Reference 2026Q1 ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html)。命令語は LLVM 18.1.3 の llvm-mc と自作 PE の llvm-objdump で確認した。

[最適化したゲスト](../tests/pixelmix/client.c) は 257 画素の濃淡 2 列と不透明度を標準入力から受け取る。最小、最大、四捨五入した平均、飽和加算と減算、絶対差、閾値選択、不透明度の合成、輝度の 9 列を出力する。行頭は 1 バイトずつずれ、端の画素はスカラー処理になる。合成ではゲスト側の乗算とシフトによる 255 除算を、[ホスト側の直接の除算](../tests/pixelmix/expected.awk) と比較する。

- [共通の演算](../src/packed.h) は符号付き比較、飽和、積和を符号なしのホスト整数で処理し、飽和の有無を返す。ARM64 では FPSR.QC に累積し、SSE2 では変更しない。入力と宛先が重なる場合、並べ替えや幅の変換では変更前の全入力を使う。シフト幅が要素幅以上のときはホストの未定義動作を避ける。
- [x64](../src/sseint.h) の最初の停止は RVA 0x1139 の PMINUB。その後 0x12f4 の PACKUSWB、0x155a の PMADDWD、0x15af の PSRLD を [命令単体で再現](../tests/packed.c) した。PMADDWD の -32768 同士の積を 2 つ足すと結果は 0x80000000。シフトの可変カウントは下位 64 ビット全体を読む。即値形式は ModR/M のレジスター指定だけを許す。
- [ARM64](../src/neonint.h) の最初の停止は RVA 0x1114 の UMIN。0x1268 の TBL、0x141c の UMULL2、0x1458 の USRA、0x1524 の RADDHN を順に再現した。表は最長 4 レジスターで v31 の次は v0。表外の添字では TBL は 0 を書き、TBX は元の値を残す。幅を広げる演算では上位側の入力を選択できる。縮小時は出力の上位側へ書く場合に限り下位側を保存する。
- 対応は従来の SSE2 と Advanced SIMD の一部。未実装の形式は命令と位置を診断して停止する。AVX、SVE、全命令の例外順序、実機間の性能比較は未検証。

## 画像を拡大縮小して重ねる

2026-12-27、Windows 11 26H2 の Win32 デスクトップ x64、ARM64 向け。座標・引数・効果は [StretchBlt](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-stretchblt)、[SetStretchBltMode](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setstretchbltmode)、[GetStretchBltMode](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getstretchbltmode)、[SetBrushOrgEx](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setbrushorgex)、[GetBrushOrgEx](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getbrushorgex) に従う。倍率の端数、DIB の予約バイト、エラー値は自作の比較 PE で調べた。試験機は英語版 2 種であり、対象版との照合は残る。

- [転送](../src/scale.h) は符号付き 32 ビット座標を 64 ビットに広げ、負の寸法で軸を反転する。通常は出力画素の中心から入力位置を求め、縮小時の BLACKONWHITE と WHITEONBLACK は前回の位置から取りこぼす画素を含めて AND、OR する。反転なしで幅・高さの差がともに 1 以内のときは左上が基準。余った最終列、最終行、隅の順に延長する。DIB が同一なら先の転送の結果が後の読み出しに影響する。大きさの差がそれ以上なら入力を退避する。
- [透明色](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-transparentblt) と [GDI 版](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gditransparentblt) は COLORREF と BGR を区別する。資料には 32 bpp のアルファがコピーされるとある。今回の [BI_RGB の比較](../tests/gditrans/client.c) では透明色の画素は転送先が保持され、書き込む画素は上位 8 ビットが 0 になった。この観測を他の画像形式に一般化しない。
- [AlphaBlend](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-alphablend) と [GdiAlphaBlend](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gdialphablend) は [BLENDFUNCTION](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-blendfunction) の 4 バイトを値渡しで受ける。一定の不透明度だけを使う場合は加算後に丸める。画素別アルファでは乗算済みの RGB と転送先の寄与をそれぞれ丸め、和を 255 に制限する。同一面の重なる領域、負の寸法、画素別指定の 24 bpp 入力を拒否する。
- [GradientFill](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gradientfill)、[GdiGradientFill](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gdigradientfill) の [頂点](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-trivertex) と索引はすべて検証してから描画する。[長方形](../src/gradient.h) は 16 ビットの成分を整数ステップで補間する。透明度合成は行わない。32 bpp の上位バイトには長方形で観測された補間値を保存する。三角形は頂点の回る向きを揃え、上と左の辺を含めて面積比で補間する。
- [作業領域](../src/rasterarea.h) は同一ワーカーの既存の画素領域 2 MiB の空き部分だけを使う。DIB の公開先、予約ページ、同時に使う別の退避領域とは重ねない。API 処理は同期的に完了し、作業中にゲストを呼ばない。画面の場合は未送信分を先に描き、画面を所有する仲介プロセスが DC の可視領域と更新範囲を確認する。座標を子窓から画面に変換するのも仲介側。別の窓の画素やアドレスを指定する通信項目は設けない。
- 一度に扱うメッシュ、頂点は各 256 件まで。単色ビットマップを使う拡大縮小や、未実装のモードでの転送にはエラーを返す。画素の処理量は走査前に実行枠から引き、容量不足や計算量超過は描画前に拒否する。多色ブラシ、パレット、論理座標変換、ICC、プリンタは未検証。

### HALFTONE の比較範囲

[Win32 の指定](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setstretchbltmode) だけでは縮小時の各色の丸めや境界処理を一意に決められない。2026-12-27 に自作 PE で [比較した値](results.md#画像の転送と補間) から、次の計算を選んだ。係数や明度判定はこの実装の近似。Windows 内部の計算方法は未確認。

1. [入力範囲](../src/halftone.h) は軸ごとに整数で表す。各出力画素の端までの累積被覆率を 65536 段階で切り捨て、隣との差を重みにする。画素ごとに丸めてから重みを足すと、単色でも合計値がずれる。面積が減らない場合は点で標本化する。
2. 両軸を縮める場合、[交互に現れる 2 色](../src/descreen.h) を検出し、連続した市松模様の平均と、斜線の端での明るい側の補正を分ける。元の画素だけから周囲の配置を判定し、補正した画素は入力に書き戻さない。横方向を先に平均して丸め、縦の平均は小数部を残して上下左右から輪郭を補正する。片軸だけの縮小ではその軸の両隣を使う。
3. [片軸を伸ばし他方を縮める](../src/mixedscale.h) 場合で面積が減るときは、縮小、輪郭補正、拡大、平滑化の順に処理する。伸ばした軸に沿う線の寄与を、距離に応じて指数を変える関数で近似する。係数の計算も固定小数点。片側 1024 画素を超える範囲や、転送全体の計算量が上限を超える場合は ERROR_NOT_ENOUGH_MEMORY で中止する。
4. 部分描画の境界を画像の端として扱うと、再描画で継ぎ目ができる。必要な範囲だけ元画像の周囲を読み、転送先を確実に書き換える SRCCOPY では読み戻しを省く。透明色や転送元の欠けで古い画素を残す場合は保持する。[単体試験](../tests/scaled.c) では分割描画と一括描画、上下左右の反転、2048 画素の走査線、転送数、描画対象外の領域を照合する。

### 絵工房のファイル形式と送信

2026-12-27、Windows 11 26H2 の Win32 デスクトップ向け。[CreateDIBSection](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createdibsection) で上から下へ並ぶ 32 bpp の画像を 2 枚作り、直接アクセスの前に GdiFlush を呼ぶ。保存時には [BITMAPFILEHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapfileheader) と [BITMAPINFOHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfoheader) を合わせた 54 バイトのヘッダーに、下から上へ並ぶ BGR の 48 バイトを 12 行続ける。色は 24 ビットで、背景を透過するのは画面上の見本だけ。[WM_COPYDATA](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-copydata) も同じ 630 バイトを渡す。受信側は送信元の HWND、種別、長さとヘッダーを確認し、同期呼び出しが戻るまでに自分の受信欄へ複写する。編集欄への反映と保存は別操作とした。保存ファイル形式をこの自作仕様に固定し、検査のため 631 バイトまで読む。

## メッセージとハンドルの同時待機

2026-12-27 確認。Windows 11 26H2 x64 / ARM64 の Win32 デスクトップ向け。判断の根拠は [MsgWaitForMultipleObjects](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjects)、[Ex 版](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex)、[WaitMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-waitmessage) と自作の観測 PE。

- [ゲスト側](../src/msgwait.h) で、スレッドごとの投稿、タイマー、描画要求と、[仲介側](../src/broker.h) に残る入力の種類を合わせる。[GetQueueStatus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getqueuestatus) の上位語は現在の種類、下位語は前回の確認以降の変化。[GetInputState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getinputstate) はキーとボタンを調べる。確認だけでは入力を取り出さず、実行命令数の割当も増やさない。
- [PeekMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-peekmessagew) は削除しない場合も既読にする。範囲を絞る場合は QS_ALLPOSTMESSAGE を別に扱う。MWMO_INPUTAVAILABLE は既読を含める。[PostQuitMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postquitmessage) の終了要求は別の印を持たせ、通常の投稿を先に処理する。
- 最大 63 個の待機対象。いずれかを待つ場合、入口で未読の投稿があればイベントも APC も消費しない。全対象を待つ場合はキュー条件がそろうまで [ハンドルの検証](../src/sync.h) だけ行う。休止時は次のタイマーと元の期限の早い方を仲介側に渡し、再呼び出しで期限を延長しない。
- 8 スレッド、各 64 投稿。生入力、タッチ、ホットキー登録、複数の入力キューの結合、入れ子のブロッキング待機は未対応。未公開フラグ 8 の扱いは補助環境での観測に限る。終了後の QS の残り方、フックを含む優先順位や競合は追加試験が必要。

### 全対象待機の時間切れと終了要求

2026-12-27、Win32 デスクトップ。上の公開仕様で規定されない細部を自作の PE で調べた。

- [入力を含む待機でイベントが未通知](../tests/mzfailed) のとき、時間切れで戻った後に PeekMessage で既読にしても、次の同じ種類の待機で 1 回分の通知が残る。直前に [待機が成功した場合](../tests/mzprior) は残らない。待機用の信号と投稿の既読状態を分ける根拠にした。イベントが同時に来た場合は新着、イベント、待機用に残った信号の順で検査する。
- 通常の [スレッド投稿で指定した WM_QUIT](../tests/mzthreadget) は番号指定の影響を受けた。PostQuitMessage は [別の投稿が残っている間](../tests/mzquitfilter) に後回しになり、[単独](../tests/mzquitonly) なら番号で絞っても取り出せた。終了要求が重なったときは最後の終了コードを返す。
- [観測したマスク](../tests/mymask) に基づき、待機側は扱える種類だけを比較する。GetQueueStatus は未知のビットを拒否し、0x4000 では空の結果を許す。Ex の 8 と 16 は空、既読、新着、イベントの観測に限定し、それ以外の効果は未確認。

## ディレクトリ変更通知

2026-12-27、Windows 11 26H2 x64 / ARM64 向け。対象 API は [ReadDirectoryChangesW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw)（2022-09-15）、形式は [FILE_NOTIFY_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-file_notify_information)（2024-02-22）と [WDK のアクション番号](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-file_notify_information)。

- [仲介側](../src/directorywatch.h) は専用ボリュームに成功した操作だけを記録する。監視単位は開いたディレクトリ。複製したハンドルは同じ監視、独立したオープンは別の監視。名前とハンドルの再利用、削除に伴う管理表の移動に備え、オープン記述とオブジェクトの識別番号から現在の基点を引く。ホスト上のパスに変換しない。
- 初回の通知対象とサブツリー指定を保持する。ファイル名、ディレクトリ名、属性、大きさ、時刻の変化に対応する。相対名は終端なし UTF-16LE。名前ごとに 12 バイトのヘッダー、後続レコードがある場合だけ 4 バイト境界を使う。隙間のバイトも初期化する。
- 同じ親内での改名は旧名と新名を対で渡す。[親が変わる場合](../tests/femovechild) は削除と追加、[置換](../tests/fereplace) は既存名の削除が先になる。[フォルダーの移動](../src/dirmove.h) は移動先、自分の配下、作業ディレクトリ、共有、保留、マップ、配下全体の長さを検査してからまとめて更新する。NT のディレクトリ改名や POSIX の置換オプションは未対応。
- 1 セッション 16 監視、各 4096 バイトまで。未発行期間は初回の容量、読み取りが待機中ならその受信領域を使う。収まらない場合は一部を返さず、STATUS_NOTIFY_ENUM_DIR と 0 バイトで再列挙を促す。同期要求では発行スレッドだけを止める。非同期要求はパイプと共通の [保留・取消処理](../src/pipepending.h) と [ゲストへの引き渡し](../src/pipeasync.h) でイベント、APC、完了ポートに対応。最後のハンドルを閉じると STATUS_NOTIFY_CLEANUP、明示的な取消は STATUS_CANCELLED。
- 変更の有無だけを待つ [FindFirstChangeNotificationW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findfirstchangenotificationw) と A 版は、同じ通知元を待機できるハンドルとして開く。[FindNextChangeNotification](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findnextchangenotification) までに起きた追加の変更を保持し、[FindCloseChangeNotification](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findclosechangenotification) で閉じる。詳細は [Microsoft の通知方式の説明](https://learn.microsoft.com/en-us/windows/win32/fileio/obtaining-directory-change-notifications) を参照。
- セキュリティ記述子、ネットワーク共有、再解析ポイント、監視フック、NTFS 固有の遅延書き込みの時点は未対応。非整列バッファーは公開仕様の ERROR_NOACCESS を返す。比較先の Windows では受付後にも完了しない例があり、既知の差として扱う。

### 変更通知を使った共同編集

[共有書庫の 2 プロセス](../tests/shelf/client.c) が、同じ仮想ディレクトリを独立して監視する。Windows 11 向けの [通知の取得手順](https://learn.microsoft.com/en-us/windows/win32/fileio/obtaining-directory-change-notifications) と [再設定](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findnextchangenotification) に沿い、列挙前に監視を開始する。各プロセスは終了イベント、変更、GUI の入力を同じ待機で扱う。通知の受信後も、再設定してから列挙する。表示は件数と一覧を更新し、編集中の名前と本文を保持する。ポーリングや相手に再読込を指示するメッセージは使わない。

この [保存処理](../tests/shelf/actions.h) は両店で同じ [名前付きミューテックス](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createmutexw) を使う。ウィンドウプロシージャを抜けてから待機する。取得後に [ボリュームとファイルの識別番号](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-by_handle_file_information) および元の本文を比較する。初回は一時ファイルを排他作成し、書き込み、フラッシュ、クローズ後に [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw) で公開する。置換を許すのは照合した元文書の更新時だけ。成功後は再読込で内容を点検する。協調しない外部ライター、ファイル識別番号の再利用、異常終了時の一時ファイルの回収、電源断の一貫性は未検証。資料確認 2026-12-27。

`FindFirstChangeNotification` からの復帰に際し、成功時には内部のオープンが変更した最終エラーを呼び出し前の値に戻す。[監視対象自体の削除](../tests/fnremoved) ではディレクトリの実体を最終クローズまで保持しつつ、削除が受け付けられた時点で監視ハンドルを通知状態にする。

### 詳細なディレクトリ通知

2026-12-27、対象は日本語版 Windows 11 26H2。Microsoft の [ReadDirectoryChangesExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesexw)（2022-09-15、Windows 10 1709 以後、NTFS）、[情報クラス](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ne-minwinbase-read_directory_notify_information_class)、[拡張形式](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-file_notify_extended_information)、[完全形式](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-file_notify_full_information)（2024-02-22、Windows 11 22H2 以後）に基づく。

- 同じディレクトリを開き直すまで、初回の形式、選択条件、サブツリー指定を保持。[通知時](../src/directorywatch.h) に名前、時刻、サイズ、属性、ファイルと親の識別子を記録する。未受信の間に削除や同名の再作成があっても識別子を取り違えない。名前はクラス 1 でオフセット 12、2 と 3 で 84。次のレコードは 4 バイト境界に置く。対象の削除が保留になると、進行中の詳細通知は `STATUS_DELETE_PENDING` で完了する。
- クラス 3 では [MS-FSCC の短い名前](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fscc/18e63b13-ba43-4f5f-a5b7-11e871b71f14) と試験に基づき、末尾の名前が ASCII の 8.3 形式を兼ねる場合に DOS ビットを付ける。移動時の `0x80` は補助環境での観測値で、公開仕様に意味の定義を見いだしていない。短縮別名の生成や再解析ポイントの解決は未実装。
- [FILE_STANDARD_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_standard_info) と [NTFS 3 の MFT](https://learn.microsoft.com/en-us/windows/win32/devnotes/master-file-table) を参照。新規ファイルで得た [割り当ての観測値](../tests/fymedium) から、小さいデータの 8 バイト境界とクラスタ単位の切り替えを [共通処理](../src/allocation.h) に置く。実際の内部ストレージはセッション専用のバイト列。実ボリュームの MFT は読み書きせず、圧縮・スパース、属性構成、縮小や改名の履歴、クラスタサイズが異なるボリュームには未対応。

## レジストリの変更通知と複製したイベント

2026-12-27、日本語版 Windows 11 26H2 向けに [RegNotifyChangeKeyValue](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regnotifychangekeyvalue)、[キーのアクセス権](https://learn.microsoft.com/en-us/windows/win32/sysinfo/registry-key-security-and-access-rights)、[RegCloseKey](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regclosekey) を参照。

[仲介プロセス](../src/keywatch.h) はゲストポインターを保持せず、キーのオープンごとに初回の条件と未受信の変化を保持する。`KEY_NOTIFY` のないキーと変更権限のないイベントを拒否する。登録中のイベントを番号から引き直すと、閉じて番号を再利用した場合に通知先が変わる。そのため通知完了までオブジェクトを参照する。同期登録は発行スレッドの待機を解く。非同期登録はスレッド終了で通知され、`REG_NOTIFY_THREAD_AGNOSTIC` の場合だけ登録を残す。

[値の変更](../src/registry.h) は型、長さ、全バイトを比較し、同一の再書き込みでは通知しない。キーの作成と削除は親の名前変更の購読に伝わる。直前の通知と再登録の間の変更は 1 回分を保持する。同期と非同期で合計 1 プロセス 32 件。仮想 HKCU のみが対象で、リモートキー、保安記述子・属性の変更、ユーザープロファイルの切り替えは未対応。

[DuplicateHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-duplicatehandle) と [同期オブジェクトの権限](https://learn.microsoft.com/en-us/windows/win32/sync/synchronization-object-security-and-access-rights) に従い、同一プロセスのイベント、セマフォ、ミューテックスで明示した権限への縮小を扱う。アクセス再審査がないため権限追加は拒否する。`DUPLICATE_CLOSE_SOURCE` は保護された元ハンドルを残し、通常の元ハンドルは複製失敗時も閉じる。不正な仲介メッセージは処理前に拒否する。複製先に新しい番号を発行する方針を維持し、古い番号での操作は拒否する。

## 同じデスクトップで 4 本の PE を動かす

2026-12-27 確認。対象は日本語版 Windows 11 26H2、26300.10253。公開資料の [デスクトップ](https://learn.microsoft.com/en-us/windows/win32/winstation/desktops)、[ウィンドウと重なり順](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-features)、[GetWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindow)、[WindowFromPoint](https://learn.microsoft.com/ja-jp/windows/win32/api/winuser/nf-winuser-windowfrompoint) を参照した。窓の個数と画面の幅は別に管理する。`--session` と `--workspace` は 2～4 プロセス、固定配置の `--desktop` 系は 2 プロセス。子プロセス、サービス、デバイス試験はそれぞれ専用の 2 本構成を維持する。

- 各 PE の Machine、[起動引数](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinew)、PEB、TEB、アドレス空間はプロセスごとに分ける。仲介側は保管した実行ファイルの全バイトと起動ごとの許可済み PE を比較する。同じファイルを複数から開ける。いずれかの利用者が残る間は上書きや削除を拒否する。ロード対象の DLL を追加指定できるのは先頭 2 本まで。
- [Linux の seccomp フィルター](https://docs.kernel.org/userspace-api/seccomp_filter.html) と [seccomp(2)](https://man7.org/linux/man-pages/man2/seccomp.2.html) に沿って仲介側のパイプを増やした。各ワーカーは自分の要求と応答にしか読み書きできない。PE 解釈開始前に他のパイプへのアクセス拒否を検査する。Linux の UID、カーネル、運用者、管理端末を含む隔離はこの検査の対象外。
- [名前付き共有メモリ](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-createfilemappingw) と [複数イベントの全待機](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects) を 4 本で試す。各 PE が別の開始ビットを取り、共有の 32 ビット値を 32 回ずつアトミックに更新する。集計と参加者の確認はゲスト内で行う。終了順にかかわらず、CLI は指定順で最初の非ゼロ値を採用する。命令やロードの失敗は 255 を優先する。
- [合成器](../src/workspace.h) は各窓の作業用と表示用の画像を分け、公開された画素だけを合成する。影だけの重なりは合成順によって 8 ビットの丸めに 1 段階の差が出た。窓本体と相手の影が干渉しない組だけ描画順を位置で決める。ウィンドウ検索、キーボードの移動、クリックの対象は本来の前後関係で判定する。任意個数の親ウィンドウ、混在 ISA の DLL と Windows の対話型ログオンは未実装。
- [仕事の流れ](../tests/kanban/board.h) はミューテックスを取得して最新の一覧と選択 ID を検査し、移動先に空きがあるときだけ変更する。共有 HKCU の値を保存し、他の窓はキーの通知と [メッセージ待機](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex) で更新する。定期的な読み直しは行わない。窓の終了は名前付きイベントで伝える。

## 型付きの値取得とファイル割り当ての履歴

2026-12-27 確認。対象は同じ日本語版 26H2。以下の仕様に記載のない細部は、英語環境で観測した範囲を明記し、日本語版での比較を残す。

[RegGetValueW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluew) の型マスク、文字列終端、失敗時の消去、[環境変数の展開](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-expandenvironmentstringsw) はワーカー内で扱う。サブキーを開けない場合は型と長さを保持し、値照会まで進んだ場合は失敗原因ごとに更新する。環境変数はその PE のものだけを使う。仲介側は相対名を解決してから [WOW64 の共有キーと分離キー](https://learn.microsoft.com/en-us/windows/win32/winprog64/shared-registry-keys) を判定する。HKCU 配下で分離が必要なキーの 32 ビットビューは 50 を返す。WOW64 の実行自体は未実装。

[RegSetValueExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regsetvalueexw) と [NT の値設定](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwsetvaluekey) の差は、[同じ入力を両経路で保存](../tests/gxterm/api.h) して [RegQueryValueExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvalueexw) で計測した。Win32 で長さに含めなかった直後の NUL が補われる条件を調べる際は、ゲストの同一の読み取り可能範囲でだけ 2 バイト先まで検査する。ガードページを消費せず、共有ビューとドライバー領域は先読みしない。NT 経路は指定長を保存する。

[FILE_STANDARD_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_standard_info)、[MFT](https://learn.microsoft.com/en-us/windows/win32/fileio/master-file-table)、[8.3 名の生成](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-rtlgenerate8dot3name)、[SetEndOfFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setendoffile) を参照した。短いデータがファイルレコード内に収まる上限は公開 API の保証値ではない。新規の非圧縮・無名ストリームについて参照ボリュームで測り、[名前の長さと別名の推定サイズ](../src/allocation.h) から判定する。実際の短縮名検索、衝突、圧縮、代替ストリーム、別のクラスタサイズ、日本語 OEM コードページでの再現は未確認。今回の範囲では常駐時は 8 バイト、外部割り当て後は 4096 バイト単位で報告する。内部の 64 KiB 枠は実データ長で課金する。

一度レコード外へ移ったストリームは縮小後と改名後もその状態を保持する。現行の名前と長さから復元できないときだけ、識別子表 `IBFILES` の版を 3 とし、末尾に 4 バイトのビット列を保存する。削除待ちを除いた保存順で割り当て、空、未使用ビット、フォルダー、既に長さで判定できる行への重複指定は拒否する。旧形式と版 1・2 は引き続き読める。旧バイナリは版 3 を読めない。再現試験には専用ボリュームを使う。

## 同じ保存先を使う複数のプロセスと窓の検索

2026-12-27 確認。対象は日本語版 Windows 11 26H2、26300.10253。[DLL の探索順序](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order) にはアプリケーションの場所とロード済みモジュールが関係する。ここでは各プロセスに指定された名前と内容だけを許可する。システム全体の探索規則、SxS、パッケージ依存グラフには未対応。

- `--process-dll N FILE`、`--process-image-dir N NAME` と `--process-args N TEXT` の N は 1～4 の起動順。従来の `--dll`、`--peer-dll` は 1、2 の指定と同じ枠を使う。各 4 DLL まで。別の窓のライブラリは同名・同一 ISA でも解決に使わない。`--dynamic` は許可された DLL があるプロセスだけに有効。
- インストール済みの `--session` と `--workspace[-rows]` では、同じ EXE や DLL を複数のプロセスが同時に参照できる。各プロセスに対して全バイトを個別に照合し、全組が一致した後で実行を開始する。最後の参照が消えるまで置換・書き込み・削除を拒否する。単一プロセス内での重複、固定 2 画面や親子起動で既に使用中のファイルは従来通り拒否する。
- [FindWindowW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-findwindoww) と [FindWindowExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-findwindowexw) のルート検索は、非表示の窓を含めて前から順に行う。[SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos) が変更した順序を使い、クラス・タイトルで絞る前に直前の窓を探す。破棄済みの HWND は拒否する。1 プロセス 1 トップレベル窓、文字の大小の同一視は ASCII の範囲。メッセージ専用窓の検索や任意の窓の直後への挿入には未対応。
- [SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) の要求は拒否され得る。仕分け箱の受信側は失敗時に 13 で終了する。2 個同時に開くと一方が終了する例を [試験](../tests/installed-group) に残した。この制限を緩めず、共存試験は受信 1、保管 3 で行う。

### ファイルの事前確保

2026-12-27 確認。[Win32 の FILE_ALLOCATION_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_allocation_info) と [NT の FILE_ALLOCATION_INFORMATION](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_allocation_information) は容量をバイト単位で指定する。[SetFileInformationByHandle](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfileinformationbyhandle) のクラス 5 と [NtSetInformationFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntsetinformationfile) のクラス 19 を別に呼ぶ。指定が EOF より小さい場合の切り詰めと、EOF より大きい場合に末尾が伸びないことを基準に、[標準情報](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_file_standard_information)、ファイル位置、別ハンドル、最後のクローズ、再オープン、NT の完了情報とエラーを照合する。容量の丸めやファイルを閉じた後の変化は実測してから決める。

#### 実装と照合範囲

`AllocateDisk` は `ResizeDisk` と同様に対象ハンドル、書き込み権限、ディレクトリ、負の指定、マッピング、容量を仲介側で検査する。割り当てを増やしても EOF は伸びず、未書き込みの内容は読めない。ファイルごとの明示的な確保分には `max(論理長, 予約量)` を課金する。別ファイルへの書き込み・コピーと空き容量の照会に同じ計算を使い、失敗した要求でデータやカーソルを変更しない。

Windows x64 の参照記録では、割り当てを小さくする際に記録内のデータは 8 バイト、外に出たデータは 4,096 バイトへ切り上げてから既存の EOF と比較した。指定 1、元の長さ 5,000 なら EOF が 4,096 になる。既存の割り当てを明示的に増やす場合は空ファイルでもクラスタ単位に変わる。余分な確保はほかのハンドルが生きている間は見え、最後のクローズで解放する。保存先に残すのは論理データと従来の非常駐属性だけ。

複数回の書き込みによる追加の確保量は [再書き込み](../tests/ruzero/api.h) の実測から近似した。観測用の予測値は論理データや明示的な予約と分ける。実ボリュームの断片化、ディスクキャッシュ、全書き込み列の再現は未確認。[追加の比較](../tests/rwbase/api.h) でハンドルの交代、間隔を空けた追記、明示的な確保と EOF の再指定を調べる。こうした実測は日本語版の規範値として固定しない。

### 連続書き込みと保存容量

[追加試験](../tests/rwbase/api.h) から、別に開いたハンドルでは書き込みによる拡張回数を引き継がず、複製したハンドルは同じ履歴を使うと判断した。現在の割り当てを超える書き込みに対してだけ、直前のクラスタ数を `2^k` 個単位に丸め上げ、不足クラスタ数の `2^k` 倍を足す。`k` は同じオープンで過去に拡張した回数を 8 で打ち切った値。これは観測範囲内の近似であり NTFS の保証ではない。`SetEndOfFile` では同じ長さの指定でも余分な拡張を解放する。64 KiB の既定値では [間隔を空けた追記](../tests/rwjump) の確保量 96 KiB を再現できず、24 組の比較では 128 KiB を明示する。

`--volume-kib` は起動者が指定する。既定の 64 KiB と 16 ファイルの制限を維持し、128・256・512・1,024 KiB では仲介プロセスだけが追加領域を確保する。状態ファイルは各スロットを容量 + 64 KiB とし、2 個を交互に使う。署名の末尾 1～5 とファイル長の双方を検査する。既定の形式は従来のまま。別容量への移行は未実装。1 回の転送、実行イメージ、共有ビューの上限は各 64 KiB に据え置く。より大きなファイル全体のマッピングはエラーとする。`tests/capacity` は全設定で満杯、別 ISA からの再読込、縮小、複製、再拡張時のゼロ埋め、容量の誤指定と切り詰めを検査する。

### 重なった窓の選択と配置情報

Microsoft Learn の Win32 デスクトップ API（Winuser.h、2026-12-27 参照）にある [WM_ACTIVATE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-activate)、[WM_NCACTIVATE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-ncactivate)、[SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) を参照した。操作中の接続からのみ前後への切替を受け付け、セッション内で表示中、有効かつ描画済みの窓を起動順で選ぶ。別セッションの HWND を指定する経路はない。前の窓に非アクティブ化、新しい窓に前面化を通知し、処理時の仲介側の状態を再確認する。クリックによるアプリへの前面化許可は付与しない。複数入力キュー間の通知時刻や Windows シェルの選択順は未照合。

[GetWindowInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowinfo)、[GetWindowPlacement](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowplacement)、[SetWindowPlacement](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowplacement)、[IsIconic](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-isiconic)、[IsZoomed](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-iszoomed) の一部を実装した。Win64 の 60・44 バイトを個別に検査し、枠なしの自プロセス窓で通常配置を扱う。作業領域と画面の原点は同じ。再入時に入力を書き換えられてもよいようコールバックの前に配置をコピーする。同じセッションの別プロセスの最上位窓についても配置を読み取れる。別所有者による配置変更は仲介側でもエラー 5 にする。[配置と属性 24 組](../tests/wpbase/api.h) と [表示状態と通知順 28 組](../tests/wqbase/api.h) の Windows 側の記録を分ける。

### 最小化と最大化

[ShowWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow)、[CloseWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-closewindow)、[OpenIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-openicon)、[WINDOWPLACEMENT](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-windowplacement) の Win32 デスクトップ API を参照した。表示の有無、通常位置と現在位置、最小化、最大化、復元時の最大化を分けて管理する。仲介側は最小化された窓を合成と入力から外す。通常の座標制限外に置けるのは、最小化を示すフラグと実測した退避位置・寸法が一致した場合だけ。固定区画では状態の変更をエラー 50 にする。

自作の枠なし窓について [WM_GETMINMAXINFO](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-getminmaxinfo)、[WM_WINDOWPOSCHANGED](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-windowposchanged)、[WM_SIZE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-size) の順序と引数を比較する。コールバック後の寸法、HWND の寿命、描画中の DC を再検査する。`ShowWindow` の以前の可視状態を表す BOOL のビット列、`GetWindowInfo` の一部フラグや作成元バージョン、成功時の最終エラーは参照ビルドでの観測に基づく。将来の版での保証はない。表示状態の比較では [Windows 11 25H2](../tests/wqcloselog/observed.txt) と [Server 2025](../tests/wqcloselog/server.txt) の違いを記録し、同じ実装で両 ISA を扱う。

### 仮想画面と描画メモリ

操作用の画面は 1,024 × 384。各プロセスは共有デスクトップ全幅まで拡大できる。各窓の行幅は 32 画素単位で切り上げ、拡張時は下から、縮小時は上から行を移す。描画途中の内容と直前に表示した内容を分離し、新しく露出する部分はクリアする。再描画範囲とクリップは同形の行のビット列を共有し、変更時だけ行を分ける。仲介プロセスの行データは最大 4,096 本。上限超過は診断を出して停止する。1 万回の変更と解放は `tests/dirty.c`、他の窓との境界と表示前の書き込みは `tests/groupdesk.c` で調べる。

画面配信のない実行では `--monitor 幅x高さ` で起動者が 160×96～1,920×1,080 の 1 画面を指定できる。未指定の画面寸法は 320×96。配信用バッファを必要としないので、2 面分の領域を描画用として使う。全プロセスの幅を各 32 画素単位に切り上げ、高さとの積の合計を 3,145,728 画素以下に抑える。起動前と仲介側の両方で上限を検査する。アドレス空間上限は各プロセス 32 MiB のまま。

[MonitorFromPoint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfrompoint)、[MonitorFromRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfromrect)、[MonitorFromWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-monitorfromwindow)、[GetMonitorInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmonitorinfow)、[EnumDisplayMonitors](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaymonitors)、[SystemParametersInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow)、[GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics) の一部を扱う。単一の仮想画面を列挙し、DC なしの矩形クリップとアプリのコールバックを処理する。作業領域は既定で画面全体。ヘッドレスでは `--monitor 1024x768 --work-area 1024x720` のように、右端と下端を予約できる。画面外、160×96 未満、重複指定を起動前に拒否する。タスクバー本体、左端や上端の予約、実行中の設定変更は未対応。以上は Microsoft Learn の Win32 Winuser.h、2026-12-27 参照。

[同期オブジェクトの名前](https://learn.microsoft.com/en-us/windows/win32/sync/object-names) と [カーネルオブジェクトの名前空間](https://learn.microsoft.com/en-us/windows/win32/termserv/kernel-object-namespaces)（同日参照）に従い、イベント等のセッション内の名前はパスから分離した。全角数字を半角と区別し、正しい UTF-16 ペアを認める。制御文字、区切り記号、壊れたペアを拒否する。ホストや他セッションの名前空間には接続しない。

### 遠隔操作と窓の所有者

[WM_SYSCOMMAND](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-syscommand) に従い、下位 4 ビットを除いた値で最小化、最大化、復元と閉じる操作を判別する。閲覧側が指定できるのは `E0 03 00 00`、`E0 04 00 00`、`E0 05 00 00` の 3 操作と既存の前後移動だけ。HWND は仲介側で決める。対象が変わった場合は破棄する。アプリのウィンドウプロシージャを呼び、そのアプリが DefWindowProcW を使ったときに標準の状態変更を行う。ボタン操作をマウス押下の許可として使うことはできない。

[GetActiveWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getactivewindow) は呼び出しスレッドのキュー、[GetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getforegroundwindow) はデスクトップを参照する。[SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) にはフォアグラウンドの取得制限がある。ヘッドレスの `--no-foreground` は仲介側がどのプロセスにもその権利を付与しない条件。自分の窓をアクティブにしてフォーカスを置くことはできる。Windows 11 ARM64 の補助環境ではアクティブな自窓と最前面の窓が一致しなかったため、比較条件を明示した。参照環境で他の窓の名前や内容は記録しない。この差を OS の版や CPU に由来すると断定できない。

[GetWindowPlacement](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowplacement) と [SetWindowPlacement](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowplacement) で、最小化・最大化中に通常の位置を更新できる。最小化時の窓全体は 160×28、クライアント領域は 0×0 という観測を反映した。通常の矩形、最小・最大位置、復元フラグなど計 28 バイトを自分の窓だけに設定できる。別プロセスの詳細照会では仲介側で対象を検索し、クラスとアクティブ状態を加えた枠スタイル 8 バイトを含む固定長 44 バイトを返す。HWND の再利用や所有権の移転には使えない。`WPF_ASYNCWINDOWPLACEMENT`、別所有者への位置変更には未対応。

[GetDpiForSystem](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdpiforsystem) と [GetDpiForWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdpiforwindow) は DPI 非対応アプリの 96 DPI を対象とし、後者は窓の寿命も照会する。[GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics) は画面の全幅と作業領域の幅を区別する。最大トラック寸法は通常の枠とパディングを含む。DPI と枠の数値には環境差があり、[GetSystemMetricsForDpi](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetricsfordpi) と [AdjustWindowRectExForDpi](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-adjustwindowrectexfordpi) の引数別の値を追加の試験 PE で観測する。以上は Microsoft Learn の Win32 Winuser.h、2026-12-27 参照。実測の版は[結果](results.md#窓の操作と表示条件)に記載した。

### タイトルバーとアプリの描画範囲

2026-12-27 に参照した Microsoft Learn の Win32 / Winuser.h に基づく。標準の最上位窓を [CreateWindowExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowexw) で作成し、[WM_NCCALCSIZE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-nccalcsize) に渡す外形と、[GetClientRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclientrect) が返す描画領域を分離した。物理座標とアプリ座標が一致する 96 DPI の仮想画面が対象。通常のサイズ変更枠で幅 472、高さ 346 の窓の場合、左右 8、上 31、下 8 を除いた 456×307 がクライアント領域になる。最上位の矩形は画面座標で、子の矩形は親のクライアント左上を基準とする。[GetWindowRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowrect) と [ClientToScreen](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-clienttoscreen) を併用して両方を検査する。

- [仲介プロセス](../src/desk.h) は窓の公開時にスタイルと拡張スタイルを検査し、配置のたびに内側の寸法を再計算する。クラス情報の末尾は 12 バイト、詳細照会は 44 バイト。ゲストが座標、長さ、所有者を偽装しても別の窓の領域を書き換えられないよう、所有者ごとの画面と上限を維持した。重ね合わせ時に [タイトルとボタン](../src/titlebar.h) を描く。独自の図形と既存 IB16 のみを使う。
- [WM_NCHITTEST](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-nchittest) と [WM_NCLBUTTONDOWN](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-nclbuttondown) は符号付きの画面座標を使用する。キャプチャ後のクライアント座標は、動いた窓の新しい原点で画面に戻す。アプリが [WM_SYSCOMMAND](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-syscommand) を処理して操作を止められる。タイトルバーのボタンは同じボタン上で離すと確定する。
- [WM_GETMINMAXINFO](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-getminmaxinfo) の追跡制約は仮想画面用の面積上限内に収める。[WM_ENTERSIZEMOVE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-entersizemove)、[WM_MOVING](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-moving)、[WM_SIZING](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-sizing)、[WM_EXITSIZEMOVE](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-exitsizemove) を順に仲介する。ゲストが書き換えた RECT は復帰後に HWND、キャプチャ、描画寸法を再検査する。切断時は移動前の矩形に戻す。ゲストのキューで処理するため、Windows が同期的に入るモーダルループとの再入順序は未照合。
- [AdjustWindowRectExForDpi](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-adjustwindowrectexfordpi) はスタイルごとに枠、タイトル、メニューを別々に丸める。[GetSystemMetricsForDpi](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetricsfordpi) のカーソル、メニューのチェック、最小幅の内部寸法はテーマや資源の選択に依存する。確認した値の範囲を [metrics.h](../src/metrics.h) に分離した。未知の組み合わせは診断する。
- タイトルバーの絵、ヒット領域、影は独自の表示規則。DWM 合成、複数モニター、任意 DPI のテーマ切替、ユーザー定義の非クライアント領域、全スタイル・全メッセージの一致は未確認。左右固定の表示は従来の枠なし窓に限定する。

### ARM64 のビット単位のベクトル選択

[窓の座標試験](../tests/nchitmain) の ARM64 版は 0x14000114c で `0x2e631c41`（BSL）を実行した。修正前の停止を [CPU 単体試験](../tests/packed.c) で再現し、BSL、BIT、BIF、ORN の 64 / 128 ビットを実装した。読み出し元と書き込み先が同一の場合もあるため、書き込み前の値を使う。上位半分のクリア、NZCV と FPSR の保持、別名の組み合わせを含む 12,288 通りをビットごとの独立した計算と比較する。[Arm DDI 0602](https://developer.arm.com/documentation/ddi0602/latest/) とその命令記述の閲覧用ミラー [BSL](https://www.scs.stanford.edu/~zyedidia/arm64/bsl_advsimd.html)・[BIT](https://www.scs.stanford.edu/~zyedidia/arm64/bit_advsimd.html)・[BIF](https://www.scs.stanford.edu/~zyedidia/arm64/bif_advsimd.html)・[ORN](https://www.scs.stanford.edu/~zyedidia/arm64/orn_advsimd.html)（2026-03_rel、2026-12-27 参照）を確認した。

### 続けて最小化する場合の待機

前面切替と窓操作は、先行する WM_ACTIVATE を受けた窓がゲスト側で描画してから次の入力取得に戻るまで時間が掛かる。4 件を同時に受けた試験では、旧来の 100 ms が先に切れて同じ窓へ重複配送された。各コマンドは対象のキューで消費後、次の入力取得で待機を解除する。ビューアーの切替と窓操作に限って上限を 2 秒にし、停止したアプリがデスクトップを無期限に塞がないようにした。待機中も他のプロセス、描画、IPC は処理する。マウス押下が前面変更を許す期限は引き続き 100 ms で、ビューアーのコマンドはこの権限を発生させない。

参照用 Windows 11 ARM64 の [077553cb](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52172515505/job/161330724649) が 55 分で打ち切られたため、ARM64 の [ジョブの制限時間](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax#jobsjob_idtimeout-minutes) を 90 分に設定した。x64 は 55 分。PE ごとのタイムアウト、ファイアウォールの有効性確認、開いたファイルの再照合は維持する。

### タイトルのメニューと入力の取り消し

2026-12-27 に Microsoft Learn の Win32 デスクトップ版を確認した。[GetSystemMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmenu) で自プロセスの最上位窓に項目を複製し、戻したときと破棄時に従来の HMENU を失効させる。[GetMenuItemID](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenuitemid)、[GetMenuState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenustate)、[GetMenuItemInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenuiteminfow) はコマンドと位置を区別する。Win64 の [MENUITEMINFOW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-menuiteminfow) は 72 バイトと 80 バイトのレイアウトを個別に検査する。定義済みの HBMMENU_POPUP 値は数値として扱う。

- [EnableMenuItem](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enablemenuitem)、[DeleteMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-deletemenu)、[RemoveMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-removemenu) と [SetMenuDefaultItem](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setmenudefaultitem) は所有側の項目を更新する。[DrawMenuBar](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawmenubar) で閉じるボタンの表示も反映する。存在しない項目への戻り値と最終エラーは個別に [自作 PE](../tests/sybase/api.h) で比較する。
- タイトルの右クリックから [WM_CONTEXTMENU](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-contextmenu)、左端やキーボードから [WM_SYSCOMMAND](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-syscommand) を窓手続きに渡す。[追跡中](../src/menuevent.h) は [WM_INITMENUPOPUP](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-initmenupopup)、[WM_MENUSELECT](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-menuselect)、[WM_UNINITMENUPOPUP](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-uninitmenupopup) 等の呼び出し後にも、窓とメニューの寿命を再検査する。既存の単一 UI スレッドの入力待ちで処理する。同期モーダルループ、再入時の全順序、標準メニューの文言の一致は未検証。
- [仲介](../src/desk.h) は要求元の窓が最前面で、キーボードとマウスの入力先を所有する場合だけ、同じ作業領域内に [項目](../src/menuview.h) を表示する。7 個の標準項目の有無、無効状態と選択番号を検査し、座標を画面内に制限する。ゲストのアドレスを仲介側で参照しない。ボタンを放した後もメニューは残り得るため、切断時には押下の解除と別に追跡の取り消しを届ける。

### アプリによるサイズ制約とメトリックの丸め

- [WM_WINDOWPOSCHANGING](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-windowposchanging) の既定処理と作成時に、同じ [MINMAXINFO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-minmaxinfo) を使用する。Microsoft Learn の Win32 版を 2026-12-27 に確認。通常窓は作成時の WM_NCCREATE より前にサイズ制約を問い合わせる。最初の WM_SIZE と WM_MOVE を送る時期はポップアップと区別する。最小高と外枠の高さが同じ窓には、描画可能な行がない。データの幅と座標を検査し、0 行の領域を許容する。
- 最大化寸法のコールバックにはモニター全体に外枠を足した値を渡し、戻り値とスタイルから作業領域への調整を判定する。[比較用の窓](../tests/ncbase/api.h) の位置、サイズ、通知列、タイトルと枠の当たり判定を別々に検査する。描画ボタンの間はキャプションとして扱う。ツール窓、固定枠、最大化中では同じ相対座標でも返る値が異なる。装飾の全座標の一致は未確認。
- [48～387 DPI の連続試験](../tests/dmbase/api.h) で [小さいアイコン](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics) は通常アイコンを整数化してから幅と高さを半分にすることを確認。カーソルは 32、48、64、96、128 画素を使い分ける。最小幅は左右の枠にタイトル寸法と文字送りを足して算出する。補助参照機の文字送りとチェック記号の高さは、9 ポイント相当の整数画素高で共有できた。6～48 画素の寸法のみを [metrics.h](../src/metrics.h) に保持し、文字の形やフォント本体を含めない。テーマや表示言語を変えた場合の寸法は未検証。

### アプリのメニューとコマンドの配信

2026-12-27 確認。Microsoft Learn の Win32 デスクトップ版、Winuser.h の Win64 配置を対象とする。画面上の座標や最終エラーの個別の観測値は [実測記録](results.md) と区別する。

- [CreateMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createmenu) と [CreatePopupMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createpopupmenu) は同じプロセス内に別々のオブジェクトを割り当てる。各 HMENU にプロセス番号と再利用しない世代を持たせる。[一項目の変更](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setmenuiteminfow) は一旦別の領域で検証する。親が複数ある構成と循環を拒否する。[DestroyMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroymenu) の公開ハンドルの無効化と、親の所有が終わった後の子の回収を分けた。
- [SetMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setmenu) と [DrawMenuBar](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawmenubar) で表示を更新する。仲介側は窓の所有者、フォーカス、マウスのキャプチャ、文字数、選択位置、区切り線と描画範囲を検査する。受け取るのは表示用の文字列とフラグだけで、ゲストのポインターは参照しない。窓枠とメニューを引いた範囲にクライアント描画を制限する。[GetMenuItemRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenuitemrect)、[MenuItemFromPoint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-menuitemfrompoint)、[GetMenuBarInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenubarinfo) はその表示寸法を使い、[MENUBARINFO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-menubarinfo) は両 ISA で 48 バイト。
- キーボードとマウスを [同じメニュー処理](../src/barevent.h) に渡す。選択を終えた後に対象を再検査して、通常は [WM_COMMAND](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-command)、[MNS_NOTIFYBYPOS](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-menuinfo) 指定時は [WM_MENUCOMMAND](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-menucommand) に位置と HMENU を渡す。[交換カード](../tests/indexcards/actions.h) は編集だけ位置指定を使い、終了通知より前のコマンド配信をエラーにする。
- 客先のフォントや Windows のテーマ資源は使わない。アプリ側の上限は 16 メニュー、各 32 項目、各 96 UTF-16 単位。仲介側の一段の表示は 16 項目、各 48 単位まで。独自フォントの字幅、折り返し、オーナー描画、ビットマップ、単独のポップアップ用 HWND、DWM 差分が残る。タイトルのヒット領域は 96 DPI の自作窓で行・列を走査して比較し、アイコン、ボタン間の隙間、固定枠、サイズ変更枠を区別する。`WS_EX_CLIENTEDGE` は最大化位置の計算に含めない。アプリがサイズを変更した場合、配置確定前に描画限界を再検査する。

### メニューとキー割り当ての PE リソース

2026-12-27 確認。Microsoft Learn Win32 の [LoadMenuW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-loadmenuw)、[LoadMenuIndirectW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-loadmenuindirectw)、[WNDCLASSEXW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-wndclassexw) を参照した。クラスの名前付きメニューは 63 UTF-16 単位までを登録時に複製して読み取り専用のゲストページに置く。明示した HMENU がある場合はそちらを使う。

- [標準ヘッダー](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-menuitemtemplateheader) と [標準項目](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-menuitemtemplate) は版 0、[拡張ヘッダー](https://learn.microsoft.com/en-us/windows/win32/menurc/menuex-template-header) と [拡張項目](https://learn.microsoft.com/en-us/windows/win32/menurc/menuex-template-item) は版 1。後者は 4 バイト境界と親子の [ヘルプ ID](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenucontexthelpid) を保持する。[デコーダー](../src/menutemplate.h) は RT_MENU の長さを超えて読まない。長さを指定しない間接形式は読み取り可能なゲスト領域で最大 256 KiB、項目を読むたびに検査する。途中で失敗した場合はすでに確保した木を再帰的に解放する。
- [RT_ACCELERATOR の 8 バイト形式](https://learn.microsoft.com/en-us/windows/win32/menurc/acceltableentry) と [ACCEL の 6 バイト形式](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-accel) を分けた。[LoadAcceleratorsW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-loadacceleratorsw) で同一リソースを再び開いた場合の寿命と、[直接作成](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createacceleratortablew)、[複写](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-copyacceleratortablew)、[破棄](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroyacceleratortable) を別の試験にした。1 プロセスに 16 表、各 128 行。ANSI の文字キーは日本語プロファイルの CP932 で変換する。
- [TranslateAcceleratorW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-translateacceleratorw) は呼び出し元のキー状態と MSG を使う。該当メニューがあるときは初期化のコールバック後にもう一度有効性を調べる。通常のコマンドには上位ワード 1 を付けて同期的に通知する。メニュー操作中のアクセラレーター、複数スレッドの窓、IME と英数字以外の組み合わせは未検証。

### ARM64 のレーン単位の構造転送

[メニュー座標の自作 PE](../tests/mbbase) の ARM64 版が RVA 0x1390 の `0d0091a0` で止まった。[Arm DDI0602 A64](https://developer.arm.com/documentation/ddi0602/latest/) と [Arm Neon Intrinsics Reference 2026Q1](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の `vst1q_lane_u32`、`vld2q_lane_u16`、`vld4q_dup_u64` を 2026-12-27 に確認し、自作したアセンブリを LLVM 18.1.3 の llvm-mc で照合。LD1～4、ST1～4 の単一構造形式はレーン以外の値を残し、LD1R～4R は各値を指定のベクトル幅に複製する。転送に失敗したときはベースレジスターを更新しない。[最小再現](../tests/packed.c) は非整列、レジスター番号 31 から 0 への折り返し、境界を越えるアクセスと予約符号も含む。

### 階層メニューと独立したポップアップ

2026-12-27 に確認した Microsoft Learn Win32 の [TrackPopupMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-trackpopupmenu)、[TrackPopupMenuEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-trackpopupmenuex)、[EndMenu](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-endmenu) を基にした。試験対象は Windows 11 日本語版。比較した版は [試験記録](results.md) に分けて示す。

- [表示する項目の列](../src/menulabels.h) を開いている階層ごとにまとめ、最大 8 段、全体で 4096 バイトに制限する。親が選択中の有効なサブメニューか、選択番号、文字数、タブ位置、末尾までを仲介側でも確認する。破損時は前の画面を保つ。描画位置と大きさは仲介側で再計算する。右端で必要なときは展開の向きを変える。
- [入力処理](../src/trackpopup.h) は自分のウィンドウを所有するスレッドで実行する。座標は符号付き。TPM_RETURNCMD は選んだ項目の番号を返す。通常の選択では WM_COMMAND、MNS_NOTIFYBYPOS を使う項目では WM_MENUCOMMAND をキューに入れる。終了通知を受けたアプリが階層を変更できるため、送信前に親子関係、項目と HWND を再検査する。
- [WM_ENTERMENULOOP](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-entermenuloop)、[WM_INITMENUPOPUP](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-initmenupopup)、[WM_MENUSELECT](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-menuselect)、[WM_UNINITMENUPOPUP](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-uninitmenupopup)、[WM_EXITMENULOOP](https://learn.microsoft.com/en-us/windows/win32/menurc/wm-exitmenuloop) の順と引数は別に観測する。通常のキューと同じ仲介経路で操作量の上限、他の窓からの送信、前面切替、クリップボード通知を処理する。WM_QUIT と無関係な投稿を消費しない。画面のない試験はアプリ自身が投稿した入力とコールバックの範囲だけを進める。
- 2 つの英語版 Windows で [通知を観測](../tests/tkbase/api.h) した。初期化中の EndMenu は初期化通知を終えてから閉じ、WM_UNINITMENUPOPUP の後で選択解除の WM_MENUSELECT を送る。TPM_NONOTIFY でも選択通知が届く。投稿した英字の仮想キーは文字に変換してキューの末尾に置くため、先に投稿済みの Escape で閉じた場合は選択されない。
- [GetMenuItemRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenuitemrect)、[GetMenuBarInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmenubarinfo)、[MenuItemFromPoint](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-menuitemfrompoint) はウィンドウと項目の境界を別に持つ。96 DPI の観測でメニューの最終 1 行は区切り線。表示中の項目の高さとメニュー全体の領域を分ける。
- 現在の対話待ちは単一スレッドの前面窓に限る。再帰的な追跡、除外矩形、複数モニター、OS のテーマによる寸法、未表示のポップアップの全境界は未対応。既に選択中の別のアプリの入力や任意の HWND の操作は許可しない。

### キーボードによるダイアログ操作

Microsoft Learn Win32 の [IsDialogMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-isdialogmessagew)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-isdialogmessagea)、[WM_GETDLGCODE](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-getdlgcode)、[DM_GETDEFID](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dm-getdefid)、[キーボードインターフェイス](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dlgbox-programming-considerations) を 2026-12-27 に確認した。対象は Win64 の 48 バイトの MSG と Unicode 窓。独自のクラスを使う窓にも適用できる。

- [処理](../src/dlgkeys.h) は呼び出したスレッドが所有する親またはその子かを確認する。WM_GETDLGCODE に実際の MSG を渡し、入力を必要とするコントロールには通常の文字変換と配送を行う。処理済みなら呼び出し元に返して再配送を防ぐ。
- [タブ順](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getnextdlgtabitem)、[グループ順](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getnextdlggroupitem) は既存の子窓の並びを使う。自動選択のラジオボタンには [BM_CLICK](https://learn.microsoft.com/en-us/windows/win32/controls/bm-click)、選択できる編集欄には [EM_SETSEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-setsel) を使う。子が窓を破棄する場合を考慮し、コールバックのたびに対象を確認する。
- 文字メッセージの A 版は既存の CP932 変換を通す。元の MSG を壊さないよう、自スレッドのゲストスタックに一時的な写しを置く。キーボード配列全般、多段のコンテナ、同じアクセスキーが複数ある場合の巡回には追加の検証が要る。

### ダイアログの生成と寿命

2026-12-27 に Microsoft Learn Win32 の [DLGTEMPLATE](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-dlgtemplate)、[DLGITEMTEMPLATE](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-dlgitemtemplate)、[DLGTEMPLATEEX](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dlgtemplateex)、[DLGITEMTEMPLATEEX](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dlgitemtemplateex) を確認した。Win64 の x64、ARM64 でテンプレート内の座標は符号付き 16 ビットで、項目 ID は標準形式で 16 ビット、拡張形式で 32 ビットになる。

- [名前か数値による作成](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createdialogparamw) は自プロセスで読み込み済みの PE の RT_DIALOG を検索する。[メモリからの作成](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createdialogindirectparamw) はゲストが読み取れるアドレス範囲に限る。[共通の読み取り処理](../src/uiwords.h) がリトルエンディアンの値を取り出し、[解析](../src/dlgtemplate.h) は最大 64 KiB、子 32 個、各文字列は終端込み 64 符号単位に制限する。4 バイト境界、入力の切断、未知のクラス、配列数やアドレスの桁あふれを [単体試験](../tests/classunit.c) で調べる。
- [システムクラス](https://learn.microsoft.com/en-us/windows/win32/winmsg/about-window-classes) `#32770` に [ダイアログプロシージャ](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nc-winuser-dlgproc) を結び、コントロールを作成してから [WM_INITDIALOG](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-initdialog) を送る。最初の有効なタブ項目と初期化引数を渡す。[DWLP_MSGRESULT、DWLP_DLGPROC、DWLP_USER](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowlongptrw) は 64 ビットで保持する。プロシージャのアドレスを部分的に書き換える操作は拒否する。
- [既定処理](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-defdlgprocw) は [既定ボタン変更](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dm-setdefid) と [項目移動](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-nextdlgctl) を扱う。[単位](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdialogbaseunits) と [矩形変換](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapdialogrect) は現行の描画環境で半角 8 × 高さ 16 の論理ピクセルを使う。日本語版 Windows のシステムフォント寸法は未検証。
- [DialogBoxParamW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dialogboxparamw) と [DialogBoxIndirectParamW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dialogboxindirectparamw) は同じ生成処理の後に [メッセージループ](../src/dlgassets.h) を持つ。入力待ちでは通常の窓と同じ仲介経路を使う。[EndDialog](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enddialog) は終了要求と INT_PTR の値を記録し、現在のコールバックから戻ってから窓を破棄する。WM_QUIT は外側のループに残す。
- 当面は 1 プロセスの最上位窓 1 個と既定クラスの子に限定する。所有者を持つ別窓、内側に開くモーダル窓、独自クラスとフォント、スクロールバー、ヘルプ ID、メニューや追加データを含むダイアログには未対応。入力待ちでは別スレッドの実行を妨げる組み合わせをエラーにする。

### 一時ファイルの寿命と起動時の記述子

2026-12-27 に Linux man-pages の [proc_pid_fd(5)](https://man7.org/linux/man-pages/man5/proc_pid_fd.5.html)、[F_GETFL(2)](https://man7.org/linux/man-pages/man2/F_GETFL.2const.html)、[pread(2)](https://man7.org/linux/man-pages/man2/pread.2.html)、[unlink(2)](https://man7.org/linux/man-pages/man2/unlink.2.html)、[close_range(2)](https://man7.org/linux/man-pages/man2/close_range.2.html) を確認。ローカルの v9fs では、開いたファイルを削除すると `/proc/self/fd/19` の再オープンが ENOENT となり、同名の別ファイルを作るとそちらを読んだ。読み取り専用の ConfigMap からファイルを固定する目的に合わない。

[起動処理](../src/main.c) はこの形式の引数を、3 以上の正規の十進番号かつ読み取り専用で O_PATH ではない継承済みの入力に限定する。通常ファイルの種別とサイズを確認し、先頭から pread で読む。ゲスト実行前に全ての追加記述子を破棄する処理、ワーカーと仲介の syscall 許可リストは変えていない。同じ inode の内容を外部から書き換えられる状態での不変性は保証しない。試験器は引き続き読み取り専用の入力を前提にする。

[隔離試験](../tests/isolation) は両 ISA で同じ記述子を 2 回使い、パスの置換、起動側のオフセット、書き込み可能な記述子、標準入出力や桁あふれの拒否を調べる。削除に先立ち試験用の記述子を閉じる。作業用ディレクトリは [リポジトリ内に限定](../tools/workspace-env) する。

### モーダルループ内のタイマー

2026-12-27 に Microsoft Learn Win32 の [SetTimer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-settimer)、[WM_TIMER](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-timer) を確認。単一ゲストスレッドがメニューやダイアログの関数内で待つ場合、通常のスケジューラーへ戻るとその呼び出しの途中の状態を失う。このため [モーダル待機](../src/modalwait.h) では入力と最も早いタイマーの絶対期限を一つの既存の WaitBatch 要求で待つ。ゲストのアドレスは渡さない。通知で起きたときは再度キューと取消状態を確認する。タイマーによるコールバックのアドレスは実行時にもゲストの実行権限を検査する。

[17 組の自作 PE](../tests/dtbase/api.h) は窓とスレッド、繰り返し、同じ番号の再設定、コールバック、メッセージによる通知、先行する投稿、EndMenu、EndDialog を分けて検査する。`tools/modal-usage` は起動と終了を含む 250 ms 待機を、経過時間、最大 RSS と CPU 時間に分けて出力する。操作中や切断後のセッション全体の値とは別に記録する。

### フォーカスとメッセージボックス

Microsoft Learn Win32 デスクトップ API を 2026-12-27 に確認。一次資料に書かれていない通知の順番や丸めは、版を識別した自作 PE の観測結果として扱う。

- [WM_NEXTDLGCTL](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-nextdlgctl)、[DM_GETDEFID](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dm-getdefid)、[BM_CLICK](https://learn.microsoft.com/en-us/windows/win32/controls/bm-click) を基に、移動先の選択、フォーカス移動、既定ボタンの表示変更、コマンド通知を分けた。サブクラスが子を破棄することがあるので、通知後は元の HWND から引き直す。アクセスキーは同じグループと全体を巡り、重複時の即時実行を避ける。現状の大文字小文字変換は ASCII のみ。
- [WM_INITDIALOG](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-initdialog) の初期項目、[DS_3DLOOK](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dialog-box-styles)、[MapDialogRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapdialogrect) の負の座標を比較。後者は資料の MulDiv 相当の表記と異なり、現在の補助環境で 8×16 の単位に対して (−3,−7) が (−5,−13) となった。テンプレート配置とは計算を分けた。フォントや DPI の異なる条件では要再検証。
- [MessageBoxW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxw)、[MessageBoxA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxa)、[MessageBoxExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxexw)、[MessageBoxIndirectW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxindirectw)、[MSGBOXPARAMSW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-msgboxparamsw) を参照。[実装](../src/msgbox.h) は対象ボタンの HWND を生成し、実際の通知で完了する。A 版の入力は CP932。ボタンの言語は既定で日本語、明示指定で日本語と英語に対応。表示用に `--font fonts/IB16.ibf` を指定する。
- 本文は最大 511 UTF-16 単位、タイトルは 63 単位まで。本文を改行と字幅で複数の STATIC に分けるため、長文の子構成、読み上げ、見た目は未一致。連続表示や所有者付き、ユーザー定義アイコン、ヘルプ、前面固定、システム全体のモーダル操作等は未検証または非対応。サポート範囲を超えた呼び出しを保留扱いで成功させない。

### 本文とアクセスキー

2026-12-27、Microsoft Learn Win32 の [SS_NOPREFIX](https://learn.microsoft.com/en-us/windows/win32/controls/static-control-styles)、[ボタン](https://learn.microsoft.com/en-us/windows/win32/controls/about-buttons)、[DrawTextW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtextw) の接頭文字規則を参照。ラベルの元の UTF-16 を保持し、描画時にだけ単独の `&` を除き、`&&` を 1 文字にする。メッセージボックスの本文は SS_NOPREFIX とし、省略もアクセスキーとしての解釈もしない。キーボード操作時の下線の表示切替は残る。

### ANSI 呼出元と Unicode ウィンドウ

2026-12-27 に Microsoft Learn Win32 の [GetWindowTextA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowtexta)、[GetWindowTextLengthA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowtextlengtha)、[SetWindowTextA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowtexta)、[GetDlgItemTextA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdlgitemtexta)、[SetDlgItemTextA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setdlgitemtexta)、[SendMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendmessagea)、[SendDlgItemMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-senddlgitemmessagea) と [RealGetWindowClassA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-realgetwindowclassa) を確認。

- [実装](../src/windowansi.h) は同一スレッドの Unicode 窓に限る。文字列をゲストスタック上の一時領域に変換し、アプリのサブクラス手続きにも UTF-16 で渡す。ゲストへホストのアドレスを渡さない。独自のコールバックが実際に受けた通知、引数、返値、最終エラーも PE 内で観測する。
- 日本語 ACP 932 の取得長は終端を含まないバイト数。容量不足時は完全な文字だけを書き、終端後の領域を残す。長さの問い合わせは DBCS 分の余裕を含められるが、[補助環境の実測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52151071026) で WM_GETTEXTLENGTH に続く WM_GETTEXT が両 OS で観測された。対象の Unicode 手続きに必要な領域を渡し、2 回目の通知で得た文字列を CP932 に変換して数える。日本語環境の厳密な値は別に照合する。
- 変換表は既存の部分集合。ANSI クラス登録、別スレッドの呼出し、任意のシステムメッセージ、4096 を超えるバッファは未対応。記録を取る段階と一致を検査する段階を分ける。

### 文字の配置と画面差分

2026-12-27 に Microsoft Learn の Win32 API [DrawTextW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtextw)、[DrawTextA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtexta)、[DrawTextExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtextexw)、[DrawTextExA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtextexa)、[DRAWTEXTPARAMS](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-drawtextparams)、[GetTextExtentPoint32A](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentpoint32a)、[TextOutA](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-textouta)、[GetTextMetricsW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextmetricsw)、[TEXTMETRICW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-textmetricw) を確認。

- [GDI の入力処理](../src/gditext.h) は CP932 のバイト数と UTF-16 の単位数を区別する。明示長の末尾が先行バイトの場合は次の領域を読まず、変換エラーにする。寸法は独自の IBF1 フォントを使う。[行分割・配置](../src/drawtext.h) は 256 UTF-16 単位、水平書き、固定の行高に限定。計測、単一行、複数行、左右寄せ、中央、単語境界での折返し、タブ、アクセスキーと余白を扱う。省略記号、双方向の文字組み、フォント切替、禁則処理、正確なテーマ描画は未実装。
- 画面用 DC と DIB で同じ字形を使う。描画の境界が字形を横切る時だけ、相対座標 4 個を含む私用命令にする。[仲介側](../src/drawlist.h) でサイズと各辺を検査し、従来の所有者と描画領域をさらに制限する。外部からの単独要求にこの命令番号は使えない。`DT_NOCLIP` でも画面側の制限は解除しない。
- 作業一覧のインストール版で、1 MiB の保存領域、4 プロセス、全画面の行差分を組み合わせると 32 MiB の仮想アドレス上限で予約に失敗した。上限を保ち、[画面合成](../src/workspace.h) の確定画素を送信用にも使う。以前の 1,181,200 バイトの予約を変更行 384 × 4 バイトと最大 24,624 バイトの送信領域に変更。1 フレームを 1 人の書き手で同期送信し、受信側は全行を検査してから反映する。2 画面固定の別形式は従来どおり。
- Windows の比較では手動の単体起動も [作業ディレクトリ設定](../tests/workspace.ps1) を使う。子プロセス用の TEMP、TMP、TMPDIR を作業ツリー内に向け、ジャンクション等を拒否し、終了時に環境を戻す。

### ANSI クラスとウィンドウの作成

2026-12-27 に Microsoft Learn の Win32 デスクトップ版 [クラス登録](https://learn.microsoft.com/en-us/windows/win32/intl/registering-window-classes)、[RegisterClassExA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassexa)、[GetClassInfoA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassinfoa)、[CreateWindowExA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowexa)、[CREATESTRUCTA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-createstructa)、[自動変換](https://learn.microsoft.com/en-us/windows/win32/intl/automatic-message-translation)、[IsWindowUnicode](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-iswindowunicode) を確認。対象は日本語版 Windows 11、64 ビットの通常 PE。

- [クラスの橋渡し](../src/classansi.h) では、登録時の A/W と作成時の A/W を別に扱う。名前とタイトルの照合は内部で UTF-16 に統一し、作成通知では登録された側の形式でゲストスタックに構造体を作る。整数アトムや作成者の引数は文字列として読まない。スタックを戻すまでにコールバックを終える。
- [窓の公開](../src/desk.h) では無効状態と文字種に各 1 ビットを割り当てる。仲介側が予約ビットを検査し、他のプロセスから文字種を照会できる。ゲストのアドレスは転送しない。[仲介の単体試験](../tests/mailbox.c) で異常なフラグ、別所有者からの照会、通知の順序を確認する。
- [サブクラス化と自動変換](https://learn.microsoft.com/en-us/windows/win32/intl/subclassing-and-automatic-message-translation) では、文字種が異なると [CallWindowProc](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-callwindowproca) 専用の値が必要になる。現在は同じ文字種での呼び出しを先に試験。文字種をまたぐプロシージャ交換、文字列メニュー名、標準コントロールへの適用は別の課題。

### A/W の異なる手続きの差し替え

2026-12-27 に Win32 デスクトップの [GetWindowLongPtrW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowlongptrw)、[SetWindowLongPtrA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowlongptra)、[GetClassLongPtrA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclasslongptra)、[CallWindowProcW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-callwindowprocw) を確認。

- 文字種の異なる関数の戻り値は [プロセス内の表](../src/windowproc.h) で解釈する。値はホストアドレスを含まない。再照会時は同じ値を返し、未知の番号、表の枯渇、コントロール種別の違いはエラーにする。最大 128 件。関数復元時にはゲストの実行権を再確認する。
- [呼び出し](../src/classansi.h) は保存済みの宛先を引数で渡す。転送中の再入で現在の処理関数を失わない。個々の窓への変更だけを仲介側の窓情報に反映する。クラスの変更は以後の窓の初期値に反映する。
- 補助 Windows Server 2025 の観測では、ANSI 窓への Unicode 長さ照会で WM_GETTEXTLENGTH の後にバイト数 + 1 を指定した WM_GETTEXT が来る。実際の文字取得では UTF-16 の容量の 2 倍のバイトを要求した。短い出力では返却数が書き込めた文字数を超え、終端がない場合もある。出力と直後の番兵を両方検査する。一般アプリでの文字種に依存する全メッセージ、分割された DBCS 入力、異なるスレッドへの転送は未対応。

### ファイル名と割り当てサイズの比較先

2026-12-27 に [ボリュームごとの 8.3 名の設定](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/fsutil-8dot3name)、[WIN32_FIND_DATAW](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-win32_find_dataw)、[ファイル名と名前空間](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file) を確認した。比較中に OS やディスクの設定は変更しない。

- [別名試験](../tests/volnames/client.c) は試験ディレクトリで新たに作った 3 ファイルを、FindFirstFileW と FindFirstFileExW の標準・基本情報で調べ、名前、別名の有無、初期値の残存を記録する。確認したいのは新規ファイルに実際に付いた別名で、レジストリ値やドライブ文字から推定しない。
- 仮想ボリュームの `--long-names-only` は、短い名前のための領域を使わない場合の小さいファイルの割り当てと、変更通知の名前フラグを選択する。試験用の揮発ボリュームに適用する。保存形式にこの設定がないため `--state` との組み合わせは明示的に拒否する。従来モードも別名を置く場合のサイズの推定までで、実際の DOS 名の生成と衝突解決は今後の課題。
- [比較スクリプト](../tests/record-reference.ps1) は初回に別名の有無を観測して、対象 135 件を同一の条件で検査する。Linux は新旧両方の条件を実行する。比較先の差を 1 欄ずつ許容せず 96 語単位で照合する。別名の有無が連続書き込みの先読み確保の違いまで説明するかは未確定。
- 書き込みで常駐データが初めて 1 クラスターを超えた場合、既存データの移動に使った先頭 1 クラスターからの拡張として記録する。空のファイルへの書き込みと、既に確保済みの範囲内の更新は別に扱う。クラスターを余分に確保する量はこの試験環境での推定であり、NTFS の保証ではない。補助 Windows 11、Server の両方で確保量の変動を確認した。下記のモデルで差分の性質を区別する。

### ANSI のメッセージキューと 2 バイトの文字

2026-12-27 に日本語版 Windows 11 26H2 向けの公開契約を確認。[PostMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postmessagea) と [PostThreadMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postthreadmessagea) は受信側のキューに登録する。同期呼び出しの [SendMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendmessagea) からは分ける。[GetMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagea) の待機と終了、[PeekMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-peekmessagea) の取り出さない照会、[DispatchMessageA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dispatchmessagea) の配送は W 版と同じキューを使う。

- [WM_CHAR](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-char) と [文字の自動変換](https://learn.microsoft.com/en-us/windows/win32/intl/automatic-message-translation) を基に、内部の文字を UTF-16 にそろえた。A 版が先頭バイトを取り出した時だけ残りを同じ項目に保持する。照会だけなら次の入力に進まない。途中で W 版に切り替えた場合は未対応としてエラー 1113 を返し、残りを捨てない。
- 入力の途中状態はスレッドと呼び出し経路ごとに保持する。送り先、関数、メッセージが変わった時は混ぜない。これらの境界条件は [単体試験](../tests/classunit.c) と [CP932 の PE](../tests/cqjp) で検査する。日本語版 Windows で 2 バイトの途中状態をまだ比較していない。UTF-8 の ANSI コードページも対象外。
- [WM_COPYDATA](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-copydata) は同期呼び出しでセッション内に限り仲介する。受信側にゲストのアドレスを直接渡さず内容をコピーする。自作の「ことづて」は本文の符号化を明示し、ANSI の送り手でも封筒内部の UTF-16 を変換しない。

### 切断時の入力とクラスの置き換え

- [端末が切断する瞬間の再現](../tests/seatinput.c) は、送信可能を確認した後、相手が完全な入力 2 件と未完の 1 件を送って閉じ、こちらが最初の表示を送ろうとする順序を固定する。送信が失敗しても、別方向に入力が残る。[中継](../src/seatinput.h) は検証できた入力を 1 件ずつ渡してから、未完の入力を破棄して捕捉を取り消す。ポーリングを繰り返して時刻の偶然の一致を待つ必要はない。
- 2026-12-27 に Windows 11 26H2 向け [GetClassLongPtrW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclasslongptrw)、[GetClassInfoW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclassinfow)、[SetClassLongPtrA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclasslongptra)、[SetClassLongPtrW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclasslongptrw)、[CallWindowProcW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-callwindowprocw) を確認。異なる文字表現を跨ぐ関数の識別値は、取得した API により同一性の結果が異なる。[実測用 PE](../tests/ctabase/api.h) は生のアドレスを記録せず、一致関係と呼び出し結果を比較する。置き換えたクラスには設定側の文字表現を用い、既存窓の関数は維持する。識別値の数値自体を Windows の契約には含めない。
- [GetMessageTime](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getmessagetime)、[MSG](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-msg)、[PostQuitMessage](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postquitmessage) と [WM_QUIT](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-quit) を確認。[8 組の試験](../tests/qtbase/api.h) は直前の通常メッセージ、終了要求、照会、取り出しの間に Sleep を挟む。時刻そのものは固定せず、どの時刻同士が等しいかを記録する。補助機では従来の 24 組のうち終了時刻の一致を表す 1 ビットだけに時間差の記録を分ける。対象の日本語環境は完全な記録を照合する。

### 開いている間の確保量の変動

[全記録](../tests/growth-samples.tsv) は Windows 補助機のジョブ番号、機種、試験名、SHA-256 と 96 語。Linux は [従来 135 件](../tests/long-names.tsv) と [追加 48 件](../tests/cluster-volumes.tsv) を決まった値と比較する。追加分の後者の欄は別名ありの設定で、等号は同じ値を表す。追加分は両 Linux ゲスト ISA の一致を確認したローカル期待値で、Windows と比較したのは別名のない環境だけ。

[補助比較の実装](../tests/growth.ps1) は、書き込みのたびにそれまでの確保量から予測した値か、必要数までの確保かを一連の記録として検査する。確保範囲内の書き込みで変動を許さない。別ハンドルでの同時観測、フラッシュ後、最後に開き直した時点も検査する。試験で当てはまった拡張単位は最大 16 クラスターであり、NTFS の仕様値とみなさない。観測された変動の分類は `-SmokeOnly` で対象と一致しない補助 NTFS のみに適用し、差を警告して記録する。日本語版 Windows 11 26H2 での一致と、空き容量に応じた余分な領域の割り当て方針は未検証。

### WM_QUIT の配送と直近のメッセージ時刻

[Microsoft のキューの説明](https://devblogs.microsoft.com/oldnewthing/20051104-33/?p=33453)、[PeekMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-peekmessagew)、[PostThreadMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postthreadmessagew) を 2026-12-27 に確認。終了要求のフラグと、キューに登録したメッセージ番号 18 を区別する。時刻の相互関係は [補助 Windows x64 の実測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52164604323/job/161305220937) が根拠。対象ビルドの保証にはしない。

`PostQuitMessage` から合成したときは毎回の照会時に `MSG.time` を設定し、キューが持つ前回の時刻は維持する。`PostThreadMessageW` で登録したときは登録時の時刻を再利用し、`GetMessageTime` もその時刻になる。A/W、取り出す API、投稿方法の [8 組](../tests/qtbase/api.h) では 40 ms 間隔の比較を含む 96 語すべてを照合する。待ちを入れない従来の 24 組では、最後の WM_CHAR と合成された WM_QUIT が同じ刻みに入る場合がある。Linux 側も生の値を記録してこの一致関係 1 ビット以外の違いを認めない。

### 16 バイトの選択・水平演算と丸め

2026-12-27 に [Intel SDM 093 Volume 2B](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf) の PABSB/W/D、PALIGNR、PHADD、PHSUB、PMADDUBSW、PMULHRSW、PSHUFB、PSIGN、[Arm A64 DDI 0602](https://developer.arm.com/documentation/ddi0602/latest/) と [Arm Neon Intrinsics Reference 2026Q1](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の整数ベクトルを確認した。

- [x64](../src/ssse3.h) は SSSE3 の XMM 形式 16 種。`66 0F 38` と `66 0F 3A` の第 3 バイトを実効アドレス計算に先立って検査する。PALIGNR の RIP 相対参照は即値の後を基準にする。MMX、VEX と EVEX の形式は含めない。
- [ARM64](../src/neonpairs.h) は隣り合う整数の加算と大小選択、拡張加算と累積、ゼロとの比較、絶対値と符号反転、飽和する上位積に対応。入力と出力が同一レジスターでも未処理の入力を壊さない。半幅の出力では上半分を 0 にする。
- 符号付き 16 ビットの最小値どうしの積で PMULHRSW は `0x8000`、SQRDMULH は `0x7fff` になり、後者は FPSR.QC を設定する。両命令を別々に [単体検査](../tests/lanes/unit.h) する。[ARM64 版の試験プログラム](../tests/lanes/aarch64.s) はこの差をゲスト命令で補正して両 PE の計算結果を揃える。

[試験用 PE](../tests/lanes) は各 32 バイトの 8 組を受け取り、各組に 23 通りの処理を適用する。未対応時の最初の停止は `5197908a` 相当で、x64 が RVA `0x1149` の `66 0f 38 00 d1`、ARM64 が RVA `0x1148` の `4e61bc02`。どちらも終了 255。`tools/host && tools/unit && tests/pixels && tests/negative` で両 PE を試す。固定 1 入力とビルド後の乱数 16 入力を [独立した AWK の計算](../tests/lanes/expected.awk) と照合する。Windows 比較用には同じ PE と固定入力を使う。CPU の違いを置換する処理をランタイムの外に設けていない。

### 保存先の取り違え検査

2026-12-27。起動元が指定したホスト上のファイルをブローカーだけが開く構成でも、同じ UID の管理プロセスが別の顧客や机の保存先を渡す誤りは残る。そこで `--state-scope TENANT/SESSION` を `--create-state` と `--state` の双方に指定できるようにした。公開ラベルは各 1〜31 バイトの ASCII 小文字・数字・内部ハイフンに限定する。ゲストの引数やパス解決には渡さない。`seat` は起動した `inchiki` に同じ値を指定する。

- 指定時は形式番号の上位ビットを立て、各スロットの先頭 32 バイトの直後にラベルと終端をゼロ埋めで計 64 バイト格納する。データ容量、スロットの寸法とファイル長は変わらない。無指定は従来形式を保つ。相互の自動変換は行わない。
- 空き世代も含む両スロットで形式と 64 バイト全体を照合し、採用世代の再読込後にも照合する。使用領域の CRC はラベルを含む。不一致ならオブジェクトを復元する前に停止し、別の世代に切り替えたり、初期化したりしない。
- [形式試験](../tests/state-scope) で全 5 容量、旧形式、世代混在、末尾の詰め物、CRC と両 PE を検査する。[同時利用試験](../tests/tenants) はイベント、ミューテックス、パイプ、共有領域、ファイル、HKCU で同じ名前を使う 8 セッションを 2 回実行する。2 回目は ISA を交換。別の顧客またはセッションの保存先を渡す 32 回の拒否とファイルのハッシュも確認する。

公開ラベルと CRC は本人確認や署名の役目を持たない。ストレージを任意に書き換えられる相手、正しいラベルを自分で指定できる相手、同じラベルの古い保存先の再投入は防げない。信頼する管理側で認証、認可、ラベルの一意な払い出し、世代管理と保管時の保護を行う必要がある。

### 日本時間と夏時間の比較条件

2026-12-27、Microsoft Learn の [Windows 11 の既定タイムゾーン](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/default-time-zones?view=windows-11) では JP が `Tokyo Standard Time`、UTC+09:00。[TIME_ZONE_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/ns-timezoneapi-time_zone_information) と [動的な形式](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/ns-timezoneapi-dynamic_time_zone_information) を独自に宣言した。バイアスは現地時刻に加算して UTC にする分数。比較機のホスト設定は変更しない。

- [tzseason](../tests/tzseason/client.c) は北半球、南半球、月の最終日曜、30 分の差を含む 30 件。[tzdates](../tests/tzdates/client.c) は単年の指定、標準時の加算、最終水曜、うるう日、改元時刻など 26 件。いずれも [UTC から現地時刻](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltime) と [逆方向](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtime) を試す。
- [tzprofile](../tests/tzprofile/client.c) は [現在の規則](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-gettimezoneinformation)、[動的な情報](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-getdynamictimezoneinformation)、[年指定](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-gettimezoneinformationforyear) を別々に呼び出す。比較環境に依存する現在の時差は各 API 間の整合性を比較する。東京を指定した規則は時差自体を調べる。
- [tzex](../tests/tzex/client.c) は [Ex の順方向](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex) と [逆方向](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtimeex) について、時計が戻る重複区間と進む欠落区間を別に扱う。逆方向の欠落区間で通常版と Ex の資料に違いがあるため、同一視しない。
- `eecd70f7` では両 ISA で規則付きの変換がエラー 50。取得 API と Ex はインポート時に拒否された。参照側は失敗時のエラー、出力先の状態、観測数を記録する。レコードの大きさを確認しただけでは一致と数えない。

[変換処理](../src/timezones.h) は欠落した時刻で通常版は夏時間、Ex は標準時を候補にし、重複時刻は夏時間を選ぶ。UTC 方向には標準・夏時間の 2 候補を実際に規則へ戻し、両方有効・片方だけ有効・両方無効を区別する。逆方向には前のオフセットで各切り替え時刻を UTC に直して直近の変更を選ぶ。年またぎに備え前年と翌年も調べる。相対日付は [暦の単体試験](../tests/dates.c) で 2000〜2399 年を順に走査し、12 か月 × 7 曜日 × 5 指定 × 400 年を照合する。

[補助 Windows x64 の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52170068945/job/161322866519) では、年指定の東京は両切替月が 0、DaylightBias は -60。日付がないため変換では加算しない。動的な指定で空のキーを渡した 20 回はエラー 2 で出力を変更しなかった。通常版で明示した規則と違い、Ex にそのまま適用できなかった。`observed.txt` は参照機の 96 ワードの出力で、手元の両 PE は各 4 種で全ワード一致。日本語の表示名、対象ビルドでの結果は未検証。ホストのタイムゾーンデータは読まない。

[実在のキーでの比較](../tests/tzpacific/client.c) には米国の Pacific Standard Time を用いる。[Microsoft の Windows 11 一覧](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/default-time-zones?view=windows-11) と [NIST の 2007 年からの切替規則](https://www.nist.gov/pml/time-and-frequency-division/popular-links/daylight-saving-time-dst) を参照。日本語プロファイルの既定は東京のまま。太平洋時間は 2007 年以降の規則を選び、それ以前の年指定はエラー 50 とする。[キーとフラグを変えた試験](../tests/tzoptions/client.c) では、年指定および Ex の 2 方向とも、フラグが 0 または 1 のいずれでもキーを使い、空ならエラー 2。名前から規則を取り直し、呼出元が格納していた異なる時差を無視する。地域の列挙、他地域の規則、歴史的な変更や日本語表示名の実機確認は残る。

### API セット経由のインポート

2026-12-27。[Windows API セット](https://learn.microsoft.com/en-us/windows/win32/apiindex/windows-apisets) と [ローダーの処理](https://learn.microsoft.com/en-us/windows/win32/apiindex/api-set-loader-operation) に従い、契約名と実装 DLL を分けて試験する。[Microsoft の関数表](https://learn.microsoft.com/en-us/uwp/win32-and-com/win32-apis) の 10.0.10240、14393、16299、17763 の記載を確認した。同じ関数でも契約名の版が変わるため、名前の前方一致はしない。Windows ファイルやマッピング表の抽出は行わない。

- [ascore](../tests/ascore/client.c) は 11 種の契約だけを指定する。イベントの自動リセット、CP932 の往復、ヒープ、時刻と標準出力を使う。[asfiles](../tests/asfiles/client.c) は自分で作成した一時的な日本語名のファイルに対し、通常の KERNEL32 と契約側の関数を組み合わせる。
- [asload](../tests/asload/client.c) は 13 種について `LoadLibraryExW` と [GetModuleHandleW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandlew)、[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) を観測する。[asname](../tests/asname/client.c) は拡張子と大文字小文字、モジュールの実体名、ポインターからの照会、別名で取得した参照の解放後の呼び出しを試す。
- 対応前の両 ISA は `ascore` と `asfiles` を DLL の解決時に拒否し、`asload` と `asname` はロード失敗でそれぞれ終了値 22、21 だった。静的な取り込みと動的な照会は別々に評価する。

[参照結果](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52172515505/job/161330724971) に合わせ、[13 種の契約](../src/contract.h) のうち `processthreads-l1-1-0` は `kernel32.dll`、残る 12 種は `kernelbase.dll` に結び付ける。モジュールは同じゲスト内の仮想イメージで、Linux のパスやホストの DLL は使わない。契約名の大文字小文字と末尾の `.dll` は吸収し、関数名は区別する。対象外の契約名はアプリの DLL として探し直さない。

[ローダー](../src/pe.h) は API ごとにエントリを公開したモジュールのビットを保持する。メタデータを読み込む前の直接呼び出しにも該当モジュールのビットが必要。エクスポート表、アドレス逆引き、参照カウント、動的な取得も同じモジュールを使う。[単体試験](../tests/systems.c) では両 ISA について別名で 2 回取得し、片方のモジュールから最後の参照を解放しても別モジュールの `WriteFile` が残ることを検査する。ユーザーモードの通常起動では `kernelbase.dll` を常駐させる。未掲載の API セット、親モジュールによって異なる転送、全ビルドに対する名前や序数の同一性は保証しない。

### 初回呼び出しでの DLL の読み込み

2026-12-27、Windows 11 26H2 の PE32+ 向け。[遅延インポート記述子](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#delay-load-import-tables-image-only)、[MSVC 17.0 の遅延リンク](https://learn.microsoft.com/en-us/cpp/build/reference/linker-support-for-delay-loaded-dlls?view=msvc-170) と [ヘルパーの呼出規約](https://learn.microsoft.com/en-us/cpp/build/reference/understanding-the-helper-function?view=msvc-170) を参照した。

- [ローダー](../src/delay.h) は再配置後、実行前にディレクトリ 13 の RVA 形式を検査する。最大 15 記述子、終端を含む計 512 スロット。DLL 名、名前と序数、各表の終端、一致するスロット数、領域の重複、読取専用の名前表、書込可能なアドレス表、初期の呼び出し先が同じ PE 内の実行ページであることを確認する。ARM64 では命令境界も検査する。ドライバー、事前バインド、時刻印、専用の復元表は対象外。
- 読み込み時に遅延スロットを書き換えない。[自作 PE](../tests/delay/replay.c) がリンカーの中継コードとヘルパーを実行する。初回にモジュールと関数を探し、次回のために関数ポインターを保存する。ゲスト自身が元のポインターに戻して DLL を解放する。保存済みの中継先と更新後の関数をそれぞれ呼び、重複解決と引数の破損を検査する。複数スレッドによる初回解決の競合は未検証。
- [LoadLibraryExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw) のアプリ配置先検索 0x200 と System32 検索 0x800、その併用に対応する。候補は実行前に許可した自作 DLL と内部モジュールに限る。0x200 の候補はゲスト上の EXE の親フォルダーを照合する。自作 DLL から仮想システム DLL や既知の API セットへの関数転送は関数名を照合し、参照先を DLL ごとに記録する。システム関数への序数転送、未知のバージョン、カーネルへの転送を拒否する。
- [最初の試験](../tests/delay/client.c) は、2 回目の呼び出しで必ずアドレス表を読み直すと仮定していた。x64 は再読込し、ARM64 は最初の中継先を x19 に残した。ARM64 では再解決時に試験自身が終了値 54 を要求し、終了通知で DLL が 41 を要求した。元の PE をそのまま残し、保存済みポインターを明示的に呼ぶ別の試験を追加した。[試験スクリプト](../tests/delay-imports) は両者を区別し、候補なし、別 ISA、破損した表と未対応の転送先も検査する。

### ゲストの CPU 機能と時刻命令

2026-12-27。Windows 11 26H2 向けの [IsProcessorFeaturePresent](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-isprocessorfeaturepresent) と [高分解能の計時](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps)、[Intel SDM Vol. 2、資料 789581 の CPUID](https://cdrdv2-public.intel.com/789581/325383-sdm-vol-2abcd.pdf#page=348)、[同資料群 671200 の RDTSC と RDTSCP](https://cdrdv2-public.intel.com/671200/325462-sdm-vol-1-2abcd-3abcd.pdf#page=1778)、[Arm Generic Timer、2019 年](https://developer.arm.com/-/media/Arm%20Developer%20Community/PDF/Learn%20the%20Architecture/Generic%20Timer.pdf?revision=c710e7a7-9f52-4901-8c9d-91b19f44f9c7) を参照。

同じ入力バイナリが両ホストで同じ命令経路を選ぶよう、[ゲストの機能表](../src/processor.h) を参照する。CPU 1 個、x64 はファミリー 6。CPUID の識別文字列は本プロジェクト固有。基本葉 7、拡張葉 80000008h までで、上限超過は最高基本葉の同じ副葉を参照し、ソフトウェア予約域と範囲内の未定義の葉はゼロ値を返す。ARM64 は ARMv8、整数除算、浮動小数点、NEON、64 ビットのアトミックなロードとストア、LSE を選択する。SSE や NEON の各系列は実装した命令に限る。AVX、XSAVE 等を選ばず、未実装の命令や不正な接頭辞は診断して停止する。ホスト CPU の命令やシステムレジスターの値を転送しない。

- [x64](../src/x64.h) は RDTSC と RDTSCP の出力を EDX と EAX に分け、後者の ECX には単一 CPU の補助値 0 を返す。[ARM64](../src/arm.h) は CNTVCT_EL0 と CNTFRQ_EL0 を読み出す。ISB SY の時点で次の命令は未取得。すべて命令順に実行する。
- [QPC](../src/clock.h) と同じセッション起点の単調時計を 10 MHz に換算する。時刻の取得は既存の上限付き通信を介して行う。実時間は待機やホスト負荷で変動する。物理 CPU のサイクル数、命令タイミングやサイドチャネルに対する保護を保証しない。
- [単体試験](../tests/cpucaps/unit.h) は上位ビットの消去、フラグ、下位 32 ビットの桁上がり、命令の末尾での実行権限エラーと副作用、XZR と SP を検査する。[両 ISA の PE](../tests/cpucaps/client.c) は 0〜63 の機能ビット、QPC 周波数、ARM の周波数（x64 は 0）を各 16 桁の 16 進で出力する。Windows では実機や VM 由来の差を許し、照会結果の関係とカウンターの前進を照合する。Linux の両 ISA では仮想 CPU の値を全桁照合する。

### ゲスト内の一時パスとファイル

2026-12-27、Windows 11 26H2 向け。[GetTempPathW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppathw)、[GetTempPath2W](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppath2w)、[GetTempFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettempfilenamew) と [ANSI 版](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettempfilenamea) に基づく。

- [保存先](../src/temporary.h) はゲストの TMP、TEMP、USERPROFILE を順に調べる。一般ユーザーの DOS パスに限定し、相対名はゲストの現在位置から解決する。問い合わせでディレクトリを作らない。3 変数がない場合の表示は `C:\Windows\` で、そこへの書き込みは許可しない。SYSTEM の SystemTemp、他ドライブ、UNC、任意の長いパスは未対応。物理ホストの環境変数や作業領域は参照しない。
- 0 以外の番号は低 16 ビットを名前に使い、ファイルを作らない。0 はゲストの時刻をもとに選び、仲介側が CREATE_NEW の共有規則と容量上限を適用する。空のファイルを閉じてから返す。衝突時は番号を増やし、65535 の次は 1。各ファイルには長い名前と別名があるため、競合による無限の再試行を避けて 2 × 16 + 1 回で打ち切る。機密性や乱数の用途には使わない。
- [試験](../tests/tempdir/unit.h) は仮想時刻を固定し、2 クライアントを順に呼んで衝突、番号の折り返し、閉鎖、容量超過を確認する。日本語の CP932 バイト数、名前の入出力の重なり、越境と無効な接頭辞も検査する。ゲスト側の一時ファイルは通常のファイルと同じく、アプリが削除するまで残る。永続領域を指定したセッションでは次回起動時にも残り得る。

### ファイルと通信路の権限検査

2026-12-27、Linux x86-64 と AArch64 の 64 ビット ABI 向け。手順は `tools/host && tools/unit && tests/isolation && tests/state-scope && tests/tenants && tests/pod-scope`。Linux の [seccomp](https://man7.org/linux/man-pages/man2/seccomp.2.html)、[パイプ](https://man7.org/linux/man-pages/man2/pipe.2.html)、[ファイルの共有マッピング](https://man7.org/linux/man-pages/man2/mmap.2.html)、[位置指定 I/O](https://man7.org/linux/man-pages/man2/pread.2.html)、[シグナル 0](https://man7.org/linux/man-pages/man2/kill.2.html) を参照した。

[権限の試験](../tests/boundary-fds.h) はクライアント数 1〜4 の各構成で、各ワーカー、保存先のある仲介役、保存先のない仲介役をそれぞれ別プロセスで検査する。計 18 通り。専用の使い捨てファイル 2 本と 4 組の往復パイプを全員が利用できることを事前に確認する。親はファイルの共有マッピングを保持する。子は全ての試験用マッピングを解除した後に本体のフィルターを設定する。

- ワーカーは自分の要求を書き、応答を読む。仲介役は参加中の全員の要求を読み、各応答を書く。他の組と逆方向は EPERM を要求する。無効な記述子に対する失敗と区別する。
- 子から親に対するシグナル 0 は制限前のみ通る。制限後のマッピング新設は全員で拒否する。保存先を持つ仲介役だけが指定ファイルの位置指定読み書きと同期を行える。同じ番号以外では失敗し、親はファイル内容の不変を検査する。
- 試験中にだけ比較用の記述子を残す。通常のランタイムは [close_range](https://man7.org/linux/man-pages/man2/close_range.2.html) を使い、子の生成後に仲介側で保存先を開く。試験が扱う共有メモリは自作ファイルの MAP_SHARED で、既にマップしたメモリの取り消し、実 Pod の名前空間、SysV 共有メモリの実体や CNI の通信遮断はこの試験の対象外。

[保存先のオープン](../src/state.h) はファイルのデバイス番号と inode 番号を標準入力、出力、エラーのものと比較する。同じファイルなら読み込み前に終了する。標準エラーが対象なら診断の書き込みも避けて終了値 255 を返す。シェル自身が行うリダイレクト時の切り詰めは防げない。ラベル付きの保存先は [openat](https://man7.org/linux/man-pages/man2/open.2.html) で親を一段ずつ固定し、各段に O_PATH、O_DIRECTORY、O_NOFOLLOW を使う。親への移動、シンボリックリンクを拒否し、最後のファイルの所有者、モード、リンク数、排他、両世代の照合を維持する。旧形式は従来どおり最後の成分でシンボリックリンクを拒否する。マウントの管理、ボリュームの認可とラベル再利用の防止は引き続き管理側の責務となる。

### 終了通知での再入

2026-12-27、[ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess)、[DllMain](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain)、[GetExitCodeProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess) を確認した。プロセス終了時の DLL 通知と終了値の観測を区別する。通知中にさらに終了が要求された場合の優先順位は仕様だけでは断定できない。

[自作 DLL と最小の呼び出し側](../tests/endnotify) では、最初の要求で値 71 を保存し、終了中に DLL が 83 を要求しても最初の値を返す。通知列の先頭には戻らない。既存の遅延ロード試験で観測した挙動を [終了処理](../src/thread.h) に反映した。通常の FreeLibrary、ロード失敗、スレッド終了、異常終了の経路は区別する。これはローダーロック中の再入をアプリに推奨するものではない。複数 DLL での残りの通知、他スレッドが保有するロック、日本語版 26H2 での結果は未検証。

### ステーション名と Windows のフォルダー

2026-12-27、Windows 11 26H2 の日本語版を目標とする。今回の選択は単独ワークステーション 1 台、ローカルの一般利用者 1 名。API ごとの単位と終端の扱いは [GetComputerNameW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getcomputernamew)、[GetComputerNameExA](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getcomputernameexa)、[COMPUTER_NAME_FORMAT](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ne-sysinfoapi-computer_name_format)、[GetUserNameW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getusernamew) を参照した。

- [仲介側](../src/broker.h) が検査済みボリュームの公開番号を起動時に渡す。開始可否の 1 バイトと同時に送り、遅延起動では許可が届くまで待つ。名前は `IB-` と番号の下位 48 ビットの大文字 16 進表記。ボリュームの複製や偶然の一致があり得るため認証・権限判定には使わない。Linux の名前、パス、顧客ラベル、ユーザー ID は材料にしない。
- [名前の照会](../src/identity.h) はログイン名 `Guest`、DNS サフィックスなし、物理名と論理名が同一の構成。COMPUTERNAME、USERDOMAIN、USERNAME は既定の環境にのみ設定し、[子に渡すブロック](../src/variables.h) はそのまま使う。変数を編集してもログイン名やシステムフォルダーは変えない。実際の認証、偽装、ドメイン参加、クラスタリングは未対応。
- [GetWindowsDirectoryW](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getwindowsdirectoryw)、[GetSystemWindowsDirectoryW](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemwindowsdirectoryw)、[GetSystemDirectoryW](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemdirectoryw) を [モジュール名](../src/modules.h) と揃えた。表示は `C:\Windows` と `C:\Windows\System32`。これだけで仮想ボリューム外のファイルを開く権限や、純正の DLL は与えない。A/W の変換はゲストのコードページを使う。

### 一時ファイル名と短いバッファー

[自作の参照試験](../tests/tempdir/client.c) の結果から、GetTempPath2 の成功後の最終エラー、空の TMP、W 版で末尾の区切りだけが収まらない場合を区別した。GetTempFileName の指定番号と返り値は下位 16 ビット。指定した保存先は読み取り専用の属性照会で検査し、存在しないディレクトリは ERROR_DIRECTORY。自動作成時は [仲介側](../src/disk.h) が親ディレクトリと衝突を改めて調べる。存在確認だけで作成を許可しない。Linux の一時ディレクトリは利用しない。

### 論理プロセッサーの列挙

2026-12-27。現行の実行器が 1 プロセスのゲストスレッドを順に実行するため、[仮想構成](../src/topology.h) は 1 グループ、1 NUMA ノード、1 パッケージ、1 コア、論理 CPU 0 とした。マスクは 1。L1 は命令とデータ各 32 KiB、L2 は共用 256 KiB、いずれも 8 ウェイ、64 バイトのライン。これらはゲストの設定値であり、物理ホストの測定値やキャッシュ遅延のモデルではない。

- [GetLogicalProcessorInformation](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlogicalprocessorinformation) には [32 バイトのレコード](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-system_logical_processor_information)、[Ex 版](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlogicalprocessorinformationex) には [可変長のレコード](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-system_logical_processor_information_ex) を構築する。Windows の [プロセッサー](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-processor_relationship)、[NUMA](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-numa_node_relationship)、[グループ](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-group_relationship)、[キャッシュ](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-cache_relationship) の配置に従う。構造体のアラインメントをホスト任せにしない。
- [GetNumaProcessorNodeEx](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnumaprocessornodeex)、[GetNumaNodeProcessorMask2](https://learn.microsoft.com/en-us/windows/win32/api/systemtopologyapi/nf-systemtopologyapi-getnumanodeprocessormask2)、[GetProcessGroupAffinity](https://learn.microsoft.com/en-us/windows/win32/api/processtopologyapi/nf-processtopologyapi-getprocessgroupaffinity)、[GetThreadGroupAffinity](https://learn.microsoft.com/en-us/windows/win32/api/processtopologyapi/nf-processtopologyapi-getthreadgroupaffinity) を照合。無効なプロセッサーに対するノード番号は旧 API が 255、Ex 版が 65535。現プロセスと自身のスレッドが対象。他プロセスの親和性、設定変更やホットプラグは未対応。
- [Intel SDM 第 1 巻 093 版、21 章](https://cdrdv2-public.intel.com/929351/253665-093-sdm-vol-1.pdf) の CPUID.04H と [第 2A 巻 093 版](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf) を参照。[プロファイル](../src/processor.h) を Win32 と x64 CPUID で共有する。ホストの CPUID は実行しない。参照機では CPU 数の固定値を要求せず、選んだ CPU が各マスクの範囲に入ることを検査する。アプリが利用可能な ISA 拡張は別の試験で扱う。

### 既知のフォルダーと COM のメモリー

2026-12-27、対象は日本語版 Windows 11 26H2。自作の SHELL32 と OLE32 のエクスポートを追加した。システムモジュールの拡張に合わせて、PEB のローダーリスト用に確保するゲスト領域を 3 から 4 ページへ広げた。環境変数の領域と重ならないことを静的検査する。

- [KNOWNFOLDERID](https://learn.microsoft.com/en-us/windows/win32/shell/knownfolderid)、[CSIDL](https://learn.microsoft.com/en-us/windows/win32/shell/csidl)、[旧番号](https://learn.microsoft.com/en-us/windows/win32/api/shldisp/ne-shldisp-shellspecialfolderconstants)、[フラグ](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/ne-shlobj_core-known_folder_flag) を参照した。[実装](../src/shell.h) は GUID の最初の 3 つの整数をリトルエンディアンで読む。後ろ 8 バイトは配列の順序を保つ。パスを持つ 20 件に加え、コンピューターの仮想フォルダーと未登録 ID への失敗を区別する。
- [SHGetKnownFolderPath](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shgetknownfolderpath)、[SHGetFolderPathW](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shgetfolderpathw)、[SHGetSpecialFolderPathW](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shgetspecialfolderpathw) の 3 系統で同じ表を使う。既定のプロファイルは `C:\Inchiki`、APPDATA はその下の `AppData\Roaming`、LOCALAPPDATA は `AppData\Local`。確認を省く指定では問い合わせだけで作成しない。システムと Windows の 2 件はシステムモジュールの仮想表示名を返す。ユーザートークンの切り替え、ポリシーによるリダイレクト、シェル拡張、任意の既知フォルダー登録には非対応。
- [SHCreateDirectoryExW](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shcreatedirectoryexw) と A 版はセッション内の絶対 DOS パスを対象にする。文字と越境をパス全体で検査してから、親ごとに作成を仲介側に依頼する。既存の親はディレクトリ属性を確認する。容量不足では作成済みの親が残り得る。確認 UI や独自のセキュリティ記述子は未対応。ファイル数と名前長の既存制限を維持する。
- [CoTaskMemAlloc](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cotaskmemalloc)、[CoTaskMemRealloc](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cotaskmemrealloc)、[CoTaskMemFree](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cotaskmemfree) は [既存ヒープ内の専用種別](../src/taskmem.h)。以前のデータを保つ再確保、ゼロ長、新旧ポインター、割り当て元と異なる解放を試験する。COM クラスの生成、アパートメント、マーシャリングは未対応。

### Unicode のコマンドライン

2026-12-27、[CommandLineToArgvW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-commandlinetoargvw)、[GetCommandLineW](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinew)、[LocalFree](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localfree)、[CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw) を参照。[解析](../src/argv.h) は先頭のプログラム名を別に扱い、空白、タブ、引用符と直前の連続したバックスラッシュで UTF-16 を分割する。空文字列では仮想実行ファイル名を 1 引数として返す。呼び出し側へのポインター配列と文字列は 1 個の LocalFixed 領域に収め、入力や別の結果と共有しない。

- 任意の引数文字列を解析する上限は終端込み 32,767 コード単位とした。実際のプロセス起動に渡す領域の上限は従来の 512。引数数の出力が元の文字列と重なる場合にも入力を先に取り込む。
- 3 個以上の引用符と先頭引数の細部は、[自作の入力](../tests/argvquoted/client.c) を用い、参照機の各文字列と区切り位置で照合する。実機のパスや実引数は参照ログに出さない。CRT の引数処理やコマンドシェルの展開、ファイル関連付けの実行は対象外。

### 親から子への起動情報

2026-12-27 確認。対象は日本語版 Windows 11 26H2 の AMD64 と ARM64。Microsoft の [STARTUPINFOW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-startupinfow)、[STARTUPINFOA](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-startupinfoa)、[GetStartupInfoW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getstartupinfow) を基に、104 バイトを明示的な位置と幅で読み書きする。ホストの構造体を共有しない。

- [CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw) と [CreateProcessA](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessa) の文字列は起動時に複製する。[仲介側](../src/startwire.h) は長さ、終端、デスクトップ名、表示指定を独立して検査してから、継承を許可したゲストハンドルだけを渡す。既存の 4,096 バイトの通信枠に収めるため、タイトルは終端込み 152、デスクトップ名は同 16 コード単位。上限を超えたら切り詰めずに拒否する。
- [子の起動情報](../src/startup.h) は専用の書込み可能なゲスト領域を用い、標準入出力には [GetStdHandle](https://learn.microsoft.com/en-us/windows/console/getstdhandle) と [SetStdHandle](https://learn.microsoft.com/en-us/windows/console/setstdhandle) が使う番号を返す。入出力時に権限を再検査する。仮想 WinSta0 の Default 以外には接続しない。
- [ShowWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow) は親の STARTF_USESHOWWINDOW を一度だけ消費する。通常窓で SW_SHOW または SW_SHOWNORMAL を指定した場合と、どちらの窓でも SW_SHOWDEFAULT を指定した場合が該当する。SW_HIDE には適用しない。起動情報のフラグと値は保持する。位置、寸法、追加属性、別デスクトップ、新コンソール、別のユーザーやトークンの指定は対象外。既存の非対話プロセスへ明示タイトルを渡す [試験](../tests/startinfo/pair.h) は、文書上は NULL を要求する条件での挙動観測も含む。コンソールのタイトルバーを再現した証明には使わない。
- 空の TMP に対する [GetTempPathA](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-gettemppatha) は、引数で指定された範囲だけを変更する。比較用 Windows が番兵を書き換えても同じ越境を実装しない。W 版は出力範囲全体を検査し、パス長の上限と出力先容量を区別する。

### プロセスの実行ファイル名、要求バージョン、ハンドル数

2026-12-27 に Microsoft Learn の Win32 公開資料を確認した。対象は日本語版 Windows 11 26H2、AMD64 と ARM64。KERNEL32 が公開する PSAPI バージョン 2 以降の K32 名を使う。

- [QueryFullProcessImageNameW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-queryfullprocessimagenamew) と [A 版](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-queryfullprocessimagenamea) は成功時に終端を除く長さを返す。PROCESS_NAME_NATIVE と [K32GetProcessImageFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessimagefilenamew)・[A 版](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessimagefilenamea) は仮想ボリュームの NT デバイス名を使う。ホストのパスや PID は参照しない。
- [K32GetModuleFileNameExW](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmodulefilenameexw) と [A 版](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmodulefilenameexa) の子に対する照会はモジュール指定が NULL の場合に限定。仲介側で子のプロセスハンドルを検証して、起動時に承認した実行ファイルの仮想名を参照する。他プロセスのメモリーや DLL リストを読まない。
- [GetProcessVersion](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessversion) は自プロセスのみ。PE32+ の MajorSubsystemVersion と MinorSubsystemVersion を 16 ビットずつ保持する。ウィンドウ互換用の 8 ビットずつの値と分ける。
- [GetProcessHandleCount](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesshandlecount) は当該プロセスに属する公開済みハンドルと初回の匿名パイプ生成時に保持した内部参照を数える。レジストリと、ファイルや同期オブジェクトの表は仲介側で数え、標準ストリーム、検索カーソル、スレッドは実行側で加算する。子については再開前と終了後に対応する。実行中は実行側の個数を取得できないためエラー 50 とする。仮想オブジェクトの個数と実 Windows の内部オブジェクト総数が一致するとは限らない。

### 実行ファイルの種類を調べる処理

2026-12-27。日本語版 Windows 11 26H2、AMD64 と ARM64 を対象に [GetBinaryTypeW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getbinarytypew)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getbinarytypea)、[PE/COFF の公開仕様](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) を確認した。

- [判定処理](../src/binary.h) はロード済みの絶対名に対してローダーが検証した Machine を使う。他のファイルは既存のセッションのボリュームだけを読み、共有規則に従う。通常の引数経路と同じパス検査を通し、読み取りを最大 4 回に制限する。仲介側に PE の解析を追加しない。
- DOS ヘッダー、PE 署名、マシンとオプションヘッダーの組み合わせ、セクション表と各範囲を調べる。DLL は 193、対象外のマシンやサブシステムは 50 とする。PE32 の I386 は識別だけに対応する。旧 DOS、NE、POSIX、シンボリックリンクは未実装。判定したファイルに実行権限は与えず、起動時の PE 検証も省略しない。
- [表示試験](../tests/startdetail/show.h) は、同じソースをサブシステム 2 と 3 でリンクする。ポップアップと通常窓の両方で、SW_SHOW、SW_HIDE、SW_SHOWNORMAL、SW_SHOWDEFAULT を初回に与える。表示前の状態、戻り値、変更後の状態、起動情報を順に記録する。A 版の標準ハンドルは初回照会で保存し、W 版の照会時はその時点の値を返す。

## シェルからの起動

2026-12-28 確認。日本語版 Windows 11 26H2、AMD64 と ARM64 が対象。Microsoft の [ShellExecuteW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shellexecutew)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shellexecutea)、[ShellExecuteExW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shellexecuteexw)、[ExA](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shellexecuteexa) と [SHELLEXECUTEINFOW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-shellexecuteinfow)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-shellexecuteinfoa) を照合した。

- [実装](../src/execute.h) は所有窓なしの実行ファイルの open に限定する。起動先の引用符と区切りを構築し、引数の引用は呼出元に任せる。空白を含むファイル名は、Linux から最初に起動するときも引数 1 個に保つ。CreateProcess に渡された明示コマンド行は書き換えない。
- [子の選択](../src/family.h) は実行側と仲介側の両方で照合する。環境、作業ディレクトリ、表示指定は CreateProcess の経路を使う。プロセスハンドルは SEE_MASK_NOCLOSEPROCESS を指定した場合だけ残し、主スレッドのハンドルを閉じる。旧式の 32 超の戻り値をハンドルとして登録しない。
- 同期起動、エラー UI なし、同じコンソールでの実行に対応する。追加のコンソール、シェル拡張、URL、管理者への昇格、任意のプログラム探索には対応しない。ホストのコマンド実行機能やブラウザーへは渡さない。Windows 比較用 PE は自分自身の絶対パスしか指定せず、A 版は起動前に W 版との往復一致も検査する。拒否動作の試験は Linux 内に限定した。

### 文書の関連付け

2026-12-28 確認。Windows 11 26H2 のデスクトップを対象に、Microsoft の [File Types](https://learn.microsoft.com/en-us/windows/win32/shell/fa-file-types)、[ProgID](https://learn.microsoft.com/en-us/windows/win32/shell/fa-progids)、[動詞と引用符](https://learn.microsoft.com/en-us/windows/win32/shell/fa-verbs)、[起動手順](https://learn.microsoft.com/en-us/windows/win32/shell/launch)、[FindExecutableW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-findexecutablew)、[FindExecutableA](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-findexecutablea) を参照した。

- [検索](../src/association.h) は、仮想ドライブ内の通常ファイルについて、仮想 HKCU の `Software\Classes\.拡張子`、続いて `Software\Classes\ProgID\shell\open\command` の既定値を読む。名前や ProgID にキー区切りを許さず、型、長さ、末尾の終端、埋め込まれた NUL を検査する。毎回キーを閉じる。
- 対象は `"C:\Inchiki\Note Pad.exe" "%1"` のように絶対パスと 1 引数を別々に引用した REG_SZ。登録値から起動文字列を直接作らず、事前選択した実行ファイルの正規名と文書の絶対パスを使って組み立て直す。引数の追加、相対名のプログラム、環境変数展開、任意の関連付けコマンド、機器の指定は許可しない。実行ファイルの明示的な相対名は親の現在位置から解決する。相対名の文書には lpDirectory があればそれを基準とする。
- [起動許可](../src/family.h) は引き続き仲介側で確認する。FindExecutable は情報照会のみで、返した名前を使って新たな PE を承認できない。HKLM との統合、利用者の既定アプリの選択、DDE、シェル拡張、レジストリとファイルにまたがる一括更新には未対応。試験の登録操作は仮想 HKCU に限定し、比較用 Windows では EXE 自身の照会だけを行う。

### 前面から起動するアプリ

2026-12-28 確認。対象は Windows 11 26H2 の日本語環境。Microsoft の [SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow)、[SetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setfocus)、[FindWindowW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-findwindoww)、[WM_COPYDATA](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-copydata) を参照した。

- `--defer-child` は 2 本の PE を指定した `--workspace` と `--workspace-rows` だけで使う。2 本目の実行プロセスは待機し、親による起動の検査が完了するまでゲスト命令を実行しない。子の引数を操作端末と親の両方から与えることはできない。通常のワークスペースでは各アプリを従来通り並行起動する。
- Windows は前面プロセスが起動したアプリにも前面化を認め得る。これを限定して再現した。[仲介側](../src/family.h) で起動成功時に前面の親から子への初回の許可を記録する。子が実行を開始するまで許可を使えない。前面の交代、親の前面解除、新しいキーやボタン操作で取り消す。[画面の管理](../src/desk.h) では、所有者、表示状態、操作可能か、実際の入力先を検査する。前面の親が既に開いている子へ戻す要求には、マウス捕捉中、ボタン押下中、メニュー中の制限も設けた。別セッションや無関係なアプリを前面化できない。Windows のロック時間やデバッガー、AllowSetForegroundWindow は未実装。
- [編集側](../tests/letterbox/desk.h) は受け取った引数から文書を開き、保存時にファイルを閉じてから別のプロセスへ本文を通知する。一覧は送信窓を調べ、ファイルを開き直して一致したときだけ文字数を返信する。画面の通知で保存に成功したと見なすことはない。これは自作の単一行アプリで、同時編集、途中での強制終了に対する原子的な置換、別の子の再起動は未対応。

### 匿名パイプの初回生成

2026-12-28 確認。[CreatePipe](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createpipe) と [匿名パイプの操作](https://learn.microsoft.com/en-us/windows/win32/ipc/anonymous-pipe-operations) には名前付きパイプを使った実装の説明がある。初回に増える内部ハンドルの数や種類は公開契約にない。[GetProcessHandleCount](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesshandlecount) の比較結果に基づき、[仮想パイプ表](../src/pipes.h) では最初の生成成功時に限ってプロセスごとの表の参照と空き位置を保持する。これは実際に次の確保に使い、終了時に解放する。端点を継承しても表の参照は継承しない。Windows 内部の部品名や実装は推定しない。

[生成順の試験](../tests/imgorder/client.c) は [CreateNamedPipeW](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createnamedpipew) で外部接続を拒否するサーバー端点だけを作って閉じる。接続要求を待たず、データを送受信しない。試験記録には PID、パイプ名、実際のハンドル値を出力しない。

### ファイルを開く前の関連付け照会

2026-12-28 確認。日本語版 Windows 11 26H2、AMD64 と ARM64 が対象。Microsoft の [AssocQueryStringW](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-assocquerystringw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-assocquerystringa)、[ASSOCSTR](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/ne-shlwapi-assocstr)、[ASSOCF](https://learn.microsoft.com/en-us/windows/win32/shell/assocf_str)、[HRESULT](https://learn.microsoft.com/en-us/windows/win32/seccrypto/common-hresult-values) を参照。

- [SHLWAPI の仮想モジュール](../src/sysimage.h) から、要求された文字列の種類に応じて [仮想 HKCU を読み取る](../src/assocquery.h)。ドットから始まる拡張子で、ProgID、文書の表示名、open の登録コマンド、実行ファイルの絶対名を照会する。登録コマンドと実行ファイルには既存の起動許可と同じ制限をかける。照会だけで実行権限やプロセスハンドルを与えない。更新を見落とさないように都度読み直す。
- `pcchOut` は 32 ビット。W 版は終端を含む UTF-16 単位数。短い場合は ASSOCF_NOTRUNCATE で E_POINTER、書けるときは先頭に NUL。それ以外は終端付きの接頭辞と 0x8007007a、容量ゼロでは 0x80070057。A 版は NULL 出力なら UTF-16 の必要単位数の 2 倍、出力ありなら終端を含む実際のバイト数。CP932 の 2 バイト文字を途中で切らない。未登録の正しい拡張子で ProgID を尋ねた場合だけ Unknown を返し、ASSOCF_INIT_IGNOREUNKNOWN 指定時は失敗する。コマンドの検索・実行や不正な登録を成功扱いにしない。
- 対象外は既定アプリの統合、HKLM、実行ファイル名や URI からの逆引き、間接リソースの表示名、シェル拡張、任意の動詞と未承認アプリ。表示名は ProgID キーの既定の REG_SZ に限定する。[比較用 PE](../tests/assocprobe/client.c) は既存の `.exe` と未登録を想定した拡張子だけを照会する。比較用 Windows で登録内容を変更しない。

### 一覧とメモ帳の導入と削除

日本語版 Windows 11 26H2 の API を対象にした独自の [導入用 PE](../tests/inksetup/setup.c)。2026-12-28 に Microsoft の [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)、[DeleteFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-deletefilew)、[RegCreateKeyExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regcreatekeyexw)、[RegQueryInfoKeyW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryinfokeyw)、[RegDeleteKeyW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletekeyw)、[RegDeleteValueW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regdeletevaluew) を確認した。

- インストーラーの ISA、一覧と編集側の配置、ホストの ISA は独立。配布用の試験 PE をバイト列のまま内蔵する。`--install-x64` は一覧が AMD64 で編集側が ARM64、`--install-arm64` は逆。書き込みを `CREATE_NEW` に限り、両方を読み戻す。HKCU の `Software\Classes` に専用の ProgID、起動コマンド、最後に拡張子を登録する。既存のキーを開いた場合は変更せず、今回作った専用のキーとファイルだけを逆順に消す。共有する上位キーは残す。
- `--check` と `--remove` はファイル全体、既定値の型・長さ・終端込みデータ、キーごとの子と値の件数を確認する。変更や追記があれば 5 で停止する。削除後の本文は新しい構成でも読める。導入と削除は他のプロセスを止めた専用の試験領域に限定する。確認から削除までの同時変更や途中の電源断を含む一括復元は未実装。同一内容を持つ別の導入元の所有権は区別できない。Windows Installer サービス、MSI、昇格や既定アプリ選択の検証は別課題。
- `Note Pad.exe` が作成できても `--installed` の照合で拒否された。インストール済み PE と DLL のファイル名には、仮想ディスクと同じ [単一要素の検査](../src/paths.h) を適用した。予約デバイス名、末尾の空白やピリオド、パス区切り、ワイルドカードは拒否。IPC オブジェクトの名付け規則は従来どおり。ファイルはブローカーが承認された長さと全バイトを比較してから保護し、ワーカーへ渡す。子の実行時にも独立して照合する。

## リモート デスクトップ接続

2026-12-28 確認。Windows 11 日本語版からの試験用に [MS-RDPBCGR 63.0 (2026-11-23)](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/5073f4ed-1e93-45e1-b039-6e30c385867c) の 2.2.1、2.2.7～2.2.11、3.2.5、5.4.5 と [MS-RDPELE 18.0 (2024-04-23)](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpele/3d3f160a-3ab3-4dfb-ba4e-47c27cd79409) の 2.2.2.8 を参照した。X.224 の選択結果と TLS 内の設定を照合し、MCS、GCC、能力交換の後にビットマップを送る。個人用の独立端末としてライセンス交換の終了通知を自前で構成する。Microsoft のライセンス発行、認証、Windows Server の利用権や第三者向けのホスティング権には関与しない。

OSI 下位層から入力と描画までを [専用のプロセス](../rdp/server.cjs) に置いた。メモリーの小さい静的ランタイムや PE に TLS ライブラリーを追加せず、RDP を選んだときだけ費用が発生する。暗号処理には [Node 24 の crypto](https://nodejs.org/docs/latest-v24.x/api/crypto.html) と [TLS](https://nodejs.org/docs/latest-v24.x/api/tls.html) を使う。[RFC 5280](https://www.rfc-editor.org/rfc/rfc5280) 4.1、4.2 と [RFC 8017](https://www.rfc-editor.org/rfc/rfc8017) A.2.4 に従い、3 日間有効なループバック専用のサーバー証明書を作る。自前の暗号原語はない。秘密鍵は 0600、認可コードは 128 ビット、比較は固定長。TLS だけでは自己署名証明書を識別できないため、SSH 経由で指紋を別に照合する。

接続コードの一致後にだけローカルの `seat --workspace export` を開く。アクセス権と所有者を検査したディレクトリーに固定し、切断時にアタッチだけを閉じる。入力は既存の座標、キー、文字列の検査を通す。指定外の仮想チャネル、Windows への自動ログオン、リモートからの起動プログラム指定を許可しない。4 行ごとに差分の横幅を絞り、送信が詰まれば処理中の画面と最新画面だけを保持する。画像圧縮、モニター変更、IME と RDP の相互運用、顧客ごとの認証局の分離、転送を含む性能は独立した課題。実行方法と接続の前提は [手順](rdp.md) に記載した。

## 関連付け検索の初回と再照会

2026-12-28 確認。[FindExecutableW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-findexecutablew) の成功は返り値が 32 より大きいことで判定する。[GetLastError](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-getlasterror) の成功時の値には一般的な保証がない。2 つの比較環境で同じ PE を反復したところ、既知の実行可能ファイルの直接検索では A/W を切り替えても最初だけ 0、以後は 2 が観測された。検索のたびにパスと許可画像は検証する。成功時の残値だけをプロセス内に記憶する判断は暫定。[スレッドを先に動かす場合](../tests/findfirst) と [後で動かす場合](../tests/findcross) で検証する。

[AssocQueryStringW](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-assocquerystringw) と [ASSOCSTR](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/ne-shlwapi-assocstr) の PROGID の場合に、戻り値、必要長と書き込まれた位置を分けて記録する。Windows の関連付けやレジストリを変更せず、既存の .exe と固有の未登録拡張子を対象にした。バッファーを 0、1、2、3、4、6、7、8、10 文字に変え、終端、未変更部分と有効文字をビットで記録する。実パス、プロファイルや任意の文字列は記録しない。

### RDP のかな変換と画面の差分

2026-12-28。Microsoft の [仮想キー](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes) と [日本語 IME の操作](https://support.microsoft.com/ja-jp/windows/hardware/input-devices/microsoft-japanese-ime)、上記の MS-RDPBCGR 2.2.8.1.1.3.1.1.1 を参照。入力変換は [キーボードのスキャンコード](../rdp/input.cjs) と確定済み Unicode を区別。日本語配列 0411 の 0x29 または英語配列の Alt + 0x29 に対し、押下ごとに VK_KANJI を 1 度送る。ログイン中・リピート中は切り替えない。[既定入力コンテキスト](../src/ime.h) で変換し、フォーカス先の EDIT に合成結果を渡す。実際の配列、変換候補と結果、通知順序は対象ビルドで引き続き比較する。

[フレーム復元](../rdp/frames.cjs) は [既存の出力](../src/updates.h) の 12 バイトヘッダーと、順序、種別、長さ、全画素の過不足を検証する。直前の復元結果、送信中の参照と送信対象を上書きしない。1024 × 384 の RGB 領域を最大 4 枚再利用する。実行形式、パス、描画サイズをゲストから指定できない。アダプターは指定された版の Node を開き、SHA-256、ELF とライセンスを確認した同じファイル記述子から起動する。PE 実行側にはその記述子を渡さない。

[プロファイル](../tests/rdp/profile.cjs) は起動用シェル、アダプター、画面仲介、OS 仲介、ゲスト 2 本、接続中の転送プロセスを集計。`Tgid` を照合して補助スレッドの重複を除く。各区間の末尾で RSS と読める場合だけ PSS を集計し、ピークとは区別する。起動と再接続でプロセス数が変わるため CPU 差分欄は空欄。操作中の `bitmap_bytes` は受け取ったビットマップ更新の本体で、TCP や TLS のバイト数は含まない。

### RDP のビットマップ圧縮

2026-12-28、MS-RDPBCGR 63.0 を参照。送信する 4 行の矩形ごとに 16 ビットの RGB565 または 24 ビットの BGR に変換した後、[クライアント能力](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/76670547-e35c-4b95-a242-5729a21b83f6) を確認して [RLE](../rdp/rle.cjs) を使う。ビットマップ圧縮は PDU 全体の圧縮とは独立。圧縮なしを要求された場合は元のビットマップを送信し、0、1 以外の指定は拒否する。

[RLE_BITMAP_STREAM](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/b3b60873-16a8-4cbc-8aaa-5f0a93083280) の単色と生画素列の 2 形式だけを実装した。1 行内で 3 画素以上同じ色が続いた場合にまとめる。前行や他の接続のデータを参照しない。31 と 32、287 と 288 で長さの表現が変わる。圧縮時は [TS_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/84a3d4d2-5523-4e49-9a48-33952c559485) に [TS_CD_HEADER](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/3d1ccc49-51e2-4a2c-b300-3da9fb931d0e) の 8 バイトを含め、全体が元の画素列より短くなる矩形だけに採用する。圧縮用の作業領域は接続当たり 12 KiB で、送信待ちのデータとは分離する。

[独立した復号処理](../tests/rdp/client.cjs) で両色深度を再構成する。[境界試験](../tests/rdp/frames.cjs) は色の長い繰り返し、交互の色、矩形の右端、長さ・切れた命令・短い入力の拒否を含む。製品の接続口にはこの復号処理を配布しない。

### RDP の矩形のまとめ送りと操作欄

2026-12-28、MS-RDPBCGR 63.0。[TS_UPDATE_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/d681bb11-f3b5-4add-b092-19fe7075f9e3) の矩形数と配列を使い、同じフレーム内の矩形を更新データ 14 KiB 以内にまとめる。外側のヘッダーを含めても 16 KiB 未満に収まるようにした実装上の制限。1 回の TLS 書き込みに対応するメモリは、次の矩形の符号化で再利用する領域から分離する。試験では一度すべてを送信待ちにし、作業領域を上書きしてから復号する。

[TS_UD_CS_CORE](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/00f1da4a-ee9c-421a-852f-c19f92343d73) が 1024 × 432 を指定した場合だけ、[TS_BITMAP_CAPABILITYSET](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/76670547-e35c-4b95-a242-5729a21b83f6) にその高さを返す。ほかの要求には従来の 1024 × 384 を返す。任意の寸法への動的変更はしない。ゲストには従来のデスクトップだけを渡し、下 48 行は接続口で合成。認証後に仲介プロセスから最初の画像を受け取るまでボタンは有効にしない。操作欄で押したボタンは同じ場所で離したときだけ機能する。ゲストの中で始めたドラッグは画面下端で離した扱いにする。[仲介プロセスの入力規則](../src/input.h) とウィンドウ選択を共有し、操作欄から HWND、プロセスやパスを指定する経路は設けない。

### 予定表と日別メモで共有する範囲

2026-12-28、Win32 デスクトップ API の公開版を参照。[日別メモ](../tests/daybook/client.c) は [CreateWindowExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowexw) のトップレベル窓を [SW_SHOWMINNOACTIVE](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow) で用意する。既存の予定表に入力を残して起動するため。ユーザーの選択は [LBN_SELCHANGE](https://learn.microsoft.com/en-us/windows/win32/controls/lbn-selchange) で受ける。[LB_SETCURSEL](https://learn.microsoft.com/en-us/windows/win32/controls/lb-setcursel) による選択はこの通知を送らないため、前日と翌日の操作は明示的に編集欄を更新する。[EM_LIMITTEXT](https://learn.microsoft.com/en-us/windows/win32/controls/em-limittext) で通常入力を制限し、ファイルからの読込は別に長さ、月、署名、終端と残りのゼロを検査する。

4 プロセスが同じ手動リセットの [名前付きイベント](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw) を開き、[メッセージと終了を同時に待つ](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex)。独立した月別ファイルを使い、書き込み量、フラッシュとハンドルの閉鎖を確認してから [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw) で置換する。保存にはゲストの描画状態やハンドルを含めない。異常終了時の永続性、同じ月を複数の書き手で同時更新する規則、Windows 11 日本語版での通知順序は未検証。

## 複数の子プロセスを選んで起動する

2026-12-28 確認。Windows 11 26H2 のデスクトップ向け Win32 で、[CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw)、[ResumeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread)、[GetProcessId](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocessid)、[GetThreadId](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadid)、[WaitForMultipleObjects](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects)、[GetExitCodeProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess) を参照した。

- 従来の `--child` と `--defer-child` の組数制限を維持する。複数の起動先を認める場合は管理側が `--defer-children` と `--session`、`--workspace` または `--workspace-rows` を選ぶ。先頭が親、残り 2 本または 3 本が子の候補。各 PE は起動ごとに 1 回だけ使える。子からの孫の起動は拒否する。
- 既存の仲介プロセスと最大 4 本の実行プロセスの境界を保つ。隔離後のホストプロセス生成を増やさず、各実行プロセスを開始通知まで待たせる。未起動の分も Linux のプロセス数に含める。親の終了時には未使用と保留中の分を回収する。これは Windows 側の一般的なプロセス寿命に対する制約である。
- [起動処理](../src/family.h) は管理者が承認した仮想パスかその末尾を照合する。現状の大文字・小文字の同一視は ASCII の範囲。新しいモードでは末尾の重複を事前に拒否する。関連付けは引用符付きの絶対パスを必須とし、[検索](../src/association.h) と [コマンドの照会](../src/assocquery.h) でも同じ候補を選ぶ。親の指示に含まれる文字列は Linux のシェルやファイル検索に渡さない。
- 仲介側は子ごとに開始状態、引数、環境、作業ディレクトリ、ハンドル、プロセスと初期スレッドの完了を保持する。照会は親の有効なハンドルの参照先、終了通知は実際の送信元で決める。ゲストが提示した PID で相手を選ばない。Linux 側の終了を確認するまでは親に終了を通知しない。
- [SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow) に対し、前面にいる親の直近の起動先だけに初回の前面化を認める。入力があれば権利を取り消す。別の子の起動時にその前面化を横取りできないことを [仲介の単体試験](../tests/child.c) で確認する。

## アプリ一覧と常駐する道具

2026-12-28 確認。Windows 11 26H2 の Win32 デスクトップ向け。起動は [複数の子プロセス](#複数の子プロセスを選んで起動する) を使う。メモ帳、電卓、カレンダーは自作の独立した Windows PE で、アプリコードを CPU 実行器や RDP サーバーに含めない。

- [一覧](../tests/appdesk/client.c) が最初のボタン操作で [SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos) によって自分の窓を左端に移し、各道具の .lnk を ShellExecuteExW で開く（2026-12-30 更新）。再表示は同一セッションに閉じた道具別の [自動リセットイベント](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw) を使う。[待機処理](../tests/appdesk/loop.h) は [MsgWaitForMultipleObjectsEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex) で終了、再表示、入力をまとめて待つ。
- [IsIconic](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-isiconic) が真なら [ShowWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow) で最小化を戻す。破棄した窓は元のプロセスで再生成し、[PostMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-postmessagew) で一覧へ通知する。一覧は対象のクラス名から得た HWND と照合して前面化を要求する。実行済みプロセスを何度も作り直す機能はない。
- 文字列の受け渡しは [移動可能な領域](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globalalloc) と [SetClipboardData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclipboarddata) の CF_UNICODETEXT を使う。Linux や RDP のクリップボードには転送しない。日付は [GetLocalTime](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlocaltime) のセッション内の日本時間を使う。
- メモは先頭の BOM と各行の CRLF を含む UTF-16LE の固定 5 行。基本多言語面のうち U+0000 から U+001F、サロゲート、U+FFFE、U+FFFF を拒否する。別のファイルに書き、フラッシュと閉鎖を確認して置換する。任意のテキスト形式の読込みは今後の課題。

### RDP の Fast-Path 入力

2026-12-28 確認。MS-RDPBCGR 63.0 の [入力機能](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/b3bc76ae-9ee5-454f-b197-ede845ca69cc) に従い、サーバーは `INPUT_FLAG_FASTPATH_INPUT2`、スキャンコード、Unicode を通知する。従来の入力にも対応する。[TS_FP_INPUT_PDU](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/b8e7c588-51cb-455b-bb73-92d480903133) と [受信手順](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/178aef78-2606-4e44-a94a-6ee6f6dc5cc6) に基づき、TLS 確立前は TPKT 専用、確立後も有効化が終わるまでキー入力を拒否する。暗号処理は TLS に任せ、内側に別の署名や暗号化を指定した要求は拒否する。

[イベントの配列](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/76c4dd59-7ba0-445d-a03c-885212ab80f6) は上限 255 個。1 個 7 バイト以内の対応形式から、ヘッダーを含む上限は 1,789 バイトとなる。分割受信を考慮し、最短 3 バイトの同期が次のパケットを待たずに届くようにした。全イベントの種類、フラグ、長さを先に確認してから [スキャンコード](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/089d362b-31eb-4a1a-b6fa-92fe61bb5dbf)、[Unicode](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/e7b13e98-d800-42bb-9a1d-6948537d2317)、[ポインター](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/16a96ded-b3d3-4468-b993-9c7a51297510)、[ロック状態の同期](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/26d44af0-7eb2-4e7d-8a94-c05b9fa4a98e) を既存の入力処理に渡す。追加ボタン、相対移動、QoE 時刻の機能は広告しない。入力頻度上限、接続コード照合、IME、操作欄とゲストへの振り分けは両形式で共通。入力された値はログに残さない。

### RDP の Fast-Path 画像更新

2026-12-28 確認。MS-RDPBCGR 63.0 の [一般機能](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/41dc6845-07dc-4af6-bc14-d8281acd4877) をサーバーから通知し、Confirm Active でクライアントが返した 2 つのフラグを個別に確認する。`FASTPATH_OUTPUT_SUPPORTED` なら [TS_FP_UPDATE_PDU](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/68b5ee54-d0d5-4d65-8d81-e1c4025f7597) に [単一の更新](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/a1c4caa8-00ed-45bb-a06e-5177473766d3) を収める。[ビットマップの更新データ](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/0ae3c114-1439-4465-8d3f-6585227eff7d) は低速パスと共有し、1 パケットの更新データは最大 14 KiB。バルク圧縮と分割は使わない。ヘッダーの形式は入力の形式と独立。TLS、再描画、出力停止時の最新画面の保持は共通とした。

`NO_BITMAP_COMPRESSION_HDR` かつ RLE を使えるクライアントには、圧縮した [TS_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/84a3d4d2-5523-4e49-9a48-33952c559485) だけに 0x0401 を指定し、8 バイトのヘッダーを除く。対応の通知がなければ従来の形式を選ぶ。圧縮しても小さくならない場合は、従来どおり無圧縮を使う。

## Winsock 2 のセッション内 UDP

2026-12-28 に確認。日本語版 Windows 11 26H2 に向けて、まず版固有の数値を使わない試験を行う。実装は [ゲスト側の境界](../src/winsock.h) と [セッションの仲介](../src/loopback.h) に分けた。

- [WSAStartup](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsastartup) と [WSACleanup](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsacleanup) の参照数はプロセスごとに持つ。[WSADATA](https://learn.microsoft.com/en-us/windows/win32/api/winsock/ns-winsock-wsadata) は 64 ビット Windows 用。説明は自作実装の名前を返す。版 1.x は未対応。[スレッド別のエラー](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsagetlasterror) は TEB に保存する。
- [socket](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-socket)、[bind](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-bind)、[connect](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-connect) は Windows のアドレスとポートを明示的に変換する。仮想インターフェイスは 127.0.0.1 だけ。バインド時の 0.0.0.0 はそのセッションの全インターフェイスを指す。外部宛ては仲介側が拒否し、Linux のソケットや DNS を利用しない。セッション共有の上限は 32 個で、プロセス終了時に解放する。別プロセスの番号、失効した番号、上位ビットを追加した番号を受理しない。
- [sendto](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-sendto) と [recvfrom](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-recvfrom) の 1 データグラムは最大 4096 バイト、1 ソケットの受信待ちは 8 件かつ合計 4096 バイトまで。宛先がない、受信元が接続先と異なる、受信キューが満杯の場合は配送を破棄する。ICMP エラー通知は未対応。サイズ不足では先頭をコピーして 10040 を返し、通常読み取りでは残りを破棄する。MSG_PEEK はデータを残す。
- [ioctlsocket](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-ioctlsocket) の FIONBIO と FIONREAD に対応する。読み取り待ちではゲストスレッドだけを止め、既存の待機集合に条件を加える。受信、クローズ、最終解放後に命令を再開し、同じハンドルを再検証する。IPv6、外部経路、重複 I/O、UDP のエラー配送、認証済みの顧客ごとのネットワーク隔離は未検証。

## セッション内の Winsock ストリーム

2026-12-28、[listen](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-listen)、[accept](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-accept)、[connect](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-connect) を確認した。[仲介プロセス](../src/netstream.h) で 127.0.0.1 のストリームを対応付ける。待受中のキューと接続後の受信バッファーは独立している。受け取りを待つ側の番号は accept が返すまで使用不可。UDP と TCP のポート番号の割り当ては分離する。

- [send](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-send) は受信側の空きに応じて部分転送し、[recv](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-recv) は送信時の区切りを保たずに読み出す。受信側が読み出すと書き込みを再開する。ブロック中も別のゲストスレッドは実行できる。
- [shutdown](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-shutdown) の SD_SEND 後は未読分の次に EOF を返す。逆向きの転送は続けられる。[closesocket](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket) では相手への参照を消し、未受け取りの接続も回収する。待受側終了後も受領済みの接続は独立して残る。
- 1 セッションのソケットは UDP と共有で計 32 個。接続キューは最大 8 件。1 方向 4096 バイトで、あふれる場合には呼び出し元が残りを送信する。実際のネットワークへの経路、パケットの再送、輻輳制御、TIME_WAIT、外部からの TCP 接続は実装しない範囲に残る。ゲストの localhost と Linux の localhost は分離されている。

## Winsock のホスト名と IPv4 表記

2026-12-28、対象は Windows 11 26H2 の x64 と ARM64。[gethostname](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-gethostname) と [GetHostNameW](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-gethostnamew) もコンピューター名 API と同じ仮想ボリュームの識別子から名前を作る。起動元の環境変数、ホスト名、名前解決設定は参照しない。

- [getaddrinfo](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getaddrinfo) と [GetAddrInfoW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getaddrinfow) は十進ポート、IPv4 の数値表記、localhost と同じセッションのコンピューター名を扱う。[ADDRINFOW](https://learn.microsoft.com/en-us/windows/win32/api/ws2def/ns-ws2def-addrinfow) は 48 バイト。アドレスと正規名を同じゲスト割り当てに置き、[FreeAddrInfoW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-freeaddrinfow) で種類を検証後に一括解放する。未知の名前の照会を外部へ転送しない。
- [InetPtonW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-inetptonw)、[InetNtopW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-inetntopw)、[GetNameInfoW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getnameinfow) は境界を検証して IPv4 の 4 オクテットとポートを変換する。サービス名のデータベース、IPv6、DNS サフィックス検索、複数アドレス、国際化ドメイン名は未対応。

## IP Helper とセッション内の経路

Windows 11 26H2 の x64 と ARM64 を対象に 2026-12-28 に確認した。初版では 127.0.0.1/32 を列挙した。IPv6 対応は後述。これは InchikiBox 固有の構成で、ホストの経路表や DNS 設定は読み取らない。マルチキャスト、デフォルト経路、アダプター追加、アドレス変更通知は未実装。

- [GetAdaptersAddresses](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getadaptersaddresses) の長さは Windows 64 ビットの [アダプター](https://learn.microsoft.com/en-us/windows/win32/api/iptypes/ns-iptypes-ip_adapter_addresses_lh)、[ユニキャスト](https://learn.microsoft.com/en-us/windows/win32/api/iptypes/ns-iptypes-ip_adapter_unicast_address_lh)、[プレフィックス](https://learn.microsoft.com/en-us/windows/win32/api/iptypes/ns-iptypes-ip_adapter_prefix_xp) と指定された文字列、アドレスから算出する。リンク先もすべて同じゲスト出力バッファー内に置く。
- [GetIpAddrTable](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getipaddrtable)、[GetNetworkParams](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getnetworkparams)、[GetBestInterface](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getbestinterface) で同じ識別子、アドレスや内部名を使う。[NET_LUID](https://learn.microsoft.com/en-us/windows/win32/api/ifdef/ns-ifdef-net_luid_lh) と [GUID](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-convertinterfaceluidtoguid) はゲストの名前空間で生成する。
- [GetNetworkConnectivityHint](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getnetworkconnectivityhint) と[インターフェイス別照会](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getnetworkconnectivityhintforinterface) では、他の機器に接続する回線がないため [None](https://learn.microsoft.com/en-us/windows/win32/api/nldef/ne-nldef-nl_network_connectivity_level_hint) を報告する。将来接続を追加する際は、経路と接続状態の更新が必要になる。

## セッションの DNS キャッシュ

Windows 11 26H2、2026-12-28 確認。Windows の [DNS クライアントの動作](https://learn.microsoft.com/en-us/windows-server/networking/dns/queries-lookups)、[DnsQuery_W](https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsquery_w)、[DNS の照会オプション](https://learn.microsoft.com/en-us/windows/win32/dns/dns-constants)、[DNS_RECORDW](https://learn.microsoft.com/en-us/windows/win32/api/windnsdef/ns-windnsdef-dns_recordw) を参照。

- ゲストは文字列と要求種別を渡す。仲介側はサイズ、文字、ラベル長を再検査し、セッション専用のキャッシュを単調時計で更新する。応答には種類、残り秒数、名前の番号だけを含める。Winsock の名前検索も同じ照会を行う。外部の DNS、ホストの設定ファイル、環境変数は使用しない。
- 対象は localhost と内部名の A、および 127.0.0.1 の PTR。TTL 60 秒は本実装の方針。既知の名前で対象の型がない場合は 9501、[予約済みの .invalid](https://www.rfc-editor.org/rfc/rfc6761.html#section-6.4) は 9003、外部サーバーが必要な場合は 9852 とする。IDN、動的更新、複数レコード、上流への送信は未対応。
- レコードには [DnsFree](https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsfree) を使う。ゲストがリンク先を書き換えても解放時にたどらない。[DnsQueryConfig](https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsqueryconfig) で割り当てた構成情報は LocalFree で解放する。ホストとドメインの名前と空の IPv4 サーバー一覧を扱う。
- サービス名の登録や開始は独立して試験する。API を呼び出せたことから SCM の稼働状態は導出しない。

## 複数サービスを同じ Windows PE で実行する

2026-12-28、Windows 11 26H2 の x64 と ARM64 を対象とする。[サービスプログラム](https://learn.microsoft.com/en-us/windows/win32/services/service-programs) の共有プロセス形式に合わせ、アプリごとのセッションで 1 本のホスト PE に最大 4 件を登録する。`--service-group` の引数は許可する名前と 2 本の PE。実行許可の追加、削除、ホスト資源や実在の SCM へのアクセスは認めない。

- [最初の起動](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew) で待機中のホストを解放する。[StartServiceCtrlDispatcherW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatcherw) では大文字小文字を同一視して登録表を照合し、指定されたサービスの [ServiceMain](https://learn.microsoft.com/en-us/windows/win32/services/service-servicemain-function) を個別のゲストスレッドで呼ぶ。
- [制御ハンドラー](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexw)、コンテキスト、[報告された状態](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-setservicestatus) を個別に保持する。[QueryServiceStatusEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) の実行中 PID は同じ仮想プロセスを示す。[ControlService](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlservice) の照会と停止を主スレッドで受け、最後のサービスの終了を待って呼び出し元に戻る。
- セッション内で各項目の起動は 1 回まで。再起動、遅延起動、依存関係の解決、追加の起動引数、複数のサービスホストは未実装。実行時の状態やサービスの登録は永続化しない。単独の `--service` と `--driver-service` の処理を維持する。

## WinHTTP のセッションとプロキシ

2026-12-28、Windows 11 26H2 を対象に [WinHttpOpen](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpopen)、[WinHttpSetTimeouts](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpsettimeouts)、[WinHttpQueryOption](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpqueryoption) を確認した。同期ハンドルはプロセスごとに最大 16 個。閉じると情報を消去し、同じスロットを再利用しても古いハンドルは受け付けない。

- [WinHttpCrackUrl](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpcrackurl) の [URL_COMPONENTS](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/ns-winhttp-url_components) を 104 バイトで扱う。HTTP と HTTPS について UTF-16 の範囲を返す方法と部品ごとのコピーに対応。IPv6 リテラル、エスケープ変換は未対応。
- [ユーザー設定](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpgetieproxyconfigforcurrentuser) は当該セッションの仮想 HKCU の Internet Settings だけから読む。ProxyEnable、ProxyServer、ProxyOverride、AutoConfigURL を扱う。設定が存在しないときは 2。返却文字列の所有者はゲストで、GlobalFree で解放する。回線ごとのバイナリ設定、ポリシー、実在するブラウザーとの同期には未対応。
- [自動検出](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpdetectautoproxyconfigurl) は DHCP リースのない仮想ネットワークを前提に、指定があればセッション内で wpad を照会する。検出できなければ [12180](https://learn.microsoft.com/en-us/windows/win32/winhttp/error-messages)。[WinHttpGetProxyForUrl](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpgetproxyforurl) は設定と URL を検査する。PAC の取得・実行は非対応のためエラー 50 とし、暗黙の直接接続はしない。

## ネットワークサービス用 Windows PE

Windows 11 26H2 を対象とし、2026-12-28 に [DNS Client](https://learn.microsoft.com/en-us/windows-server/networking/dns/queries-lookups)、[IP アドレス表](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getipaddrtable)、[接続状態](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getnetworkconnectivityhint)、[WinHTTP 自動検出](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpdetectautoproxyconfigurl)、[状態遷移](https://learn.microsoft.com/en-us/windows/win32/services/service-status-transitions) を確認した。専用プロファイルの役割分担と内部通信は独自の設計であり、Windows 内部のサービス間プロトコルとの互換性は意図しない。

- [仲介プロセス](../src/networkhost.h) は事前に指定された 2 本の PE を別の隔離プロセスに置く。サービスホストが各機能の依存先を調べ、実行中と報告し、要求受信状態になってからアプリの起動を許す。無関係なホストや起動失敗時には利用側を開始しない。アプリの SCM 権限は照会に限る。
- [ゲスト用の内部 DLL](../src/serviceport.h) は自作の受信と完了の 2 操作。サービス側の登録済みハンドルとスレッドを照合する。クライアントの同期照会は 1 件までで、ASCII の名前と固定長の値だけを渡す。応答の番号と範囲を確認する。IPC の上限は他のモードと同じ。アプリ終了時は起動順の逆に停止し、各応答と停止状態の両方を待つ。
- [コード](../guest/network) は照会に応じて処理し、待ち時間は仲介側でブロックする。ゲストから DNS のレコードと TTL、IPv4 の経路、アダプターの接続状態、WPAD 候補の有無を計算する。サービスが自分の API を呼んだ場合は基礎データを返し、同じキューに再帰しない。ネットワークは同じセッションのループバックに限定する。
- DNS の正の応答はサービスで最大 8 件、利用側で最大 3 件をキャッシュする。残り時間の端数を考慮し、利用側では 1 秒早く失効させる。明示的なフラグを伴う照会は必ずサービスに渡す。未知のアプリを実行できる隔離保証や DNS の外部送信権限は追加していない。

## Windows Installer のレコード

2026-12-28、Windows 11 26H2 向け。[MsiCreateRecord](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msicreaterecord) の戻り値は両 ISA で 32 ビット。フィールド 0 は [MsiFormatRecordW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiformatrecordw) の書式用で、フィールド数に含めない。インストールハンドルなしの番号による置換を扱う。プロパティ、コンポーネント、ファイルの展開は未実装。

- [整数](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetinteger)、[文字列](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetstringw)、NULL を区別する。[返却文字数](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordgetstringw) は終端を含めない。A 系は仮想環境の CP932 を使用する。
- 空フィールドのための領域を先に確保しない。プロセスあたり 64 ハンドル、値のあるフィールド 256 件、文字列は 1 件 4096、全体 32768 UTF-16 コード単位を上限とした。明示的に [ハンドルを閉じる](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiclosehandle) ときは作成したスレッドを照合する。使い終えた番号は再発行しない。

### MSI データベースと読み取り専用の照会

2026-12-28 確認。対象は Windows 11 26H2 の Windows Installer API。パッケージを解析するのはセッションのゲスト実行プロセスに限定する。仲介側は仮想ディスクの通常ファイルだけを共有読み取りで開いて位置指定で読み、最後に閉じる。名前の解決からファイルの終端判定まで既存の仲介を通し、デバイス名、UNC、ホストのパスに切り替えない。

- [MS-CFB のヘッダー](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/05060311-bfce-4b12-874d-71fd4ce63aea)の第 3 版と第 4 版、[ディレクトリ](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/60fe8611-66c3-496b-b70d-a504c94c9ace)、[Mini FAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/c5d235f7-b73c-4ec5-bf8d-5c08306cd023) に従い、512 / 4096 バイトの通常セクターと 64 バイトのミニセクターを分けた。ディレクトリはルート直下だけ受け入れる。循環、重複、範囲外、未参照の生きた項目、順序違反があればハンドルを作らない。全体 32 KiB、FAT 1 セクター、最大 64 項目に制限。末尾の部分セクター、一般の Unicode 照合、サブストレージ、外部 DIFAT は対象外。
- [Windows Installer のストリーム制約](https://learn.microsoft.com/en-us/windows/win32/msi/ole-limitations-on-streams)、[列定義](https://learn.microsoft.com/en-us/windows/win32/msi/column-definition-format)、[Property 表](https://learn.microsoft.com/en-us/windows/win32/msi/property-table) を読んだ。公開 API 仕様だけで決まらない圧縮名、列の格納順と整数の符号表現は [公開形式の解説](https://github.com/jkroepke/msi-builder/wiki/MSI-Specification) を仮説として自作データで検証する。`_StringPool`、`_StringData`、`_Tables`、`_Columns` を検査し、不正な参照、重複名、重複主キー、必須項目の NULL を拒否。16 ビットの文字列番号、CP932、UTF-8、ページ 0 または 1252 の ASCII 範囲を扱う。最大 32 表、各 32 列、512 行。バイナリ列、変換、パッチ、書き換えは未対応。
- [MsiOpenDatabaseW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopendatabasew) は読み取り専用で最大 2 個のスナップショットを保持する。[ビュー作成](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseopenvieww) では [SQL](https://learn.microsoft.com/en-us/windows/win32/msi/sql-syntax) の単一表 SELECT、列リスト、等値条件 1 個を解析する。[実行](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewexecute) 時点で引数値を保存し、[取得](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewfetch) ごとに独立したレコードを作る。[列情報](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgetcolumninfo)、[主キー](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabasegetprimarykeysw) の取得も同じ表定義を使う。末尾は 259、未対応の構文は 1615、不正なデータベースは 1620。書き込みモードとサイズ超過は 50。MSI の実行シーケンスはこの経路からは呼び出さない。

### スレッドごとの COM 初期化

2026-12-28 確認。Windows 11 26H2 向け。[MsiOpenPackageExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenpackageexw) の前提として、呼び出し元スレッドの COM 初期化を用意した。[CoInitialize](https://learn.microsoft.com/en-us/windows/win32/api/objbase/nf-objbase-coinitialize) と [CoInitializeEx](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-coinitializeex) の成功回数はゲストスレッドごとに記録。S_FALSE も回数に含み、方式が異なる RPC_E_CHANGED_MODE では増やさない。[CoUninitialize](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-couninitialize) で回数を戻す。[CoGetApartmentType](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cogetapartmenttype) は最初の STA、別の STA、明示的な MTA、プロセス内 MTA への[暗黙の参加](https://learn.microsoft.com/en-us/windows/win32/api/objidlbase/ne-objidlbase-apttypequalifier)を区別する。終了済みのスレッドは数えない。COM クラスの起動、プロキシ、マーシャリング、NTA、COM 用メッセージの配送は未対応。

### MSI の概要情報、プロパティ、条件式

2026-12-28 確認。Windows 11 26H2 の Windows Installer 5.0 に対する部分実装。[MS-OLEPS の PropertySetStream](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-oleps/6e65d6fa-6044-4e23-ae71-d65d1e3b1249) と [SummaryInformation](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-oleps/3f9119dc-faa2-4bb9-af95-5cf128fa5fbd) に従い、1 セットのストリームから [MSI で使う型と番号](https://learn.microsoft.com/en-us/windows/win32/msi/summary-information-stream-property-set)を読む。VT_I2、VT_I4、VT_LPSTR、VT_FILETIME を区別する。プロパティの重複、オフセットの重複、終端欠落、領域外は失敗。概要情報の取得ではデータベースと同じスナップショットを参照する。

[MsiOpenPackageExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenpackageexw) で COM の初期化と[必須プロパティ](https://learn.microsoft.com/en-us/windows/win32/msi/required-properties)、[必要な概要情報](https://learn.microsoft.com/en-us/windows/win32/msi/summary-property-descriptions) を検査する。開いたセッションは最大 2 個。各セッションは独立した 128 項目、UTF-16 8192 単位の表を持つ。[変更と削除](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetpropertyw) はその表だけを更新し、[MsiGetActiveDatabase](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetactivedatabase) で取得する元の表は変更しない。参照 PE は MSIOPENPACKAGEFLAGS_IGNOREMACHINESTATE を指定する。

[条件式の文法](https://learn.microsoft.com/en-us/windows/win32/msi/conditional-statement-syntax) のプロパティ、整数、引用符付き文字列、通常の比較、ASCII での大文字小文字を区別しない比較、括弧と論理演算子を実装。深さは 24 以下に制限した。値なしは 2、不正な式と未実装の部分文字列演算や機能状態の参照は 3。[書式展開](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiformatrecordw) は数値フィールドと単純なプロパティ名に対応する。コスト計算、機能選択、製品の登録や既存製品の検出をこの試験だけで判定しない。

[試験用 MSI の生成](../tools/author-msi) は、独自の[オーサリングツール](../tests/msipkg/author.c) をホストでビルドし、各 CPU 用に 1 個ずつ作る。自作の表 8 個、外部ファイルの定義 2 件と実行順を収録。[テンプレート](https://learn.microsoft.com/en-us/windows/win32/msi/template-summary) は `x64;1041` または `Arm64;1041` で、権限昇格不要かつ非圧縮の[ワードカウント](https://learn.microsoft.com/en-us/windows/win32/msi/word-count-summary) は 8。[試験本体](../tools/msipkg-probe) に同じバイト列を埋め込み、各ホストで [MSI の SHA-256](../tests/msipkg/PACKAGES.sha256) も独立に照合する。

### 非圧縮 MSI のファイル展開

2026-12-28 確認。Windows 11 26H2、Windows Installer 5.0 用の限定実装。起動元が `--system-services` を指定した場合に限り、自作の共有サービスホストに msiserver 用の 5 番目のスレッドを加える。通常のサービスグループと `--network-services` の上限は 4 件のまま。自作 PE は Windows の COM と Installer API で初期化してから実行中の状態を報告し、受信準備の完了を仲介側に通知する。このホストはシステム全体のサービスマネージャーではなく、1 セッションだけで有効。

- [MsiInstallProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallproductw) がセッション内のパッケージ名と [TARGETDIR](https://learn.microsoft.com/en-us/windows/win32/msi/targetdir) を送る。指定できるコマンドラインはこのプロパティ 1 個に限る。省略時の配置先は仮想ドライブの公開ルート `C:\Inchiki`。ポインターは渡さない。専用の受信待ちが存在しなければ 1601。
- サービス側でパッケージを開き [MsiDoActionW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidoactionw) の [INSTALL](https://learn.microsoft.com/en-us/windows/win32/msi/install-action) を処理する。読み取り専用セッションからの要求は拒否。クライアントの ISA と言語に対応する対象、非圧縮で昇格不要の媒体 1 個、[InstallExecuteSequence](https://learn.microsoft.com/en-us/windows/win32/msi/installexecutesequence-table) の 7 アクションと順序を検査する。任意のカスタムアクション、未対応の表、サービスやドライバーの登録があれば実行しない。
- [FileCost](https://learn.microsoft.com/en-us/windows/win32/msi/filecost-action) と [CostFinalize](https://learn.microsoft.com/en-us/windows/win32/msi/costfinalize-action) の段階で [Feature](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[FeatureComponents](https://learn.microsoft.com/en-us/windows/win32/msi/featurecomponents-table)、[Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table) のレベルや条件を考慮する。[Directory](https://learn.microsoft.com/en-us/windows/win32/msi/directory-table) からソースと宛先を独立に解決し、[File](https://learn.microsoft.com/en-us/windows/win32/msi/file-table) と [Media](https://learn.microsoft.com/en-us/windows/win32/msi/media-table) から順序とサイズを得る。親が循環する場合やセッションの外に出る名前は拒否する。
- [InstallFiles](https://learn.microsoft.com/en-us/windows/win32/msi/installfiles-action) の内容は新規のディレクトリとファイルに限定した。[仲介処理](../src/deployfiles.h) はサービス用のパイプ、要求番号、状態を照合し、検査段階と [InstallFinalize](https://learn.microsoft.com/en-us/windows/win32/msi/installfinalize-action) の反映段階でパス、共有権、空き容量、衝突を再検査する。失敗時は仮の項目を除去し、データ、ファイル ID、通知には触れない。反映後の同じ番号による再実行を拒否する。
- この範囲は製品登録を行わないファイル配置用パッケージに限る。既存ファイルの置換、修復、削除、製品キャッシュ、CAB、混在するインストール順、ユーザー操作画面、Windows サービスの永続登録は別課題。ディスクのファイル数、容量、命令と仲介通信の上限は拡大していない。

### 大きな MSI の読み取り専用媒体

2026-12-28。[読み取り仲介](../src/media.h) は全ワーカーを起動してから、起動者が指定した 1 個のファイルを読み取り専用で開く。各パス成分でシンボリックリンクと親への移動を拒否する。所有者、通常ファイル、0400、リンク数 1、標準入出力との別名、共有ロック、サイズ（1,536 バイト～256 MiB の 512 バイト単位）を検査する。ロックは協調的な仕組みであり、ホスト管理者による変更や真正性を保証しない。実行中はホスト側で交換・書き換えをしない。媒体ごとに専用のセッションを使う。

ゲストの [概要情報 API](../src/msimedia.h) が認識する名前は `D:\Package.msi` のみ。ワーカーから渡す値はオフセットと長さで、Linux パスも fd も渡さない。ブローカーは媒体 fd に限り `pread64` を許し、書き込み系と通常 read の拒否を seccomp 設定後に自己試験する。1 回 4,096 バイトまで。IPC の 65,536 単位と 32 MiB のプロセス上限を維持し、読み出し長に 1 を足して課金する。媒体は同一セッション内の全ワーカーが読めるため、秘密情報や他の利用者の資産を混ぜない。

[範囲読み取り](../src/cfbcursor.h) は MS-CFB v3/v4 の [DIFAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/0afa4e43-b18f-432a-9917-4f276eca7a73)、FAT、ディレクトリ、MiniFAT とミニストリームをたどる。参照済みの領域の重複、範囲、終端、親子の順序を検査し、指定ストリームに触れない本体領域の整合性や署名は判定しない。1 回の照会で最大 49,152 単位・2,048 回に制限。[MS-CFB 2.6.4](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/d30e462c-5f8a-435b-9c4c-cc0b9ea89956) は全ノードを黒にできる。実際に深さ 58 を観測したため、平衡を仮定せず、厳密な上下限と消費予算で停止を保証する。[Codepage Summary](https://learn.microsoft.com/en-us/windows/win32/msi/codepage-summary) と [MS-UCODEREF](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-ucoderef/28fefe92-d66c-4b03-90a9-97b473223d43) に従い Windows-1252 の 0xA0～FF も UTF-16 へ変換する。自作データで深さ 60、循環、256 MiB 相当の疎な入力と最終セクタのディレクトリ、異常な FAT・DIFAT、途中の読み取り失敗、文字の変換を検査する。

### 最小構成とオプションの作業領域

2026-12-28。`allocate_worker` は必須のモジュール枠を最初に予約し、ビットマップ領域と MSI データベースのマッピングを分離した。媒体用の読み取り領域は媒体を指定した場合だけ予約する。追加領域の確保に失敗した場合は、使う API でメモリ不足を返し、該当領域を必要としない DLL の起動を妨げない。すべて fork 後、seccomp 前の非実行匿名マッピングである。大きい媒体のディレクトリはワーカー内に最大 128 件を保持し、エントリ ID が完全に一致する場合だけ再利用する。

### MSI の大きな文字列プールと列定義

2026-12-28。`D:\Package.msi` への [MsiOpenDatabaseW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopendatabasew) と [MsiOpenPackageExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenpackageexw) の読み取り専用・制限付きセッションを実装した。[カタログ](../src/msicatalog.h) はワーカーごとに 1 個保持し、媒体を持たない場合は確保しない。ハンドルの閉鎖後も発行済みのビューとレコードが別々に有効であることを検査する。各セッションへのプロパティ変更はそのセッション内に限る。

- [_Tables](https://learn.microsoft.com/en-us/windows/win32/msi/-tables-table) と [_Columns](https://learn.microsoft.com/en-us/windows/win32/msi/-columns-table) から列の順序、型、幅、キーを確定する。[Upgrade](https://learn.microsoft.com/en-us/windows/win32/msi/upgrade-table) のように複合キーに NULL 許容列がある。必須キー列を 1 つ以上要求し、重複判定は全キー列で行う。オブジェクト型は定義のみ認識し、表の読み出しは 50 とする。
- `_StringPool` で全長と参照範囲を検査し、`_StringData` の通常セクタ列を末尾まで検査する。文字列の内容は名前と対象の表から参照された分だけ読み出す。重複 ID、列の制約違反、誤った終端、範囲外の文字列を拒否する。文字列 ID は 2 バイト、4,096 枠、テーブル 64 件、1 表は 32 列・512 行まで。参照していないテーブルのデータと圧縮ペイロードには触れない。
- [Property](https://learn.microsoft.com/en-us/windows/win32/msi/property-table) の SQL でリテラルを比較するときは、その表の文字列を取得後に ID を確定する。表は全行の制約が通ってからビューに公開する。ステージング中に失敗した場合は同じエラーを返し続ける。媒体からの通常セッション、書き込み、実行アクションはこの経路では未対応。

### 埋め込みストリームと CAB

2026-12-28。[仮想表 _Streams](https://learn.microsoft.com/en-us/windows/win32/msi/-streams-table) の Name に完全一致するリテラルまたはパラメーターを渡し、Data、Name の射影を取得する。[ストリーム処理](../src/msistream.h) はフィールドごとに [サイズ](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecorddatasize) と現在位置を管理する。[MsiRecordReadStream](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordreadstream) の NULL 出力は残量だけを返し、通常の読み取りでは実際のバイト数だけ前進する。末尾で 0 バイトを返す。[MsiRecordSetStreamW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordsetstreamw) に NULL パスを指定すると先頭に戻る。ファイル指定では仮想ボリューム内のファイルを 8 KiB まで複製する。

ワーカーごとにローカルと外部媒体で各 4 ストリームまで。通常のレコード読み取りは 1 回 32 KiB、外部媒体への累積予算は他の照会と共通。DB、パラメーターレコード、ビューを閉じても既に取得済みの行は有効。書き戻し、列挙、外部媒体へのパス連結はサポートしない。

[自作の圧縮媒体](../tests/msicab/content.h) は [MS-CAB v20110304](https://download.microsoft.com/download/4/D/A/4DA14F27-B4EF-4170-A6E6-5B1EF85B1BAA/%5BMS-CAB%5D.pdf) の形式 1.3。2 つのテキストを [順序と File キー](https://learn.microsoft.com/en-us/windows/win32/msi/ordering-file-sequence-numbers-in-a-cabinet-file-table-and-media-table) に合わせ、[MS-MCI](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-mci/3048c471-f739-4d30-bcb3-a962cfe84a69) の CK と [RFC 1951](https://www.rfc-editor.org/rfc/rfc1951.html) の固定符号で格納する。`tools/msicab-probe` は `tools/author-msi --cabinet` の結果を使う。非圧縮用と異なるパッケージ ID とハッシュである。

### 圧縮ファイルの配置

2026-12-28。上記の CAB 1.3、MS-MCI と RFC 1951 に沿って、[復号器](../src/mszip.h) では非圧縮、固定・動的 Huffman、ブロック間の 32 KiB の履歴を扱う。長さ、距離、終端、過剰な符号、残りの入力・出力量を検査する。[CAB リーダー](../src/cabinet.h) は単一フォルダーの非分割形式に限定し、予約領域、各ブロックの範囲、指定されたチェックサムを検査する。チェックサムを提供元の認証には使わない。

[インストーラー](../src/msicabinet.h) は小規模なユーザー単位の圧縮 MSI に対応。`File.Sequence` の順に識別子・件数・長さを完全一致で照合し、出力先は MSI のディレクトリ表とファイル表から決定する。CAB 内の名前はパスとして扱わない。展開用メモリは `--system-services` のサービス側ワーカーだけに確保する。全ブロック検査後に、ディレクトリとファイルを 1 メッセージで仲介プロセスへ渡す。[仲介側](../src/deployfiles.h) が宛先の正規化、長さ、空き容量、権限、既存ファイルとの衝突を再検査し、新規作成だけをまとめて反映する。既存のメッセージサイズに収まらない要求は失敗する。

### 読み取り専用媒体からの導入

2026-12-28。[MsiInstallProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallproductw) と A 版から `D:\Package.msi` を指定すると、[サービス側のインストーラー](../src/msiaction.h) が起動時に指定した媒体を開く。依頼を処理中のインストーラースレッドだけが媒体の通常セッションを開ける。他のスレッドでは従前どおり参照専用セッションに限定する。媒体上の未圧縮ファイルや隣接パスを開く処理はない。埋め込み CAB と全 8 表の対応範囲を満たす製品だけを扱う。

[Template Summary](https://learn.microsoft.com/en-us/windows/win32/msi/template-summary) の CPU と言語を分けて調べる。現在は要求元 PE の ISA と一致する x64、Arm64 と、ProductLanguage に一致する単一の英語 1033、日本語 1041 に限定する。[実行結果](https://learn.microsoft.com/en-us/windows/win32/msi/error-codes) で CPU 範囲外の 1633 と言語範囲外の 1623 を区別する。Windows on Arm の x64 パッケージや多言語変換を網羅した判定ではない。[Word Count](https://learn.microsoft.com/en-us/windows/win32/msi/word-count-summary) で昇格が不要とされていないもの、未知のアクションや表は 50 で拒否する。

### 大容量の埋め込み CAB の検査

2026-12-28。`--check-msi-media FILE` は 1 本の自作 PE で読み取り専用の MSI を検査するための起動設定。ゲストが最初に概要、DB、パッケージを開くときに適用する。通常の `--msi-media` はメタデータの照会で展開しない。インストールのアクションとは分離した。

- [仲介側](../src/media.h) は既存の読み取り専用 FD だけを使用。通常の照会予算は維持し、検査用の受信は別に最大 64 KiB/回、累計 72 MiB、8,192 回まで。1 要求ごとの IPC 課金もある。媒体外、別プロセス、予算超過は拒否する。
- [順次読み取り](../src/cfbsweep.h) は [MS-CFB](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/53989ce4-7b05-4f8d-829b-d08d6148375b) の FAT を 2 セクターだけキャッシュし、連続区間をまとめる。メタデータと同じ占有ビットマップで交差、循環、FAT 自体の割り当て、最終セクターを検査する。ランダムアクセス用の先頭 2,048 セクターの上限は維持する。
- [検査側](../src/msicabinet.h) は単一 CAB、1 フォルダー、16 行以内の File 表に対応。File キーと順序、サイズ、MS-CAB 1.3 の各チェックサム、最後のブロックまでの復号結果を照合する。展開後 256 MiB まで。全内容をメモリに載せず、検査を通ったブロックも破棄する。圧縮の破損を検出しても発行者の真正性やコードの安全性は判定できない。
- [MSZIP](../src/mszip.h) では [RFC 1951 3.2.5](https://www.rfc-editor.org/rfc/rfc1951.html#section-3.2.5) の符号長、追加ビット数から、長さと距離の組を最大 48 ビットで読める。末尾は実在するバイトだけ読み、最終ビット位置を検査する。ホスト ISA 固有命令の要件は増やしていない。

### 読み取り専用のインストール領域

2026-12-28。`--package-mib` を選んだスコープ付きボリュームに限り、通常の書き込み容量と別に 4〜256 MiB（2 のべき乗）を予約する。[状態ファイル](../src/state.h) の末尾を使う。新しいホストパス、記述子、システムコールはない。ボリュームの署名と実際の長さ、所有者、リンク数、排他ロック、両スロットのセッション名を検査する。既存形式のスロットを上書きして拡張する機能はない。

- [サービス側の展開](../src/msicabinet.h) は個々のブロックを検査してから 64 KiB のページに詰める。仲介側が承認した同じ要求番号にだけ逐次転送できる。特別な読み取り予算は、明示的な領域と媒体があり、実行中のインストーラーが依頼を引き受けた場合にだけ使える。
- [仲介処理](../src/installstore.h) は開始時・公開直前に対象パスと全長を再検証し、先頭から順番に完全なページと最後の端数だけを受け取る。累積書き込み上限は選択した容量。出力側は最大 1 MiB 分をまとめる。通常要求は従来どおり 5 秒。大容量転送は 1 MiB または末尾の進捗ごとに無応答 5 秒、要求から最長 30 秒。公開を同期した後、サービスの完了通知を別に 5 秒待つ。プロセスごとの CPU 上限はそのまま。
- 検査途中で失敗した場合は、書いたページを参照するメタデータが存在しない。後の再試行は領域の先頭から上書きする。末尾まで通った要求に限ってボリュームの次の世代に全ファイルをまとめて登録する。[ページ](../src/pkgstore.h) にはボリュームの識別値と通番を含めた CRC-32 を付け、読み取り時に確認する。事故による破損検出用であり、ストレージ管理者による改変は防げない。
- 一つの領域には新規の一括導入 1 件まで。保存済みの範囲は重複も隙間も許さない。ゲストは通常の ReadFile とシークで読める。1 セッションのバックエンド読み出しを 64 MiB までとし、通常の IPC 予算も適用する。変更、削除、名前変更、複写、マッピング、PE としての起動は拒否する。空ファイル、更新、アンインストール、複数製品の共存は今後の課題。

### 製品のインストールと独立したファイル展開

2026-12-28、Windows Installer 5.0 の公開仕様を参照。[ADMIN](https://learn.microsoft.com/en-us/windows/win32/msi/admin-action) の [InstallAdminPackage](https://learn.microsoft.com/en-us/windows/win32/msi/installadminpackage-action) はデータベースの複製、概要の更新、埋め込み CAB の除去を伴う。[通常の実行順序](https://learn.microsoft.com/en-us/windows/win32/msi/installexecutesequence-table) には、[サービスの登録](https://learn.microsoft.com/en-us/windows/win32/msi/installservices-action)、[開始](https://learn.microsoft.com/en-us/windows/win32/msi/startservices-action)、[カスタムアクション](https://learn.microsoft.com/en-us/windows/win32/msi/customaction-table) などがあり得る。単にファイルを得る操作とは結果も権限も異なる。

[専用クライアント](../tests/msistage/client.c) と [専用サービス](../guest/stage/ibservice.def) は私有 API `IbStagePackageFilesW` を使う。通常の `INSTALL` を要求すると従来どおり全体の対応可否を検査する。古いサービスと組み合わせた場合、展開要求から `INSTALL` への移行も禁止する。

- [展開処理](../src/msistage.h) は圧縮された単一媒体の File 行を全件対象とする。Directory の対象名から配置先を組み立て、Component の参照、File 順、CAB のキーと各長さを照合する。機能の選択や機器の操作はない。フォルダーは 16 行以内、所有コンポーネントの検索は 256 行以内。ボリュームの 16 項目の上限は親ディレクトリを含む。
- 仲介側は 64 KiB の 4 ページまでを一度に受け取る。オフセットと受信長は要求元、番号、進捗、総量を調べて決める。ページ間の予約領域は仲介側が計算した CRC で上書きする。両者の間に共有メモリーを置かない。16 ページごとの書き込みと最後の確定まで公開しない規則は同じ。
- 通常のボリュームでは従来の不正な拡張レコードを拒否する。大容量形式を指定した場合だけ専用レコードとして検証する。`07e1cf4b` の両 Linux CI で `tests/dirwalk` の x ケースの診断差を発見し、読み取り条件を修正した。

### スコープ付きボリュームのサービス登録

2026-12-28、日本語版 Windows 11 26H2 向け。Microsoft の [サービス情報](https://learn.microsoft.com/en-us/windows/win32/services/database-of-installed-services)、[アクセス権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights)、[CreateServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew)、[QueryServiceConfigW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfigw)、[構造体](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-query_service_configw)、[DeleteService](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-deleteservice) を参照した。

- `--persistent-service APP.exe SVC.exe` では一つの単独プロセスサービスの名前、表示名、仮想パス、起動区分、エラー処理を [状態ファイル](../src/scstate.h) の世代に保存する。従来の `--service` は起動ごとの設定を保つ。登録できるのは起動元が選んだ PE に限る。停止して最後のハンドルが閉じられたときに削除を確定する。終了時の暗黙のクローズも含む。
- [照会](../src/scconfig.h) では `SERVICE_QUERY_CONFIG` と `SERVICE_QUERY_STATUS` を区別する。仲介側はオフセットを送り、[ゲスト側](../src/services.h) が Win64 の 64 バイトの構造体と末尾の文字列を呼出元のバッファに収める。短い場合は必要サイズとエラー 122 を返し、構造体を書き換えない。`LocalSystem` はゲストでの既定設定。Linux の権限変更や Windows のトークン実装はない。
- [自動開始](../src/scboot.h) は `--boot-service APP.exe SVC.exe` で明示する。保存した自動開始設定と起動元が渡す PE 名の一致が必要。サービスのディスパッチャー接続、ハンドラー登録、停止を受理可能な状態 4 の報告まで APP を開始しない。終了時は停止要求、確認応答、状態 1、プロセス終了を確認する。登録や名前の一致だけでホスト上の実行権を付与しない。開始・終了には各 10 秒の上限がある。
- 既定の照会とシステムサービス併用時の登録情報は読み取り専用。専用の起動モード以外では停止中と応答する。現状はサービス 1 件、通常のエラー処理、手動または自動開始、依存関係とコマンド引数なし。マシン全体のレジストリ、アカウントの認証、遅延開始、障害後の自動再起動、Windows の内部 DB 形式は未実装。

### MSI から単独サービスを導入する場合

2026-12-28、Windows Installer 5.0 向けの限定機能。[ServiceInstall 表](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table)、[Component 表](https://learn.microsoft.com/en-us/windows/win32/msi/component-table)、[InstallServices](https://learn.microsoft.com/en-us/windows/win32/msi/installservices-action)、[StartServices](https://learn.microsoft.com/en-us/windows/win32/msi/startservices-action) を参照。マシン全体に対する操作は、スコープ付きの大容量保存領域を使い起動元が `--install-service` で明示した要求だけに許可する。Linux ホストのシステムサービスを変更する権限はない。

1. インストーラーは実行順序を先に照合する。既存の 8 表に ServiceInstall を加えた 9 表で、Word Count 2、ALLUSERS 1、InstallFiles と InstallFinalize の間に InstallServices がある場合を扱う。カスタムアクションや開始指示のある別の手順をこの扱いに縮めない。
2. [登録処理](../src/msiservices.h) は選ばれたコンポーネントの KeyPath と File の所有者を照合し、配置先ディレクトリと名前を引く。対象は単独のユーザーモードサービス、自動開始、通常のエラー処理、名前と表示名はリテラル。引数、依存関係、ユーザー指定、パスワード、説明は扱わない。
3. [仲介側](../src/deployservice.h) は登録済み・予約済みの名前を拒否し、同じ転送に含まれる新規のファイルだけを登録する。一連のファイルと登録行を同じ世代に保存する。通常のファイル展開専用の起動設定で登録はできない。
4. `--boot-installed-service` は別の明示的な起動。起動元が承認した単一の PE と [登録済みの保存内容](../src/disk.h) のパス、全長、ページ CRC と全バイトを確認する。検査後から送信までの書き換えにも備えて再照合する。保存済みサービス本体は 64 KiB までで、未承認の実行ファイル・DLL、登録だけを根拠にした自動実行、直接の Linux コード実行は許可しない。

### MSI の製品登録と検索

2026-12-28。Windows Installer 5.0 向けの [RegisterProduct](https://learn.microsoft.com/en-us/windows/win32/msi/registerproduct-action)、[UpgradeCode](https://learn.microsoft.com/en-us/windows/win32/msi/upgradecode)、[ARPSYSTEMCOMPONENT](https://learn.microsoft.com/en-us/windows/win32/msi/arpsystemcomponent) を参照した。`--install-service` の限定プロファイルで、InstallServices と InstallFinalize の間に RegisterProduct を持つ、`ALLUSERS=1`、`ARPSYSTEMCOMPONENT=1` の非表示製品を 1 件扱う。再導入、修復、公開用一覧と削除 UI、複数製品、パッチ、ユーザー単位の製品登録には未対応。

ゲスト側で製品、ファミリー、パッケージの GUID と版、言語、表示名、発行者を抽出する。埋め込み CAB を含む原本全体を `C:\Inchiki\Installer\Local.msi` に保存するため、ローカルのデータベースとして再読込可能な 32 KiB までに限定した。サービスの実行ファイル、キャッシュ、製品情報を 1 世代で確定する。仲介側は各フィールドと、今回のバッチで新規作成する読み取り専用キャッシュの長さ、実行ファイルとの区別を再検査する。開いている他のセッションやホストの登録情報を列挙する経路はない。CRC は偶発的な破損の検出用であり、媒体の発行元の認証は別途必要。

[製品一覧](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsw)、[関連製品](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumrelatedproductsw)、[状態](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryproductstatew)、[製品情報](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfow) の A/W 版は自セッションの登録だけを照会する。プロセスを終了しても製品情報を維持し、同じ製品のキャッシュを通常セッションで開くと [Installed](https://learn.microsoft.com/en-us/windows/win32/msi/installed) を設定する。

[FindRelatedProducts](https://learn.microsoft.com/en-us/windows/win32/msi/findrelatedproducts-action) は [Upgrade 表](https://learn.microsoft.com/en-us/windows/win32/msi/upgrade-table)、[版の先頭 3 成分](https://learn.microsoft.com/en-us/windows/win32/msi/productversion)、言語、境界の包含、除外ビット、[SecureCustomProperties](https://learn.microsoft.com/en-us/windows/win32/msi/securecustomproperties) を検査する。16 ビット、32 ビットの両方で未知のフラグを拒否する。全行の検証後に限りセッション内のプロパティを更新する。`--query-msi-media FILE` は 1 本の検査 PE に外部媒体の非制限セッションを許可する。導入用のサービスや追加の書き込み権限は渡さない。`--msi-media` の通常の単独 PE は引き続き制限セッションのみ。ここでの単独アクション試験は製品の導入や旧版削除を伴わない。

### 読み取り専用の HKLM と MSI の AppSearch

2026-12-28。日本語 Windows 11 26H2 26300.10253 の NT 版設定を [target.h](../src/target.h) に集約した。マニフェストによる Win32 の互換表示は機器の版に反映しない。読み取り専用の `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion` に、メジャー番号、マイナー番号、CurrentBuild と CurrentBuildNumber、UBR を格納する。キーの作成時刻は仮想環境の起動時刻。HKCU のキーや保存スロットは消費しない。閉じたハンドル、別プロセス、変更要求、未対応の通知を拒否する。両レジストリビューで OS の版は共通にした。転送対象の可変データや WOW64 の実装は未完。

参照した Win32 API は [RegOpenKeyExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regopenkeyexw)、[RegQueryValueExW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvalueexw)、[RegGetValueW](https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluew)、[アクセス権](https://learn.microsoft.com/en-us/windows/win32/sysinfo/registry-key-security-and-access-rights)、[別ビューへのアクセス](https://learn.microsoft.com/en-us/windows/win32/winprog64/accessing-an-alternate-registry-view)。[自作の版照会](../tests/machinever/client.c) は 64 ビットビューで値の型と長さを確認し、Windows 参照機での値は WMI と PowerShell が返した版で照合する。

Windows Installer 5.0 の [AppSearch](https://learn.microsoft.com/en-us/windows/win32/msi/appsearch-action)、[AppSearch 表](https://learn.microsoft.com/en-us/windows/win32/msi/appsearch-table)、[RegLocator](https://learn.microsoft.com/en-us/windows/win32/msi/reglocator-table)、[DrLocator](https://learn.microsoft.com/en-us/windows/win32/msi/drlocator-table)、[Signature](https://learn.microsoft.com/en-us/windows/win32/msi/signature-table) を参照。HKCU と HKLM の検索を既存の仲介プロセスに通す。DWORD、SZ、EXPAND_SZ、BINARY に応じて文字列を構成し、見つからない値で既存プロパティを上書きしない。ディレクトリは親の示す仮想ディスク上の絶対パスを照会し、存在するときだけ末尾に区切りを付けて返す。ホストのファイル探索、ドライブ全体の再帰、実ファイルの Signature 条件、複数の候補、QWORD、MULTI_SZ の値変換を伴う要求には対応していない。エラー時は同一アクション内の更新を破棄する。

### MSI の実行順と条件

2026-12-28。Windows Installer 5.0 の [MsiSequence](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisequencew)、[MsiDoAction](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidoactionw)、[シーケンス表](https://learn.microsoft.com/en-us/windows/win32/msi/using-a-sequence-table)、[条件式](https://learn.microsoft.com/en-us/windows/win32/msi/conditional-statement-syntax) に基づく。InstallExecuteSequence を数値順で処理する。未指定と 0 の行は無効。負数による終了ダイアログ、同一の正の順番、条件の解析失敗は拒否する。実行条件が偽のときだけその行を飛ばし、未対応のアクションが必要なら順番、名前、種別、状態を記録して停止する。プロパティの値とカスタムアクションの引数は診断に含めない。

[Type 51](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-51) は [Formatted](https://learn.microsoft.com/en-us/windows/win32/msi/formatted) のうちリテラルと単純なプロパティ参照を展開する。UI シーケンスを起動しない方式に限定して [FirstSequence](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-execution-scheduling-options) の付いた 307 を処理する。LaunchConditions は不成立なら 1603。MsiSequence は独立したプロパティ処理のみ。ファイルを公開する処理は従来の導入サービスの INSTALL 内で CostInitialize 以降の全手順を事前検査する。

[VersionNT](https://learn.microsoft.com/en-us/windows/win32/msi/versionnt) と [VersionNT64](https://learn.microsoft.com/en-us/windows/win32/msi/versionnt64) の値は [KB3202260](https://learn.microsoft.com/en-us/troubleshoot/windows-client/application-management/versionnt-value-for-windows-10-server) にある互換表示 603 を暫定採用。同 KB の明示対象は Windows 10 と一部のサーバー版。日本語 Windows 11 26H2 実機での値は未検証のため、自作 MSI の制限セッションで実測するテストを追加した。レジストリのビルド番号 26300 と区別する。

### MSI の即時実行 DLL

Windows Installer 5.0 の [Type 1](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[Binary 表](https://learn.microsoft.com/en-us/windows/win32/msi/binary-table)、[セッション引数](https://learn.microsoft.com/en-us/windows/win32/msi/accessing-the-current-installer-session-from-inside-a-custom-action)、[戻り値](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-return-values)、[セキュリティの注意点](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-security) を参照。2026-12-28。対象は日本語 Windows 11 26H2、26300.10253。実行対象は自作の無害なテストに限定する。

`--msi-action GuestActions --dynamic --peer-dll tests/msidll/x86_64/Actions.dll` はホスト側の明示許可。読み取り専用の媒体とサービス用 PE が必要。サービスのワーカーが隔離開始後、最初のゲスト命令より前に Binary のキーと列を検査し、該当するストリームを読み出す。参照 DLL と長さと全バイトが一致したときだけ、読み出した方を [ゲストのローダー](../src/msiactiondll.h) に渡す。サービス本体からの暗黙のインポート、通常の LoadLibrary からの参照追加、ホストでのネイティブロードを認めない。

独自の実行順処理が 1 または 257 を選ぶと、Source の一致、同じ ISA、転送を伴わない Target のエクスポートを確認する。アタッチ後にゲストの ABI で現在のセッションを渡して命令を実行し、終了時にデタッチする。受け取ったハンドルを閉じる処理、導入処理の再入は制限する。259 による後続アクションの一括省略は未対応。適用中の中断は 1602、未定義の返り値は 1603、実装範囲外の処理は 50 で配置を打ち切る。

現状は媒体一つに対して許可できる DLL は一つ。サービス内の同一プロセスで動くため、DLL の実行権限はサービス用ゲストに及ぶ。製品コードを信頼する根拠にはできない。遅延実行、別アカウント、UI シーケンス、複数 DLL、一般のロールバック動作や副作用の取り消しは未対応。

### MSI の Binary 表と参照の寿命

2026-12-28。Windows Installer 5.0 の [Binary 表](https://learn.microsoft.com/en-us/windows/win32/msi/binary-table)、[列の型](https://learn.microsoft.com/en-us/windows/win32/msi/column-definition-format)、[ストリーム](https://learn.microsoft.com/en-us/windows/win32/msi/-streams-table)、[MsiRecordDataSize](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecorddatasize)、[MsiRecordReadStream](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordreadstream) に基づく。日本語版 Windows 11 26H2 を比較対象とする。

外部媒体の [Binary 表の照会](../src/msibinary.h) と DLL の許可検査は、同じキー検証とストリームの解決を使う。Name が主キー、Data が必須のオブジェクト列の場合だけを扱う。列の型情報は `v0`。行の値 1 はデータが存在することを表す媒体上の印とし、文字列番号には変換しない。Data 自体を比較する条件は未対応。レコードを得る操作に実行権は伴わない。

ストリームは `Binary.` とキーから名前を作る。大きな項目の長さはディレクトリから得るため、本体の全読み込みや完全性検証は伴わない。小さな項目はミニストリームから読む。ワーカーの格納枠は 4 件。レコードと実行済みで取得前の `_Streams` ビューの参照を検査し、空いた枠を再利用する。全て参照中なら 8 を返し、該当行を取得し直せる。レコードの読み取り位置は個別に保持する。

読み取りを終えた後も、検証済みのセクターには所有者がいる。格納枠から追い出した項目を再度開くと、自身のセクターを別名参照と誤判定する不具合があった。そこで、同時に読み出せる 4 件と、検証済みの最大 16 件を別に数える。小さいデータと通常セクターの位置表は排他的に同じ領域を使う。再利用できるのは参照もセクターの予約もない項目だけ。使用済みビットのクリアによる回避は行わない。

### 複数の即時実行 DLL と大きなモジュール

2026-12-28。上の単一 DLL 制限を更新した。Microsoft の [PE/COFF 公開仕様](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) のセクション表、再配置と [Windows Installer 5.0 の DLL](https://learn.microsoft.com/en-us/windows/win32/msi/dynamic-link-libraries) を参照。対象は日本語版 Windows 11 26H2。`--msi-action KEY` と `--peer-dll FILE` はそれぞれ出現順に対応し、最大 4 組。キーの重複、個数違い、暗黙ロード、許可した DLL 同士の依存を拒否する。実行順は MSI の条件とシーケンス番号から決定する。

- プレロード段階だけ、サービス専用のパイプに読み取り権を与える。全参照ファイルの合計と管理情報 256 KiB を上限にし、従来の媒体用通算上限内にも収める。自作の CFB 読み出し処理で最終セクターまで調べ、照合した媒体のバイト列をワーカー内の参照用領域に置く。ブローカーがこの読み取り権を取り消して応答した後に初めて PE を解釈する。再開する IPC 操作はない。
- プロセスごとの仮想空間上限 32 MiB を維持した。通常の小さいモジュールは従来どおり 2 MiB の枠を使う。ヘッダー解析前に信頼する起動側から与えられたファイル長で 2 MiB 単位、最大 8 MiB を割り当てる。末尾の初期化領域や動的 DLL 再ロードのための退避も枠内に限る。入力が小さく未初期化領域だけが極端に大きい場合や、合計の制限を超える組み合わせは拒否する。
- 2 MiB 超の入力は区間の検査後、私有の同じページ内に再配置する。ファイルの並びと仮想区間が両方とも昇順かつ互いに重ならないことを先に検査する。前方に詰める移動から順に、後方へ広げる移動は末尾から行う。元データの残る隙間と未初期化領域を全移動の後でゼロにする。ホスト実行権は付与しない。
- 異なる長さの仮想区間を扱うので、候補区間の両端だけで衝突を判定しない。大きな候補が既存の小さな割り当てを内包する場合も拒否し、移動できるイメージだけ別の仮想アドレスを調べる。

### MSI の呼び出し元と互換バージョン

2026-12-28。Windows Installer 5.0 の [VersionNT64](https://learn.microsoft.com/en-us/windows/win32/msi/versionnt64)、[WindowsBuild](https://learn.microsoft.com/en-us/windows/win32/msi/windowsbuild)、[ServicePackLevel](https://learn.microsoft.com/en-us/windows/win32/msi/servicepacklevel)、[ServicePackLevelMinor](https://learn.microsoft.com/en-us/windows/win32/msi/servicepacklevelminor)、[MsiNTProductType](https://learn.microsoft.com/en-us/windows/win32/msi/msintproducttype)、[VersionMsi](https://learn.microsoft.com/en-us/windows/win32/msi/versionmsi)、[UILevel](https://learn.microsoft.com/en-us/windows/win32/msi/uilevel) を確認。制限付きセッションで上記の一律 603 と異なる値を観測したため、Win32 とアプリの互換プロファイルを共有する。対応 OS の宣言なしは 6.2。宣言ありは比較結果が揃うまで 6.3 を上限とする。ネイティブ版とレジストリは変更しない。製品種別はクライアント版の 1。UILevel は観測した初期値 3 で、インストーラーの UI 操作は未対応。

[Msix64](https://learn.microsoft.com/en-us/windows/win32/msi/msix64) の仕様は x64 で SYSTEM_INFO のレベルを示す。補助比較で ARM64 でも Msix64 と MsiAMD64 の双方が設定されていた。InchikiBox の両プロファイルではゲストの GetSystemInfo と同じ定数から値を作る。ホストの型番や CI で観測した数値を固定しない。

### PE の証明書テーブルと仮想アドレス

2026-12-28。[PE/COFF の属性証明書表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-attribute-certificate-table-image-only) に従い、ディレクトリ 4 の位置をファイル先頭からのバイト数として扱う。大きな入力もセクションを移動する前に検査する。ヘッダーの値はゲストに残す。ローダーの RVA 配列からは除外し、証明書自体はマップしない。ドライバーでは引き続き拒否する。

ユーザーモードで今回扱う範囲は、全セクションより後ろからファイル末尾までの 8 バイト境界、単独の WIN_CERTIFICATE 2.0、種別 2。[RFC 2315 の 7 節](https://www.rfc-editor.org/rfc/rfc2315#section-7) と [RFC 5652 の 5 節](https://www.rfc-editor.org/rfc/rfc5652#section-5) の ContentInfo、SignedData の識別子と外側の長さを検査する。長さは DER の確定長、末尾の埋め草は最大 7 バイトのゼロに限定する。dwLength には埋め草全体を含める形と、埋め草全体を除く形を受け付ける。内部の署名者、証明書チェーン、イメージのダイジェスト、失効は検証しない。署名の有効性を返す API は実装していない。MSI の許可条件や実行可能なゲストの範囲には変更がない。

### インストーラーから前提サービスを確認する

2026-12-28。Windows Installer 5.0 の [即時実行 DLL](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[サービスの登録](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table)、Win32 の [管理ハンドル](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openscmanagerw)、[対象の選択](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openservicew)、[状態](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatus)、[プロセス付きの状態](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) と [アクセス権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights) を確認した。

従来はサービスホストからの SCM 呼び出しを状態の報告と制御の受信として扱っていた。導入サービスが即時実行 DLL を呼び出した場合も、同一セッションのサービスの現在の状態が必要になる。ServiceMain からの問い合わせに処理中の要求番号を付け、ブローカーが送信スロット、登録済みのサービス群、実行中の要求、受領済みかつコミット前であることを確認する。管理への接続、状態照会だけを指定したオープン、状態取得、ハンドルの解放に限定した。サービスの追加、構成取得、開始、停止、削除はこの経路で受け付けない。要求終了時とサービスホストの終了時に専用ハンドルを破棄する。Linux のサービス一覧やネットワークにはアクセスしない。

### MSI の互換表示の再測定

現行版の宣言を持つクライアントで暫定上限の 603 を超えたため、制限を撤回した。`MsiOpenPackageExW` は呼び出し元のアプリの互換プロファイルから版とビルド番号を得る。現行の PE は 1000 と対象版のビルド、8.1 宣言は 603 と 9600、宣言なしは 602 と 9200。別プロセスの msiserver での値はそのプロセスに基づくため、ネイティブ Windows Installer サービスとの差を引き続き検証する。

### Windows Installer の通知

2026-12-28。Windows Installer 5.0 の [MsiSetInternalUI](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetinternalui)、[MsiSetExternalUIW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluiw)、[MsiProcessMessage](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiprocessmessage)、[MsiGetMode](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetmode) を参照した。ゲストごとに UI レベル、フィルター、関数ポインター、64 ビットの文脈を持つ。INFO と USER はレコードから UTF-16 に展開し、対象のゲスト命令列を呼ぶ。文字列は専用の割り当てにコピーし、呼び出し終了時にアドレスから改めて検索して解放する。ホストの画面やログに引数を送らない。

親ウィンドウなしの既定、非表示、簡易レベルに限定。再入、組み込みダイアログ、他の通知種別と別プロセスの DLL からの外部 UI 登録は未対応。実行モードはセッションのプロパティとパッケージの概要情報から求める。管理インストール、遅延処理、再起動段階はまだない。Windows との一致は比較結果ごとに判定する。

### MSI の導入中に自作サービスを起動する

2026-12-28。Windows Installer 5.0 の [ServiceControl](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table)、[StopServices](https://learn.microsoft.com/en-us/windows/win32/msi/stopservices-action)、[DeleteServices](https://learn.microsoft.com/en-us/windows/win32/msi/deleteservices-action)、[InstallServices](https://learn.microsoft.com/en-us/windows/win32/msi/installservices-action)、[StartServices](https://learn.microsoft.com/en-us/windows/win32/msi/startservices-action) に基づく。通常の `--install-service` は実行許可を与えない。`--install-start-service` でクライアント、システムサービス、起動を許可する PE を順に指定する。自作試験専用である。

- 1 件の自動開始サービスを新規登録する。サービス名と所有コンポーネントが制御表と一致し、引数なし、Wait が空欄か 1 の場合に限る。イベント 163 は新規導入時に停止と開始、削除時に停止と削除を要求する。既存のサービスがある場合は中断する。停止対象が存在しない新規導入だけを扱い、削除時の操作は実行しない。インストール中の削除、上書き、保守、アンインストールは未対応。
- 仲介側は登録先と実行ファイル名を照合する。圧縮解除後の PE を未公開の保存ページから読み、全バイトの一致とページの整合性を検査した後に、第 3 のプロセスの起動待ちを解除する。配信時にも再検証する。承認用のローカルファイルを代わりに起動する経路は設けない。
- 専用サービスは SCM 通信、同期、時刻、診断と出力に制限する。MSI、ファイル、レジストリ、通信ポートの直接操作は許さない。サービスがハンドラーを登録して停止を受け付ける稼働状態を通知するまで最大 30 秒待つ。起動前にファイル名やサービス名を公開しない。稼働後に再検査して保存を確定し、要求元に結果を返す。クライアント終了時は依存先のシステムサービスより先に停止する。時間切れや不正な通信はセッションを失敗させる。
- 起動中にサービスが終了した場合は導入を取り消す。書き込み済みの未公開ページが残る場合がある。同じ専用ボリュームで再試行できるが、顧客の変更時に保存領域を使い回せる根拠にはならない。

### MSI の依存先を実行前に調べる

2026-12-28。[PE 形式](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)、Windows Installer 5.0 の [Binary 表](https://learn.microsoft.com/en-us/windows/win32/msi/binary-table) と [DLL アクション](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1) を参照。独自の `IBSERVICE.dll!IbInspectMsiBinaryW` は `--check-msi-media` の単独検査でだけ使える。外部データベースのハンドルとキーを指定し、32 KiB のバッファに 12 個の 32 ビット値と未解決の宣言を返す。標準の MSI API には含めない。

1. 1 回の検査で 1 ストリームを選択する。上限は 8 MiB。既存の媒体読み取り枠と 64 KiB の作業域を使い、ディレクトリ、FAT、対象のセクター鎖を検査する。外部のパスへ出力せず、宣言を読むために必要なセクターだけを取得する。DLL ローダーにもプロセス起動にも接続しない。
2. PE32 の I386 と PE32+ の AMD64、ARM64 でディレクトリの位置とインポート参照幅を区別する。CLR 付きの PE、ARM64EC、ARM64X の専用 Machine、重複セクション、実行セクションを指す宣言、範囲外の参照はこの検査の対象外。I386 をロードする機能はない。形式の検出は Windows のローダーが受理するという判定を兼ねない。
3. 通常インポートを 128 モジュール、2,048 シンボルまで調べる。システムモジュール名、API セット、名前付きエクスポートの宣言を照合する。番号は名前が解決できるまで未対応に数える。遅延ロードと証明書はディレクトリの長さだけを記録し、署名の検証や動作の保証には使わない。I386 の差分は 64 ビット用に用意した機能名との比較に限る。
4. `tests/msiord` は [GetModuleHandleW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandlew) と [GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) を使う自己完結した試験。参照環境にある MSI の [公開関数](https://learn.microsoft.com/en-us/windows/win32/msi/installer-function-reference) に対し、選んだ番号と名前で取得したアドレスが同一かを判定する。名称が見つからなければ none とする。アドレスを記録せず、番号から得た関数を呼ばない。現在の独自モジュールの宣言順を Windows の番号とは仮定しない。

### 日本語プロファイルの文字種と単語の比較

2026-12-28 に Windows SDK の公開契約を確認。[lstrlenA](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lstrlena) はバイト数、[lstrlenW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lstrlenw) は UTF-16 単位数を終端の手前まで数える。[GetStringTypeW](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-getstringtypew) と [GetStringTypeExW](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-getstringtypeexw) は負の長さなら終端を含める。出力と入力の先頭が同じ場合を拒否し、全要素を検査してから書く。対象は ASCII と仮名、漢字などの部分集合。未確認の範囲で一律に空白や英字を返さない。

[lstrcmpW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lstrcmpw)、[lstrcmpiW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lstrcmpiw)、[CompareStringW](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringw)、[CompareStringEx](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-comparestringex) では英数字の順と大文字小文字の差を別々に比べる。指定時だけ全半角、仮名の種類、大小を吸収する。異なる漢字の照合順、記号の特殊順、任意の言語の並べ替え表は未実装。判定できない照合は戻り値 0 と最終エラー 50、失敗専用の値を持たない lstrcmp 系は診断停止。Ordinal 比較は独立のまま。

MSI の INFO、USER 通知は処理後に呼び出し元のレコードが変化し得る。`tests/msishape` で同一の自作パッケージを開き、通知先の有無、同じ行の再利用、フィールド番号、固定書式を分けてフィールド 0 と再整形結果、コールバックへの文字列を比べる。Windows 参照機でも製品の導入や外部へのアクセスは行わない。

### 暗黙のファイバーと端末の画面

2026-12-28 に公開 Win32 の [Fibers](https://learn.microsoft.com/en-us/windows/win32/procthread/fibers)、[FlsAlloc](https://learn.microsoft.com/en-us/windows/win32/api/fibersapi/nf-fibersapi-flsalloc)、[FlsFree](https://learn.microsoft.com/en-us/windows/win32/api/fibersapi/nf-fibersapi-flsfree)、[コールバック](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nc-winnt-pfls_callback_function)を確認。`src/fls.h` は各スレッドの初期ファイバーの値を TLS と別に持つ。`FlsFree` は同じプロセスの値を回収し、スレッドの復帰と `ExitThread` は終了するスレッド自身の値を回収する。関数をゲストの実行可能アドレスとして再検査する。128 枠、再帰的な同一枠の解放、終了中の再設定、明示的なファイバー切替や削除は制限あり。プロセス終了時の挙動は未照合。

[画面作成](https://learn.microsoft.com/en-us/windows/console/createconsolescreenbuffer)、[アクセス権](https://learn.microsoft.com/en-us/windows/console/console-buffer-security-and-access-rights)、[モード](https://learn.microsoft.com/en-us/windows/console/getconsolemode)、[WriteConsole](https://learn.microsoft.com/en-us/windows/console/writeconsole)、[文字属性](https://learn.microsoft.com/en-us/windows/console/char-info-str)と[読み戻し](https://learn.microsoft.com/en-us/windows/console/readconsoleoutputcharacter)に基づき、`src/console.h` はコンソール PE ごとに独立した非アクティブ画面を最大 4 面持つ。80 桁 25 行、CP932 の範囲、折り返しと基本的な制御文字、文字色、カーソル位置を実装。スクロールは先頭行の位置を変えて最下行だけを消す。全角文字の左右の属性を区別し、片側の上書き時には他方の属性も解消する。パイプと画面のハンドルを区別し、Linux の端末を開かない。VT、サロゲート、対話入力、共有・継承、アクティブ画面への切替とデスクトップ表示は未対応。

### MSI の番号、照会と副作用の境界

2026-12-28 に公開 [PE 仕様のエクスポート表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#export-directory-table)、[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress)、[Windows Installer 関数](https://learn.microsoft.com/en-us/windows/win32/msi/installer-function-reference) を確認。Windows のビルドをまたぐ番号の不変性は仮定しない。自作 PE から名前と番号で得たアドレスの一致だけを記録する。`msi.dll` の実装済み 70 関数は番号 1〜232 の疎な表にし、静的インポート、転送、動的解決、ゲストから見える EAT と媒体検査で同じ対応を使う。空き、番号 0、予約ビット、別 DLL への読み替えを拒否する。

[ViewModify](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewmodify) の公開仕様は SEEK 後の読み出し位置を維持するとしているが、比較した Windows Server 2025 x64 は単一表の SEEK 成功で該当行の次へ移動した。観測に合わせ、失敗時はレコードを空にして先頭から読み直す。REFRESH は元の行を復元する。日本語版 Windows 11 と絞り込みを含む他のビューは追加比較が必要。レコードの由来をビューとトークンに結び、全フィールドの空き容量確認後に交換する。VALIDATE と VALIDATE_NEW は検証表がない場合 1627 を返す。検証表がある場合は全列と型、必須、幅、数値範囲、主キーを検査し、[ViewGetErrorW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgeterrorw) が列ごとにエラーを取り出す。バイナリ列、表の書換え、未実装の [_Validation](https://learn.microsoft.com/en-us/windows/win32/msi/-validation-table) 制約を含む検証は失敗させる。

[制限付きセッション](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenpackageexw) の自作新規パッケージで [CostInitialize](https://learn.microsoft.com/en-us/windows/win32/msi/costinitialize-action)、[FileCost](https://learn.microsoft.com/en-us/windows/win32/msi/filecost-action)、[CostFinalize](https://learn.microsoft.com/en-us/windows/win32/msi/costfinalize-action) を順に処理する。ファイル作成、DLL 実行、サービス起動は行わない。CostInitialize 後はソースをディレクトリ階層から照会できる。CostFinalize までは [コンポーネント](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetcomponentstatew) の両状態を UNKNOWN とし、確定した選択内容と宛先は一般のプロパティ変更後も保持する。ディレクトリ自体の変更は保守的に無効化する。実際の INSTALL と次の CostInitialize は毎回再計算する。外部媒体、保守、複数ドライブの空き容量判定は対象外。[SetMode](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetmode) の再起動要求 2 種はセッション別。要求が残る INSTALL は確定前に止まり、ホストの再起動には結び付けない。

### 画面領域を実行形態ごとに予約

4 プロセス、720 行、1 MiB ボリュームの保存時に 32 MiB の上限へ近づいた。2026-12-28 に仲介側の描画領域を、起動時に確定した解像度とクライアント数で予約する構成に変えた。固定デスクトップは左右を含むフレーム 2 枚、可動ウィンドウはクライアントごとに描画中と表示中を独立に持つ。画面配信なしでは各プロセスに描画用 1 枚だけを割り当て、従来の全体予算も検査する。行は 32 ピクセル境界にそろえる。仲介側の複製後、seccomp 適用前に確保し、その後にクライアントから面積を増やせない。従来の 4 人分の固定配列と追加予約の二重管理を廃止した。

### Automation とファイル位置

2026-12-28 確認。Win64 の [SysAllocStringLen](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-sysallocstringlen)、[SysAllocStringByteLen](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-sysallocstringbytelen)、[SysReAllocStringLen](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-sysreallocstringlen) に合わせて、BSTR はプロセス私有のヒープで管理する。先頭のバイト長はゲストが変更できるので、解放は割当の種類と先頭ポインターで検証し、文字列読取時には管理側の上限とも突き合わせる。[VARIANT](https://learn.microsoft.com/en-us/windows/win32/api/oaidl/ns-oaidl-variant) は 24 バイト。スカラーと BSTR の [コピー](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-variantcopy)・[解放](https://learn.microsoft.com/en-us/windows/win32/api/oleauto/nf-oleauto-variantclear) を実装し、BYREF は参照先を所有しない。配列、レコード、解放を伴う COM インターフェースは未対応。エクスポート番号は MSI と OLEAUT32 を分け、同じ番号を他の DLL へ転用しない。

[SetFilePointer](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointer) は上位の指定なしで符号付き 32 ビットの移動量、指定ありで符号付き 64 ビットとして読む。[SetFilePointerEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) とは FILE_BEGIN の符号解釈が異なる。仲介側が範囲と負の位置を検査してから共有カーソルを更新する。下位 32 ビットが全て 1 の成功時は最終エラーを 0 にする。仮想ボリュームは 8.3 別名を公開しない。[GetShortPathNameW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getshortpathnamew) と A 版はパスを検証して仲介側に存在を問い合わせ、元のつづりを返す。NTFS の別名発行、衝突解決、再解析ポイントは対象外。

### プロセス内のリストとモジュール照会

2026-12-28 に [Win64 の SLIST_ENTRY](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-slist_entry)、[一括追加](https://learn.microsoft.com/en-us/windows/win32/api/interlockedapi/nf-interlockedapi-interlockedpushlistslistex)、[一括取出し](https://learn.microsoft.com/en-us/windows/win32/api/interlockedapi/nf-interlockedapi-interlockedflushslist) を確認した。16 バイト境界、深さ、リンクと件数を更新前に検査する。単一ワーカーの同期処理中はゲストスレッドを切り替えず、他プロセスとの共有ビューは扱わない。深さは最大 65,535。[RtlPcToFileHeader](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlpctofileheader) は読み込んだ PE の実際の範囲で照会する。[デバッガー状態](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-isdebuggerpresent) はゲスト PEB のフィールドを読む。デバッグポートは未実装。[EncodePointer](https://learn.microsoft.com/en-us/previous-versions/bb432254(v=vs.85)) は複製後、隔離前にワーカーごとに得る乱数で可逆変換する。ホストアドレス、認証、アクセス権とは独立。seccomp の許可は変更していない。

### アトム表

2026-12-28 に [Windows のアトム表](https://learn.microsoft.com/en-us/windows/win32/dataxchg/about-atom-tables)、[GlobalAddAtomW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globaladdatomw)、[GlobalDeleteAtom](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globaldeleteatom)、[GetAtomNameW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getatomnamew) を確認。ワーカー複製時の空表から、プロセスごとのローカル表と仲介側のセッション単位のグローバル表を独立に更新する。後者を別セッションや Linux と共有しない。各表 64 件、最大 255 UTF-16 単位。ASCII・日本語中心の既存大小変換を利用し、未対応文字ではエラーとする。文字列は最初のつづりを保存し、追加だけが参照数を増やす。整数 1〜49151 は表を消費しない。A 版の出力は CP932 の 2 バイトを分断しない。ウィンドウクラスや登録メッセージに使う表との統合、完全な国際化は残る。仲介側では既存の呼出元・予算・プロファイル検査を通した後、長さ、種類、参照数と添字を再検査する。

### 2026-12-28 セッションのプロセスとスレッド一覧

Windows 11、Win64 の Tool Help 契約を対象に [CreateToolhelp32Snapshot](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-createtoolhelp32snapshot)、[Process32FirstW](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-process32firstw)、[Process32NextW](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-process32nextw)、[PROCESSENTRY32W](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/ns-tlhelp32-processentry32w)、[Thread32First](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-thread32first)、[THREADENTRY32](https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/ns-tlhelp32-threadentry32) を参照。プロセスとスレッドのみの指定では PID 引数を無視する。

仲介側が自分の管轄する PE と生存スレッドだけを採取する。Linux の PID・パス・プロセス表を渡さない。休眠中の起動枠と隔離中のインストール専用プロセス、SYS を除外。起動済みの子には作成元のゲスト PID を返す。各プロセス枠と画像名は再利用されない。ハンドルごとに取得時のビット列と独立した走査位置を保存し、要求元は専用パイプで決定する。追加のスレッドは生成時に同じパイプを使って登録し、終了時に解除する。プロセス識別子以外の情報は自作の既定優先度・ゲスト名・実際のスレッド数に限定する。モジュール・ヒープ一覧、継承・複製は未対応。ANSI 名の表現可能範囲、短い構造体とエラーは比較対象に残す。

### 2026-12-28 ゲストのプロセスハンドルと時間

Win64 の [OpenProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-openprocess)、[権限](https://learn.microsoft.com/en-us/windows/win32/procthread/process-security-and-access-rights)、[GetProcessTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesstimes)、[GetPriorityClass](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getpriorityclass)、[TerminateProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-terminateprocess) の部分実装。専用の要求パイプから所有者を確定し、ゲスト PID の数値を Linux PID として扱わない。自分と自分が作成した子の照会と待機に対応。優先度は仮想スケジューラの通常クラスのみ。終了権は自分に限り、終了通知は通常の DLL 解放コールバックを通らず親へ 32 ビットで届ける。他のワーカーの強制終了、任意のプロセスメモリ権限、継承は拒否する。

作成時刻は起動許可時、終了時刻は回収時を用いる。CPU 時間はインタープリターを含むワーカーの実測値で、仲介プロセスを含まない。仲介側だけが既に許可済みの [clock_gettime](https://man7.org/linux/man-pages/man2/clock_gettime.2.html) と [wait4](https://man7.org/linux/man-pages/man2/wait4.2.html) を使う。稼働中はユーザー時間と合計を別々に採取するため、分解能と採取の時間差の影響がある。未対応の時計は 50。終了時は [rusage](https://man7.org/linux/man-pages/man2/getrusage.2.html) を回収。テスト用の起動待機時間やゲスト外の初期化が含まれうる。権限変更と管理者代行は行わない。

### 2026-12-28 日本語の診断メッセージ

[FormatMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-formatmessagew) と [A](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-formatmessagea) を Windows x64 と ARM64 向けに実装。任意の引数をホスト側の書式関数に渡さず、ゲストの 8 バイト引数配列か可変引数の位置から読む。番号、整数、文字列、幅、符号、置換の抑制と改行の一部に対応。割り当てを指定するとゲストの固定ローカルヒープを使う。中間の文字列はそれぞれ UTF-16 で 4096 単位まで。可変幅、浮動小数、厳密な折り返し、未対応の形式はエラー。

アプリ自身の [メッセージ表](https://learn.microsoft.com/en-us/windows/win32/menurc/messagetable-resource) の ID 1 に対応。[ブロック数](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-message_resource_data)、[範囲](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-message_resource_block)、[長さと形式](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-message_resource_entry) を資源領域内で別途検査する。Windows 部品を必要としないよう、システムエラーの一部に独自の日本語文を用意した。純正日本語版と文言・改行まで一致する保証はない。未登録番号は 317。

### 2026-12-28 サービス説明文の保存

Win64 の [QueryServiceConfig2W](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfig2w)、[ChangeServiceConfig2W](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-changeserviceconfig2w) のうち [SERVICE_DESCRIPTIONW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_descriptionw) に対応。ポインターが NULL なら維持し、空文字列で削除する。[照会権と変更権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights) は別に判定する。後者は起動時に許可した単独のユーザーモードサービスの制御元に限定。自動起動時の読出し、共有サービス、インストール処理、ドライバーに変更権を渡さない。

説明文は BMP の印字可能な UTF-16 で 63 文字まで。サービスの実行先や引数に使用しない。空なら従来の設定レコードを維持し、説明文がある場合だけ形式 2 を書く。長さは末尾のゼロを含み、走査時に終端、範囲、各文字、後続領域の残量を確認する。旧版では形式 2 の読込は不可。失敗時のサービス再起動、トリガー、遅延起動、SID 設定など他のレベルは未対応。

### 2026-12-28 仮想アカウントと識別子

Win64 の [SID 構造体](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-sid) の authority はビッグエンディアン、サブオーソリティはリトルエンディアンで最大 15 個。ゲストメモリから独立した最大 68 バイトのコピーで比較・変換する。[既知の識別子](https://learn.microsoft.com/en-us/windows/win32/secauthz/well-known-sids)、[種類](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ne-winnt-well_known_sid_type)、[CreateWellKnownSid](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-createwellknownsid) の部分実装。仮想ドメインにはボリュームの公開シリアルを使う。認証、権限の付与、顧客境界の判定には使わない。

[名前からの照会](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lookupaccountnamew) と [逆の照会](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lookupaccountsidw) はゲストの Guest と一部の既知名だけを対象にする。ネットワーク、ホストのユーザー情報、実ドメインにはアクセスしない。全種類の SID、名前のローカライズとドメイン参加は未対応。[文字列変換](https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertstringsidtosidw) は LocalFree、[割当て初期化](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-allocateandinitializesid) は FreeSid で解放する。

[先の比較記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52344703233/job/161896687209) では `processview` の通常優先度判定が 0 だった。CI プロセスの実際の優先度クラスは未確定。通常クラスしか実装していない現状と差があるため、比較には起動元のクラスを含める必要がある。

### 2026-12-28 Win64 のプライマリトークン

[OpenProcessToken](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-openprocesstoken) の自己プロセスに限定し、仲介側で[アクセス権](https://learn.microsoft.com/en-us/windows/win32/secauthz/access-rights-for-access-token-objects)とハンドルの所有・寿命を検査。子のトークン取得、継承、複製、偽装、サービスのセキュリティコンテキストは扱わない。対話プロセスは仮想 Guest で、[グループ](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-token_groups)や整合性ラベルは [GetTokenInformation](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-gettokeninformation) の出力先内に格納する。SID と LUID にホスト権限はない。

[特権名](https://learn.microsoft.com/en-us/windows/win32/secauthz/privilege-constants)を限定的に解決し、既定で割り当てるのは SeChangeNotifyPrivilege のみ。[PrivilegeCheck](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-privilegecheck) の結果と使用ビットを更新する。[AdjustTokenPrivileges](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-adjusttokenprivileges) では同一プロセスの全ハンドルで状態を共有。未割当は成功と 1300 の組、削除した権利は復元不可。実ファイルに対する ACL 評価、サービス用アカウント、制限トークンやグループ変更は未対応。

### 2026-12-28 ACL とセキュリティ記述子の形式

Win64 [SECURITY_DESCRIPTOR](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-security_descriptor) は絶対形式のヘッダーが 40 バイト。[保存形式](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-makeselfrelativesd)は 20 バイトの先頭からのオフセットで表す。[復元](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-makeabsolutesd)時は出力 5 組の長さと重なりを先に検査し、個別の SID と ACL をゲスト内に複製する。[DACL 未指定、NULL、空の ACL](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-setsecuritydescriptordacl) を区別する。

[ACL](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-acl) はリビジョン 2 と 4、4 バイト境界の私有領域に限定。許可・拒否・監査・整合性ラベルの単純 ACE を構造検査し、[追加](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-addace)前に全件の残り長と SID を検査。オブジェクト固有、コールバック、共有ビュー上の記述子は対象外。この段階ではファイル、レジストリ、サービスのアクセス判定に適用しない。顧客境界は引き続き仲介側で管理する。

### 2026-12-28 明示的なアクセス項目

[TRUSTEE_W](https://learn.microsoft.com/en-us/windows/win32/api/accctrl/ns-accctrl-trustee_w) を 32 バイト、[EXPLICIT_ACCESS_W](https://learn.microsoft.com/en-us/windows/win32/api/accctrl/ns-accctrl-explicit_access_w) を 48 バイトとしてゲスト内で構築。SID または仮想アカウントディレクトリの名前を解決する。[SetEntriesInAclW](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-setentriesinaclw) は最大 128 件の私有コピー上で[許可・設定・拒否・取消](https://learn.microsoft.com/en-us/windows/win32/api/accctrl/ne-accctrl-access_mode)を適用。新しい拒否を先頭、許可を既存の許可の前に挿入し、古い ACL は保持する。[GetExplicitEntriesFromAclW](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getexplicitentriesfromaclw) は SID と配列をひとまとめにして LocalFree で解放可能にする。監査、複数の受託者、オブジェクト固有 ACE は変換時に捨てずエラーにする。相反する指定や継承の全パターンは未照合。

### 2026-12-28 補助機で得た差の分類

[LookupAccountNameW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lookupaccountnamew) の cbSid は入力容量であり、不足時に必要長が返る。[Windows Server x64 の照合](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52347303506/job/161905601450) では十分なときに 72 のままだった。成功時に SID の実長 16 に変更していた処理を修正。文字数を返す逆引きは別扱いにする。

[追加観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52348460251/job/161909600305) では `rwbig` の一時割当が従来の予測と異なった。7 回の書き込みで 2、4、12、12、12、12、23 クラスターを両ハンドルで観測し、片方を閉じた段階で 23、開き直すと 14。最終サイズ 57,344 バイトのまま。補助用 Server x64 の NTFS に限定して完全な 96 語を照合し、差を警告して保存する。別の列や部分一致を許さず、対象の日本語版と Linux の合格条件は変更しない。

### 2026-12-28 SDDL リビジョン 1

[文字列から記述子へ](https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertstringsecuritydescriptortosecuritydescriptorw)の変換では、所有者・グループ・任意と監査のリストを識別し、自己相対形式をゲストに割り当てる。[逆変換](https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertsecuritydescriptortostringsecuritydescriptorw)は選択した情報のみを出力し、両方向とも LocalFree で解放する。[リストの制御フラグ](https://learn.microsoft.com/en-us/windows/win32/secauthz/security-descriptor-string-format)と [ACE の構成](https://learn.microsoft.com/en-us/windows/win32/secauthz/ace-strings)を独立に検査する。入力は 4,096 UTF-16 コード単位以内、リストごとに最大 128 件、自己相対形式の生成は 16 KiB まで。単純な許可、拒否、監査、整合性ラベルに限定。GUID、条件付き ACE、未知の権限、重複セクションはエラーとし、寛容な設定に置き換えない。表現の正規化とエラー値は Windows の全ケースを照合していない。

### 2026-12-28 NetAPI のローカル照会

自作の netapi32.dll 用サービス表を追加した。[割り当て](https://learn.microsoft.com/en-us/windows/win32/api/lmapibuf/nf-lmapibuf-netapibufferallocate)・サイズ照会・[再確保](https://learn.microsoft.com/en-us/windows/win32/api/lmapibuf/nf-lmapibuf-netapibufferreallocate)・[解放](https://learn.microsoft.com/en-us/windows/win32/api/lmapibuf/nf-lmapibuf-netapibufferfree)ではゲスト内の領域種別を検査する。[ユーザー情報](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetinfo) はレベル 0、1、10、20、23、[ローカルグループ](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupgetinfo)は 0 と 1 に対応。名前と所属は仮想 Guest のディレクトリとトークンから取得する。[ローカルの所属](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetlocalgroups) は Guests、[グローバルの所属](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetgroups)は現構成では 0 件。[メンバー一覧](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupgetmembers) はレベル 0〜3。ネットワークへの問い合わせ、実パスワード、アカウント作成、権限付与は含まない。

### 2026-12-28 セッション内の LSA ポリシー

[ハンドルを開く](https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaopenpolicy)際にローカル名、属性、[要求する権限](https://learn.microsoft.com/en-us/windows/win32/secmgmt/policy-object-access-rights)を検査する。仲介側は送信元ごとのハンドルを検査し、[権利からアカウント](https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaenumerateaccountswithuserright)と[アカウントから権利](https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaenumerateaccountrights)の両方向に列挙する。返却配列内の文字列や SID は一括で LsaFreeMemory する。処理結果は NTSTATUS で、Win32 エラーへの変換は [LsaNtStatusToWinError](https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsantstatustowinerror) の明示呼び出しで行う。

[追加](https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaaddaccountrights)と[削除](https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaremoveaccountrights)は通常の `--service` で明示した一時サービスが実行中の時間に限定。任意のサービス名や SID で権限を得ることはできない。変更はこのセッション内の 9 種の仮想 SID と 22 種の権利の台帳に限る。既発行のアクセストークン、実機、実サービスのログオン許可を変更しない。永続化、ドメイン、複合サービス、インストール中のサービスへの適用は未対応。

### AMD64 のワード幅の加減算

自作 `policyview` の長さ異常試験で `66 FF 0A` が未対応だった。[AMD64 Volume 3、24594 Rev 3.37](https://docs.amd.com/api/khub/documents/j44LvPXzuuXgM0WyHKQfeQ/content#page=54) の FF /0、/1 を既存の演算処理に接続。16 ビットの INC/DEC に限定し、REX.W 優先、LOCK の有効な対象と読み書き権限の検査は維持する。

### 非表示のウィンドウと送信期限

Windows 11 デスクトップ向け [EnumWindows](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumwindows)、[EnumChildWindows](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumchildwindows)、[SendMessageTimeoutW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendmessagetimeoutw) の公開 Win32 仕様を 2026-12-28 に参照。列挙時にはブローカーが現在のセッションのトップレベル HWND だけを Z 順で写し、コールバック前に生存を再照会する。子の列挙で親が NULL の場合も同様。コールバックが停止を指定したらその最終エラーを保つ。

同一スレッドでは直接呼び出し、時間制限を適用しない。別プロセスは SMTO_BLOCK 必須、SMTO_ERRORONEXIT を併用可能。WM_NULL、WM_APP から 0xbfff の値、既存の WM_COPYDATA の複製を対象にする。通常の SendMessageW で使う 5 秒の監視上限を超える指定、再入を伴う待機、ハング判定、同一プロセスの別スレッド、一斉送信は未対応。期限切れ時には送信元だけに 1460 を返す。配送後は遅れた応答を一度捨てるまで次の送信を拒否する。成功ビットを LRESULT と別に運び、返却先は送信元の仮想アドレスに限る。

### ゲストが実装したサービスプロバイダー

2026-12-28 閲覧の [IUnknown_QueryService](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-iunknown_queryservice) に基づき SHLWAPI の 176 番と名前を同じ入口にした。Windows 11 Win32 の [IServiceProvider](https://learn.microsoft.com/en-us/windows/win32/api/servprov/nn-servprov-iserviceprovider) と [公開 IID](https://learn.microsoft.com/en-us/dotnet/api/microsoft.visualstudio.ole.interop.iserviceprovider?view=visualstudiosdk-2022) を使用。ゲストスタック上に IID と受け取り先を作り、QueryInterface で得た別のインターフェイスに QueryService を呼ぶ。成否を問わずその参照を 1 回解放し、HRESULT を返す。表と関数アドレスには通常のゲスト読み取り・実行権検査を適用する。ポインターを Linux の関数として扱わない。アパートメント間の転送は未対応。

当初の AssocQueryStringW/A の名前検索に使う 2 スロットは公開番号と確認できず、入口を番号でのインポートや GetProcAddress に開放しない。照合用の自作 PE は [GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) の返す値の同一性だけを判定し、取得したアドレスを呼び出さず、内容を読まず、表示もしない。対象は [SHLWAPI](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/) のこの 2 関数と [ADSI](https://learn.microsoft.com/en-us/windows/win32/api/adshlp/) の公開名。比較先 DLL は System32 検索に限定する。

### ワークグループの端末

Windows 11 の [NetGetJoinInformation](https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netgetjoininformation)、[NetWkstaGetInfo](https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstagetinfo)、[DsGetDcNameW](https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcnamew)、[MS-NRPC DsrGetDcNameEx2](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-nrpc/fb8e1146-a045-4c31-98d1-c68507ad5620) を 2026-12-28 に確認。ローカルの 100/101 は GetComputerNameW と同じ 15 文字の仮想端末名、WORKGROUP とターゲットの版を返す。102 の管理者情報は許可しない。返却バッファーは NetApiBufferFree の対象。

独立した端末には参加ドメイン、信頼関係、DC のキャッシュがない。ロケーターは競合フラグと ASCII ドメインラベルを検査し 1004、1212 と 1355 を区別する。明示したリモート計算機、国際化ドメイン名、実際の Netlogon・LDAP・サイト探索は対象外。ホストのネットワーク問い合わせは発生させない。

### セッション内の共有フォルダー

2026-12-28 に [NetShareAdd](https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netshareadd)、[NetShareSetInfo](https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharesetinfo)、[NetShareGetInfo](https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharegetinfo)、[NetShareDel](https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharedel)、[SHARE_INFO_502](https://learn.microsoft.com/en-us/windows/win32/api/lmshare/ns-lmshare-share_info_502)、[エラー値](https://learn.microsoft.com/en-us/windows/win32/netmgmt/network-management-error-codes)と [UNC の形式](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file) を確認。Windows 11 の Win32 API のうち、単一の仮想端末と同じブローカーのクライアントに閉じる実験。

通常の一時サービスが実行中に限って共有を作成、変更、削除できる。作成はレベル 2 / 502 のディスク共有、変更はコメント 1004 のみ。管理共有、個別のアクセス制御、パスワード、接続数制限、印刷は拒否。0 / 1 の照会にパスを含めず、2 / 502 は権限を再検査する。8 エントリーを上限にし、空の名前、終端後の非ゼロ、予約名、過長と不正なフィールドをブローカーでも検査する。設定を永続化しない。

`CreateFileW/A` が自端末を指す UNC 名を受け取ると、ブローカーは指定された共有元のパスとファイル ID の一致を検査してから同じ要求の中で通常のファイル処理に渡す。親への移動や再作成された同名ディレクトリへの接続を拒否する。同じローカルファイルと共有モード・データを共有し、別の権限を与えない。外部 SMB、ネットワーク待受、他の UNC ファイル操作は対象外。

### 無効なローカル利用者と PE の開始関数

2026-12-28 に Win32 の [追加](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netuseradd)、[変更](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusersetinfo)、[削除](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netuserdel)、[照会](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetinfo)、[USER_INFO_1](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/ns-lmaccess-user_info_1)、[USER_INFO_23](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/ns-lmaccess-user_info_23)、[セキュリティ識別子](https://learn.microsoft.com/en-us/windows-server/identity/ad-ds/manage/understand-security-identifiers) を参照した。

ブローカーに 8 件の名簿を用意した。通常の一時サービスが実行中の間だけ変更できる。レベル 1 の無効な一般利用者を登録でき、変更は 0、1007、1011、1008 に限定する。パスワードと有効化は 50、組み込み名の変更は 5 で拒む。Linux の利用者、認証、トークンは変更しない。各照会は同じ形式のスナップショットから名前と SID を解決する。改名では同じ RID を維持し、削除した RID はこのセッションで再利用しない。永続化、ログイン、再起動をまたぐ RID 一意性は未対応。

`usercall` の戻り先 0 を `entryback` で再現した。[MSVC 17.0 系 /ENTRY](https://learn.microsoft.com/en-us/cpp/build/reference/entry-entry-point-symbol?view=msvc-170)、[ExitThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitthread)、[初期スレッドの復帰](https://devblogs.microsoft.com/oldnewthing/20100827-00/?p=13023) を参照。CRT を持たない開始関数の復帰時に x64 のホーム領域と ARM64 のリンクレジスタを区別し、既定の SP と最外フレームを検査する。主スレッドの終了後も残りのスレッドを駆動する。

### セッションのローカルグループ

2026-12-28 に Win32 の [NetLocalGroupAdd](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupadd)、[SetInfo](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupsetinfo)、[Del](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupdel)、[AddMembers](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupaddmembers)、[DelMembers](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupdelmembers)、[GetMembers](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupgetmembers)、[NetUserGetLocalGroups](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetlocalgroups) を参照。

新規グループは利用者と同じ 8 枠を使う。追加レベル 0 / 1、改名 0、コメント変更 1002、削除を実装した。名前は日本語を含む文字種の部分集合で 20 文字まで。空白は内部に限る。所属変更は SID 配列 0、名前配列 3 に対応し、最大 9 件の入力を一括検査する。ブローカーで権限、名簿の更新番号、各ビットの対象と重複を再検査し、全件を一度に変更する。削除した利用者の所属は同じ操作で解除する。組み込みグループ、ログイン済みのトークン、ホストのグループには変更を加えない。

[NetGroupAddUser](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupadduser) と [NetGroupDelUser](https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupdeluser) はグローバルグループ用。権限と利用者を検査し、この独立端末では該当グループなしを返す。同名のローカルグループには追加しない。ドメイン参加、グループの入れ子、ログイン時のトークン再構築、永続化と比較機のエラー優先順は未検証。

### SDDL の選択部分と文字数

2026-12-28。Win32 の [文字列変換](https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertsecuritydescriptortostringsecuritydescriptorw)、[SECURITY_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/secauthz/security-information)、[ACE 文字列](https://learn.microsoft.com/en-us/windows/win32/secauthz/ace-strings) を参照。監査 ACE の指定 8 と必須整合性ラベルの指定 16 を区別し、両方の要求では元の順に出力する。文字列を返す際は必ず NUL を確保し、観測上の報告サイズが大きいときはその分も確保して 0 で埋める。`sdlength` のサンプルでは表示長に出力した ACE ごとに 1 を加えると一致した。すべての権限表現で同じ式が使えるかは `sdlabels` の別試験で追跡する。

[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) で名前と番号が一致することを自作 PE で照合し、SHLWAPI の 176、588、591 を同じ表から双方向に生成した。その他の番号は拒否する。番号は版に依存する可能性がある。

### COM のクラス名と識別子

2026-12-28。Win32 の [CLSIDFromProgID](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-clsidfromprogid)、[CLSIDFromString](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-clsidfromstring)、[IIDFromString](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-iidfromstring)、[StringFromGUID2](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-stringfromguid2)、[StringFromCLSID](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-stringfromclsid)、[StringFromIID](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-stringfromiid)、[Shell](https://learn.microsoft.com/en-us/windows/win32/com/shell) を確認した。

識別子の先頭 3 フィールドはリトルエンディアン、末尾 8 バイトは記載順。出力は呼び出し側の領域または CoTaskMemFree 対応領域に置く。ProgID は HKCU 配下の `Software\Classes\<ProgID>\CLSID` の既定値を読み、未登録時だけ既知の Shell.Application を照合する。利用者の文字列でキー階層を変更できない。OLE 1 のサーバー登録は未実装で、未知の ProgID の自動登録は REGDB_E_WRITEREGDB で拒否する。ホストのコマンドや未承認 DLL は選択しない。

### 同一プロセス内のクラスファクトリ

2026-12-28。Win32 の [CoRegisterClassObject](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-coregisterclassobject)、[CoRevokeClassObject](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-corevokeclassobject)、[CoGetClassObject](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cogetclassobject)、[CoCreateInstance](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cocreateinstance)、[IClassFactory::CreateInstance](https://learn.microsoft.com/en-us/windows/win32/api/unknwn/nf-unknwn-iclassfactory-createinstance) を参照。

COM 初期化済みのゲストスレッドが `CLSCTX_INPROC_SERVER` と `REGCLS_MULTIPLEUSE` で公開したクラスを最大 16 件保持する。登録時に AddRef し、取り消しまたは最後の明示的な CoUninitialize で Release を呼ぶ。生成では QueryInterface が返した IClassFactory ポインターを使い、CreateInstance の HRESULT を返す。関数ポインターはゲストの実行許可と ARM64 のアラインメントを検査して呼び出す。クラスの有効期間と個々のインスタンスの参照数は分ける。終了したスレッドは検索対象外。別スレッドへのマーシャリング、未承認 DLL、外部サーバー、DCOM、明示解除しないまま終了する場合の解放通知は未対応。

### デスクトップのシェルフォルダー

2026-12-28。Win32 の [SHGetDesktopFolder](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shgetdesktopfolder)、[IShellFolder](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ishellfolder)、[ParseDisplayName](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishellfolder-parsedisplayname)、[CompareIDs](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishellfolder-compareids)、[SFGAO](https://learn.microsoft.com/en-us/windows/win32/shell/sfgao)、[STRRET](https://learn.microsoft.com/en-us/windows/win32/api/shtypes/ns-shtypes-strret)、[SHGetPathFromIDListW](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shgetpathfromidlistw) を参照。

最初のシェルオブジェクト作成時に 4 KiB の読み取り専用ページにゲスト用仮想関数表とインターフェースポインターを置く。別の 4 KiB にその ISA の短い分岐命令を生成して解釈する。ゲストには RX として見え、Linux に実行可能メモリを求めない。スレッド、オブジェクトの種類、参照寿命、スロットと引数数を検査してからメソッドを呼ぶ。解放でゲスト側の仮想関数表ポインターも消す。

自作 PIDL にはセッション内の正規化済みパスを格納する。呼び出し元が書き換えた場合に備え長さ、形式、終端と構成要素を再検査する。属性はブローカーに問い合わせる。名前と PIDL は CoTaskMemFree で解放できる。リモート名、バインドコンテキスト、仮想フォルダーの列挙、別スレッドへの受け渡しと未対応のメソッドはエラーで返す。

### セッション内の ADSI

2026-12-28。Win32 の [ADsGetObject](https://learn.microsoft.com/en-us/windows/win32/api/adshlp/nf-adshlp-adsgetobject)、[WinNT ADsPath](https://learn.microsoft.com/en-us/windows/win32/adsi/winnt-adspath)、[IADs のプロパティと IID](https://learn.microsoft.com/en-us/windows/win32/adsi/iads-property-methods)、[グループの IID](https://learn.microsoft.com/en-us/windows/win32/ad/example-code-for-reading-defaultsecuritydescriptor)、[Get](https://learn.microsoft.com/en-us/windows/win32/api/iads/nf-iads-iads-get)、[IsMember](https://learn.microsoft.com/en-us/windows/win32/api/iads/nf-iads-iadsgroup-ismember)、[Add](https://learn.microsoft.com/en-us/windows/win32/api/iads/nf-iads-iadsgroup-add)、[Remove](https://learn.microsoft.com/en-us/windows/win32/api/iads/nf-iads-iadsgroup-remove)、[Invoke](https://learn.microsoft.com/en-us/windows/win32/api/oaidl/nf-oaidl-idispatch-invoke)、[ADSI エラー](https://learn.microsoft.com/en-us/windows/win32/adsi/generic-adsi-error-codes) を確認した。

`activeds.dll` の 3 番を自作 ADsGetObject に割り当てた。`WinNT://./Guest,user` または仮想端末自身を示す利用者とグループだけを扱う。別端末や LDAP への通信、ホストのディレクトリ検索は行わない。IADs と IADsGroup の一部、BSTR と VARIANT でのプロパティ照会、名前から得た識別子による IDispatch の読み出し、所属変更を実装した。プロパティは名簿の最新値を RID で引き直す。変更は同じブローカーで更新権限と版を検査する。GUID、スキーマ、型ライブラリ、IADsUser の拡張、遅延書き込みと同じアパートメント外の呼び出しは未対応。

追加でローダー一覧が 20992 バイト必要になり、従来の 20480 バイトに対する静的検査でビルドが止まった。登録可能な最大件数、先頭位置と間隔からゲストページ単位で計算する。今は 6 ページを予約する。PEB の他の領域との境界検査も維持した。

### 明示的なスタック巻き戻し

2026-12-28 確認。Win32 の [RtlUnwindEx](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlunwindex)、[RtlUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlunwind)、[RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind)、[EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record)、[UnhandledExceptionFilter](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-unhandledexceptionfilter)、MSVC 17 系 [x64](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170) と [ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170) の例外処理を参照。

ゲストの呼び出し元から既存の静的関数表をたどる。明示的な転送ではフィルターを呼ばず、離脱するスコープの終了処理を順に実行。対象フレームの同じ関数表エントリ内に限り、戻り値レジスタと再開位置をゲストに反映する。渡された例外レコード、コンテキストの大きさ、重複、命令とスタックを検査する。履歴表、終了巻き戻し、入れ子等は診断して停止。直接呼び出す UnhandledExceptionFilter は登録済みコールバックの判定を返す。デバッガなしを前提にエラー表示抑制を扱い、未実装の報告画面が必要な場合は停止する。

### セッションの通常ファイルに対するアクセス制御

2026-12-28 に Win32 の [GetNamedSecurityInfoW](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getnamedsecurityinfow)、[SetNamedSecurityInfoW](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-setnamedsecurityinfow)、[GetSecurityInfo](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo)、[SetSecurityInfo](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-setsecurityinfo)、[ファイルの権限](https://learn.microsoft.com/en-us/windows/win32/fileio/file-security-and-access-rights)、[DACL の評価](https://learn.microsoft.com/en-us/windows/win32/secauthz/how-dacls-control-access-to-an-object)、[NULL と空のリスト](https://learn.microsoft.com/en-us/windows/win32/secauthz/null-dacls-and-empty-dacls)、[所有者](https://learn.microsoft.com/en-us/windows/win32/secauthz/owner-of-a-new-object)、[ディレクトリの通知](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw) を参照。

SE_FILE_OBJECT の通常ファイルについて、名前とハンドルの両方から所有者、グループ、DACL を取得し DACL を設定する。ワーカーは自己相対記述子を 1 個の LocalFree 用領域に返す。仲介側がパスやハンドル、権限、リストの長さ、各 ACE、SID、フラグを検査する。変更時にゲストのポインターと未使用領域は送らない。既定の所有者はセッション内の Guest、主グループは Guests。プロセス間で共通の非昇格トークンに対し、許可と拒否を記録順に評価する。所有者の READ_CONTROL と WRITE_DAC は残し、既に発行したハンドルの許可範囲は変えない。NULL は制限なし、空のリストは明示的な許可なし。Linux の所有者やパーミッションは変わらない。

通常ファイルの新規オープン、切り詰め、属性、削除、複製元と置換先、実行イメージ検査、配備元の読み取りを仲介する。名前変更と内部配列の詰め直しでも対象のリストを維持する。コピーはリストを独立して複製する。監視に FILE_NOTIFY_CHANGE_SECURITY を追加。変更がある場合だけ保存領域の IBFILES 末尾を版 4 にし、削除保留を除く行順のビットマップと長さ付きリストを記録する。読み戻し時にも再検査し、旧版 1〜3 を引き続き読める。旧ランタイムは版 4 を拒否する。通常ファイル当たり最大 1024 バイトで、既存の固定メタデータ上限内に収まることをビルド時に検査する。

ディレクトリの継承、所有者変更、SACL、OWNER RIGHTS、条件付き ACE、アーカイブ、偽装と複数トークンは未対応。Windows の親ディレクトリによる削除許可や列挙時の可視性には未検証の差がある。顧客間隔離は別の試験対象。

### シェルの直接生成と SDDL の長さ

2026-12-28 確認。Win32 の [CoGetClassObject](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cogetclassobject)、[CoCreateInstance](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cocreateinstance)、[IClassFactory::CreateInstance](https://learn.microsoft.com/en-us/windows/win32/api/unknwn/nf-unknwn-iclassfactory-createinstance)、[LockServer](https://learn.microsoft.com/en-us/windows/win32/api/unknwn/nf-unknwn-iclassfactory-lockserver)、[SDDL 変換](https://learn.microsoft.com/en-us/windows/win32/api/sddl/nf-sddl-convertsecuritydescriptortostringsecuritydescriptorw) を参照。

インプロセスの登録を先に確認し、CLSID_ShellDesktop は組み込み IClassFactory からも作れる。SHGetDesktopFolder と同じ実装を使い、ファクトリーとオブジェクトで対応 IID と引数数を分ける。常駐の組み込みサーバーでロック数を管理。集約、リモート、別スレッドからの利用には対応しない。SDDL の数値マスクは十六進 8 桁の容量を見積もり、NULL ACL の表記には 1 単位を加算する。終端込みの領域を確保して報告長と区別し、実際の文字列だけをコピーして残りをゼロにする。長さ規則の一般化は追加試験中。

### プロセスごとのエラー報告設定と待機解除後の優先度

2026-12-28 確認。Win32 の [WerGetFlags](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nf-werapi-wergetflags)、[WerSetFlags](https://learn.microsoft.com/en-us/windows/win32/api/werapi/nf-werapi-wersetflags)、Microsoft [WerApi.h の公開定数](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/WerApi.h)、[優先度の一時的な上昇](https://learn.microsoft.com/en-us/windows/win32/procthread/priority-boosts)、プロセスの [取得](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesspriorityboost) と [設定](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setprocesspriorityboost)、スレッドの [取得](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadpriorityboost) と [設定](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadpriorityboost) を参照。

仲介側でプロセスごとに保持する。WerGetFlags は現在プロセスまたは照会権限のあるハンドルを対象とし、PROCESS_VM_READ は提供しない。設定は現在プロセスのヒープ収集なし、スレッド一括停止なし、画面表示なしに限定。直接の最上位フィルター判定に画面抑制を反映する。ダンプ、外部送信、キュー、障害報告サービスは未実装。対応範囲外のフラグは HRESULT で拒否する。

PROCESS_SET_INFORMATION の取得は自プロセスに限定。ディレクトリ、パイプ、完了ポートや仮想ネットワークの待機完了時に、プロセスとスレッドの双方が許す場合、次の実行候補を一度優先する。直後に通常の選択を挟む。ホストのスケジュール設定や資源上限は変更しない。前景ウィンドウ、動的優先度の値、減衰時間等の一致は未確認。

### ゲストの一時停止と CONTEXT

2026-12-28 に Win32 の [SuspendThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-suspendthread)、[ResumeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread)、[GetThreadContext](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadcontext)、[SetThreadContext](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadcontext)、[x64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context) と [ARM64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-arm64_nt_context) の配置、[SDK の定数](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h) を確認。

同一ゲストプロセスの補助スレッドについて、停止回数を 127 まで数える。待機解除と停止回数は独立。待機中のスレッドが通知を受けても最後の再開まではスケジューラーと完了ポートの実行対象から外す。開始済みで停止中、かつ待機を終えたスレッドの制御、整数、浮動小数点と SIMD の各部分だけを指定に応じて扱う。書き込み時はレジスターのコピーを検査し終えてから一括して反映する。スタックは対象の領域、変更先 PC は実行可能なゲストページに限定。ARM64 のプラットフォームレジスター、フラグ、浮動小数点の非対応モード、x87、デバッグ状態の変更は認めない。未開始、待機中、現在実行中の CONTEXT および他プロセスへの変更は未対応。ホストのスレッド状態を操作しない。

### コンソールの制御イベントと即時終了

2026-12-28 確認。Windows Console の [SetConsoleCtrlHandler](https://learn.microsoft.com/en-us/windows/console/setconsolectrlhandler)、[GenerateConsoleCtrlEvent](https://learn.microsoft.com/en-us/windows/console/generateconsolectrlevent)、[HandlerRoutine](https://learn.microsoft.com/en-us/windows/console/handlerroutine)、[Ctrl+C と Ctrl+Break](https://learn.microsoft.com/en-us/windows/console/ctrl-c-and-ctrl-break-signals)、Win32 の [RaiseFailFastException](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raisefailfastexception) を参照。

CUI のハンドラー登録と解除、NULL による Ctrl+C の無視を扱う。生成先は単一プロセスの専用コンソールのグループ 0 に限定。ゲストの新規スレッドに登録時点のリストを渡し、新しい順に呼び出す。処理済みならそこで終え、未処理なら既定の STATUS_CONTROL_C_EXIT でプロセスを終了する。制御用ゲートでスレッドの状態と復帰時のスタックを検査する。ホストへシグナルは送らない。複数プロセスへの伝播、グループ、親からの無視設定継承、端末の閉鎖やログオフは未実装。即時終了では例外レコードと任意の CONTEXT を検査してハンドラーと DLL 終了通知を経ずに終了する。外部のデバッガと WER サービス、ダンプ生成には対応しない。

### 待機可能タイマー

2026-12-28 に Win32 [タイマーの種類](https://learn.microsoft.com/en-us/windows/win32/sync/waitable-timer-objects)、[作成とフラグ](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw)、[権限](https://learn.microsoft.com/en-us/windows/win32/sync/synchronization-object-security-and-access-rights)、[設定](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimer)、[取消し](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-cancelwaitabletimer) を参照。

セッション内の名前付き同期オブジェクトと権限検査を共用。仲介側で相対 100 ns 単位または設定時の UTC 絶対時刻を単調時計に換算し、待機中の集合に含まれる次の期限で ppoll を起こす。誰も待っていない周期タイマーは起床せず次回の観測時に進める。周期は初回の位相を保ち、複数回を一つの通知にまとめる。取消しは既に立ったオブジェクトの信号を消さず、最後の参照が消えれば期限も破棄。スリープ解除の要求は設定成功時にも最後のエラー 50 を返す。高分解能指定も同じ時計で扱い、実機での分解能は未測定。設定後の壁時計の修正、サスペンド、電源要求と非ゼロの遅延許容幅は未対応。

#### 待機可能タイマーの完了関数

Windows 11 向け Win32 の [SetWaitableTimer](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimer)、[SetWaitableTimerEx](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimerex)、[完了関数の引数](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nc-synchapi-ptimerapcroutine)、[取消](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-cancelwaitabletimer)、[最後のハンドルを閉じた時の扱い](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerw) を 2026-12-30 に照合。

- 発行スレッドごとに既存の APC キューを使い、警告可能な待機で実行する。引数は指定した文脈と、設定時の UTC と単調時計から算出した発火時刻の下位・上位 DWORD。時刻の粒度や時計変更時の補正は実機と未比較。対象は実行可能な PE コード内の関数。関数ポインターと引数はゲストのプロセス内にのみ保持する。
- 仲介側がタイマーオブジェクト単位で期限と配送先を管理する。完了関数がある場合はタイマー自体を待っていないスレッドにも通知する。配送済みでも呼出し直前の確認まで取消可能。周期を何回またいでも未実行の通知は 1 件。保留中の分だけで起床を繰り返さない。
- 別のハンドルでの再設定や取消も同じオブジェクトに適用する。設定スレッドの終了時は完了関数付きのタイマーだけを取り消す。キュー上限 64 は本実装の値。満杯のときは同じスレッドの同じタイマーに限り既存の予約枠を再利用できる。別プロセスからの操作で予約がなくなる場合は、待機時と上限に達した時に仲介側と突き合わせる。

### 旧 MSVCRT の割当てと初期化

2026-12-28。Microsoft C ランタイムの機能説明（MSVC 17）で [malloc](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/malloc?view=msvc-170)、[calloc](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/calloc?view=msvc-170)、[realloc](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/realloc?view=msvc-170)、[memmove](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memmove-wmemmove?view=msvc-170)、[errno](https://learn.microsoft.com/en-us/cpp/c-runtime-library/errno-doserrno-sys-errlist-and-sys-nerr?view=msvc-170)、[初期化](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/initterm-initterm-e?view=msvc-170)、[異常終了](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/abort?view=msvc-170) を参照。旧 DLL の公開範囲・内部関数は版別の実測が必要。

独自のシステムイメージ msvcrt.dll からのみ解決する。作業領域と errno はゲストヒープ内で割当て種別を分離。再確保の失敗では元のブロックを保持し、calloc の積は上限との比較後に求める。マッピングを含む転送は全長を検査してから仲介する。初期化配列は最大 1024 要素までゲストの ABI で順に呼び、NULL は除外し、戻り値を持つ形式では最初の非ゼロで中断。異常終了はプロセス終了値 3 の部分のみ。シグナル、診断ダイアログ、報告、独自のメモリ不足ハンドラーには未対応。

### 旧 CRT の標準ストリームと排他制御

2026-12-28、[Visual C++ の互換性変更](https://learn.microsoft.com/en-us/cpp/porting/visual-cpp-change-history-2003-2015?view=msvc-170)、[_lock](https://learn.microsoft.com/en-us/cpp/c-runtime-library/lock?view=msvc-170)、[_unlock](https://learn.microsoft.com/en-us/cpp/c-runtime-library/unlock?view=msvc-170)、[_lock_file](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/lock-file?view=msvc-170)、[_fileno](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fileno?view=msvc-170)、[_get_osfhandle](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/get-osfhandle?view=msvc-170) を確認。旧 ABI の仮説として Win64 ストリームの間隔を 48 バイトとし、自作 PE から 2 番目と 3 番目の _fileno を照会する。標準 3 本のみ。ゲスト側に置いた指標やフラグを書き換えても仲介に渡すハンドルは変更できない。初回照会時点の標準ハンドルを保持する。公開構造体全体の再現、再オープン、OS のハンドルのないコンソールは未対応。

旧式の番号付きロックは専用の 1～63 番に限定し、範囲外や再入は診断する。個々の FILE のロックは同一スレッドでの再入を許し、最後に解放した時点で待機者に譲渡。スケジューラーの待機列を使い、プロセス内で完結させる。番号と実際の CRT 内部資源との関連は未検証。

### CRT のバイト出力と再開

2026-12-28。Microsoft C ランタイム（MSVC 17）の [fwrite](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fwrite?view=msvc-170)、[モードの設定](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/setmode?view=msvc-170)、[fflush](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fflush?view=msvc-170)、[ferror](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/ferror?view=msvc-170)、[clearerr](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/clearerr?view=msvc-170) を参照。

標準出力と標準エラーは同期、バッファリングなし。確保済みの標準ハンドルか仮想ディスク上のファイルにだけ仲介要求を出す。fflush は同じロックで先行出力の完了を待って宛先を確認する。積、ゲスト領域、ハンドル種別を検査し、一度に 2048 バイトまでを変換して送る。テキストの LF 追加分は書けた要素数に含めない。競合時は待機者に所有権を譲り、引数と復帰先を保って同じ API 呼出しを再開。明示的なロックの取得と区別する。CRT からの名前付きパイプ、コンソール画面バッファ、UTF-16 モード、遅延書き出しは未対応。

### Win64 の可変引数と標準ストリーム

2026-12-28、MSVC 17 の [x64 呼出規約](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170)、[Windows ARM64 ABI](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170)、[va_list](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/va-arg-va-copy-va-end-va-start?view=msvc-170)、[書式指定](https://learn.microsoft.com/en-us/cpp/c-runtime-library/format-specification-syntax-printf-and-wprintf-functions?view=msvc-170)、[書き込み指定の既定値](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/set-printf-count-output?view=msvc-170) を参照した。

fprintf の固定引数は 2 個。可変部は x64 では R8、R9、RSP+40 以降、ARM64 では x2～x7 と SP 以降から書式が必要とする分だけ取得。vfprintf ではゲスト上の va_list を進める。整数、ポインター、文字列、文字、幅と精度を扱い、ワイド文字はプロファイルの CP932 に変換。ホストの printf を呼ばない。書式 4096 バイト未満、最大 128 引数と出力 16384 バイトに制限。浮動小数点、位置指定、ロケールの変更、%n は未対応。未対応指定は出力前に診断する。

### 同時インストール時のスコープと媒体の権限

2026-12-28。[Windows Installer 5.0 のカスタム動作](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[ファイルマッピング](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-openfilemappingw)、[待機可能タイマー](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-openwaitabletimerw)、[Winsock の sendto](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-sendto) と [recv](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-recv)、Linux [seccomp](https://docs.kernel.org/userspace-api/seccomp_filter.html) を参照した。

[同時インストール](../tests/install-tenants) は 2 顧客、各 2 セッションを想定し、4 本の仲介プロセスを起動する。全員がファイル、タイマー、共有メモリ、同じ番号の UDP ソケットと各自専用のポートを確保したことを確認してから、自作 DLL を含む MSI を並行で処理する。全員が完了するまでハンドルを閉じない。この間に DLL から自分と隣のセッションの名前を照会し、呼び出し元と同じセッションの共有メモリと UDP でデータを返す。隣の専用ポートへ送った UDP は届かず、ループバック外への送信は拒否される。再起動後は反対の ISA でファイルを読み、保存先の入れ替えも検査する。

[実ファイルを使うフィルター試験](../tests/boundary-fds.h) は保存先と媒体の有無を独立に変える。1～4 クライアントの各構成で全ワーカーと仲介側を別プロセスで検証し、合計 56 通り。試験用の媒体記述子は意図的に読み書き両用で開き、事前に書き込みと共有マッピングが可能であることを確認する。本体のフィルター設定後は仲介側が媒体を割り当てられた場合の位置指定読み取りだけが可能。実際の媒体は従来どおり仲介側だけが fork 後に所有者専用ファイルを読み取り専用で開く。これらの試験は実 Pod 間の隔離、顧客認証、外部 VPN の許可、未知の PE を運用できることを示さない。

### 媒体検査のメモリ割り当て順

外部媒体がある場合、検査用の表と読み取り窓を任意の描画領域より先に確保する。ユーザー用のシステムイメージに使用しない 2 枠を詰め、ゲストアドレスを維持したまま 128 KiB の予約を省いた。最大 2 MiB の画素領域を確保できない場合は 64 KiB まで半減し、実容量をビットマップ本体と作業領域の両方で検査する。32 MiB の上限と、より低い親の上限を維持。実容量を超える描画要求は引き続き失敗する。

### RtlUnwindEx の作業領域と復帰先

2026-12-28。Win32 [RtlUnwindEx](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlunwindex) の ContextRecord は巻き戻しに使う作業領域。[x64 CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context) の配置に従い、復帰する命令アドレスとスタックを出力用の複製から独立させた。自作 `unwinddepth` で 0～4 段上のフレームに移動する。[Server 2025 x64 の補助観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52378887028/job/162013955600) では、出力先は偶数段で復帰先の呼び出し側、奇数段で復帰先を示した。RAX と ContextFlags は共通。したがって x64 の出力先を段数で切り替えた。公開仕様から全版でこの並びを保証できない。ARM64 は別に観測する。

### 仮想ボリューム上のリンク宣言

2026-12-28。Win32 [PE 形式のインポート表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) と [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) を参照。InchikiBox 固有の検査関数 `IBSERVICE!IbInspectFile` は単独のゲストが読み取り用に開いた自分の仮想ファイルを対象とする。検査ごとに専用ハンドルを開閉する。同期ファイルの位置は進む。MSI 媒体と同時に使えず、1 プロセスに 1 回。既存のセッション仲介、ファイルアクセス権、通信量制限を通す。ホストファイルを開く処理、ゲストメモリへの実行可能なマッピング、ロード許可を追加しない。

ワーカー内で 4 KiB を 2 ページ保持。インポート検索表と名前を交互に参照すると 1 ページでは同じ箇所を再読して IPC の上限に達した。12 回までの読み取り（最大 48 KiB）で収まらなければ 50。通常の 65536 の通信予算を増やさない。個別ファイルと MSI の Binary ストリームは同一の PE 形式検査と出力形式を使う。対応名の存在、API の全機能、実行可能性は別々に評価する。

### プロセス内スレッドの相対優先度

2026-12-28。Win32 [SetThreadPriority](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadpriority)、[GetThreadPriority](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadpriority)、[スケジューリング優先度](https://learn.microsoft.com/en-us/windows/win32/procthread/scheduling-priorities)、[スレッド権限](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-security-and-access-rights) に基づく。現在の疑似ハンドルと同じプロセスで作成したスレッドのハンドルを扱う。通常優先度クラスの相対値 −15、−2～2、15 を保持する。実行可能な最上位の中で順番を回し、その中で既存の I/O 完了後の優先を適用する。明示的に実行権を譲るときは他に実行可能なスレッドがあればそちらに移る。

対象は 1 プロセスのインタープリター。プロセス間の優先順位、動的な昇格・減衰の精密な再現、リアルタイムクラスは未対応。メモリと I/O も対象になるバックグラウンドモードには 50 を返す。Linux スケジューラーやセッション予算を変更しない。

### 大きなゼロ初期化領域

2026-12-28。Win32 [PE/COFF](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)、[IMAGE_SECTION_HEADER](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_section_header)、[VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery)、[FreeLibrary](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary) を参照。ディスク上の長さ、ゲストの仮想イメージ長、ワーカー内で割り当てる長さを分けた。ファイルは従来の上限 8 MiB、1 画像の実際の格納枠は従来通り 2～8 MiB、1 プロセスのアドレス空間は最大 32 MiB。実行前に確保した領域だけを使用し、起動後にマッピング可能なシステムコールを増やさない。

セクションの仮想長が生データを超えた部分をゼロで埋める。格納枠に収まらない仮想長 64 MiB 以下の PE32+ では、書き込み可、実行不可の 1 セクション内の大きなゼロ領域だけを対象とする。検証済みの初期データと前後の端を残して中央部を省き、後続のセクションを詰めて保持。最初のアクセス時に 64 KiB ごとの領域を割り当てる。4 KiB のゲスト保護、仮想アドレス、再配置先や後続の例外表・リソースはゲストの RVA のまま扱う。DLL 再読込用の複製と衝突しないよう末尾から複製を保存し、実行中に初めて割り当てた領域は再読込時に破棄する。

上限は実装の選択であり Windows の上限を表さない。2 か所以上の省略が必要なイメージ、格納枠不足、省略箇所をまたぐ連続ポインターが必要な API、ドライバーでの省略は未対応。離れた領域を連続したメモリとして渡す危険がある場合は診断して停止する。

### ARM64 の巻き戻し用 CONTEXT の実測

2026-12-28。[RtlUnwindEx](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlunwindex) の引数と [ARM64 の例外処理](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170)（MSVC 17.0 系）を参照。復帰時の PC・SP・X0 と、第 5 引数の作業領域に残る CONTEXT を別々に観測した。Windows 11 ARM64 25H2 では目標までのフレーム数が偶数のとき作業領域が呼び出し元に進み、奇数のときは目標に残る。作業領域に戻り値と CONTEXT_UNWOUND_TO_CALL を反映。生きている PC・SP はいずれも目標へ戻す。公開 API が作業領域の残り方まで保証するとは仮定せず、日本語の対象ビルドでも再比較する。

### ホストの環境変数の寿命

2026-12-28。Linux man-pages 6.20 の [execve](https://man7.org/linux/man-pages/man2/execve.2.html)、[proc_pid_environ](https://man7.org/linux/man-pages/man5/proc_pid_environ.5.html)、[PR_SET_DUMPABLE](https://man7.org/linux/man-pages/man2/PR_SET_DUMPABLE.2const.html) を確認。静的 ELF の初期スタックに環境変数の文字列も残るため、inchiki と通常の seat ではワーカーを作る前に文字列と envp の各ポインターを volatile 書き込みで消す。argv、auxv とゲスト独自の環境ブロックは維持。専用の RDP 起動経路はホスト側で execve に環境を渡すため別扱いとし、tools/rdp-host で env -i と必要なパスのみを使用する。コマンドラインに秘密を置かない。起動直後の読取、同一 UID の別プロセス、Pod 間の権限や外部からの認証はこの試験の対象外。

### ロード前の PE 宣言の確認

2026-12-28。[PE/COFF の PE32 と PE32+](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)、[IMAGE_OPTIONAL_HEADER64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_optional_header64)、[Load Configuration](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64)、[CFG の PE メタデータ](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata) を参照。宣言の一致だけで実行の可否を判定できない。私設の IbInspectMsiBinaryW と IbInspectFile に対し、従来の 32768 バイトの報告を保ち、容量がちょうど 32832 のときだけ末尾に 16 個の 32 ビット値を返す。Magic、セクションとファイルのアラインメント、Subsystem、DllCharacteristics、空でないディレクトリのビット集合、インポート、IAT、例外、再配置、TLS、Load Config の各バイト数、自作ローダーの規則で省ける最大の連続ゼロ領域と残る仮想長、インポート配置の特徴、Debug のバイト数の順。配置フラグは 1 が独立した検索表なし、2 が結合関連欄あり、4 が記述子順と IAT 順の不一致、8 が IAT 長の不一致。結合の承認、署名検証、機能や安全性の判定には使わない。実行セクション内の参照、越境や重なりは引き続き拒否し、既存の読み取り予算と 1 回制限を保持する。

### DLL の記述子とは独立したアドレス表

2026-12-28。[Microsoft PE 形式の Import Directory Table と Import Address Table](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#import-directory-table)（PE32+）で各記述子の FirstThunk が個別の RVA であることを確認。IAT の全スロットに 1 ビットずつ割り当て、終端の 0 も占有として扱う。最大 512 スロットは維持。順序差を許し、範囲外、重なり、穴、8 バイト境界の違反と実行領域への書き込みを拒否する。参照表と IAT の全要素、最後の空記述子まで検査が終わるまでアドレス表には書き込まない。結合済みイメージ、フォワーダーチェーンの利用は依然対象外。

### PE デバッグ情報の取り扱い

2026-12-28。PE32+ の [Debug Directory](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#debug-directory-image-only)、[IMAGE_DEBUG_DIRECTORY](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_debug_directory)、[CodeView の RSDS 形式](https://github.com/dotnet/runtime/blob/main/docs/design/specs/PE-COFF.md)、[LLVM COFF の種類番号](https://llvm.org/doxygen/namespacellvm_1_1COFF.html) を確認。読み取り専用でファイルにも存在する範囲に限り、最大 32 件をインプレース移動前に検査する。ゲストに見せる RVA とファイル位置の一致、範囲、ディレクトリ同士とレコード間の重なり、CodeView の形式、Age、終端、REPRO の長さを確認。VC_FEATURE と POGO の内容は不透明なデータとして残す。シンボル名からファイルを開く処理、通信、ホストのデバッガーへの登録はない。未マップの情報、拡張 DLL 特性など未対応の型、ドライバーへの追加は拒否する。

### インポート宣言の範囲と実際の記述子数

2026-12-28。[PE32+ の Import Directory Table](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#import-directory-table) に従い、全フィールドが 0 の 20 バイトを終端として確認する。最大 15 記述子のまま、ディレクトリの長さとして最大 4096 バイトを許す。終端以後は参照先の ILT、IAT、ヒントと関数名、DLL 名が領域に含まれる場合に、完全に収まる各バイトをビット集合に一度ずつ登録。穴の非ゼロ値、部分一致、重複、実行領域、意味のある項目がない拡張は拒否する。共通名領域の再利用やドライバー向け拡張は未対応。

### 保護機能と公開関数の集計

2026-12-28。[IMAGE_LOAD_CONFIG_DIRECTORY32](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory32)、[64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64)、[CFG の PE 仕様](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata) を参照。私設の検査 API で容量をちょうど 32880 にした場合のみ、さらに 12 語を返す。デバッグ種別の集合、構造体の Size、先頭からポインター幅ごとに区切った各部分が非ゼロかどうかの 64 ビット、GuardFlags、関数 ID・アドレスを取った IAT・長距離ジャンプ・例外継続の件数、外部公開の基数・スロット数・名前数。型 31 以上はビット 31。PE 内のポインターを追跡せず、クッキー、アドレス、パスを出力しない。従来の 2 形式は追加の読み取りも伴わない。通常のロードや認証判断とは分離した。

### 複数 DLL の公開関数枠

2026-12-28。[PE32+ の Export Address Table と Ordinal Table](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#export-address-table) を参照。公開関数の上限は DLL 単位の 64 枠から、ワーカー内の全 DLL 合計 256 枠に配分を変更した。未使用の番号と遅延ロード対象も数える。専用領域は従来と同じ 256 レコード。各 DLL に割り当てる範囲は重ならず、再ロード時も同じ場所を保持する。重複名、存在しない番号、転送循環や別の DLL への誤解決は引き続き検査する。

### PE32+ のロード構成とセキュリティクッキー

2026-12-28。[IMAGE_LOAD_CONFIG_DIRECTORY64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64)、[PE 形式のロード構成](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-load-configuration-structure-image-only)、[/GS](https://learn.microsoft.com/en-us/cpp/build/reference/gs-buffer-security-check?view=msvc-170)、[初期化の時期](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/security-init-cookie?view=msvc-170)、[Linux getrandom(2)](https://man7.org/linux/man-pages/man2/getrandom.2.html) を確認。PE32+ の 320 バイト形式を対象とし、ヘッダーと内部サイズ、ファイル裏付け、読取専用属性、他のディレクトリと重ならないことを確認。ポインターは再配置後のゲスト VA で扱う。

GuardFlags の SECURITY_COOKIE_UNUSED とクッキーなしの組、または当該モジュール内の整列したゼロ初期値の書込可能領域を受け付ける。各ワーカーの複製後、ポインター用マスクと全モジュール用の独立した値を getrandom で一度に用意し、システムコール許可は増やさない。ロード後の TLS 通知やゲストの開始前に初期化し、余った値は消去する。クッキーそのものは出力しない。非ゼロ初期値、未知のレイアウト、未実装の制御フィールドやフラグは拒否。実際のスタック検査処理はアプリ側にも必要。初期化の細部は Windows ビルドごとに比較を継続する。

### コンパイラーが挿入する間接呼び出しの検査

2026-12-28。[Microsoft の制御フロー保護の PE メタデータ](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata)、[通常の ARM64 の Call checkers](https://learn.microsoft.com/en-us/windows/arm/arm64ec-abi)、[MSVC の /guard:cf](https://learn.microsoft.com/en-us/cpp/build/reference/guard-enable-control-flow-guard?view=msvc-170) を確認。Windows AMD64 は検査関数で RCX、検査と呼び出しを兼ねる関数で RAX を使う。後者は戻りアドレスを残して対象へ移る。通常の ARM64 は X15 を検査して X30 へ戻す。ARM64EC は対象外。検査関数の初期値と格納位置、検査対象の表を確認してからゲストの読取専用領域へ自前の検査処理のアドレスを設定する。Linux のポインターは渡さない。

許可先はロード中のイメージの表で二分探索し、登録された実行アドレスに限定する。システム関数は当該 DLL の結合済みスロットの先頭のみ。関数 ID 表は昇順で最大 4096 件、各 4 または 5 バイト。明示的な FID 抑止を実行時に反映。追加 1 バイトの形式ではアドレスを使用するインポートの表も同じ幅とし、予約ビット、並び、IAT 内の位置、終端、他の制御情報との重複を検査する。エクスポート抑止情報の存在とプロセス全体で抑止を要求するフラグを区別し、後者は未対応として停止する。保護対象の遅延インポート、空でない長距離ジャンプ表、XFG や未知の付加情報も拒否。空の長距離ジャンプ表に対する [STATUS_LONGJUMP](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) は復帰を許可しない。呼び出し側の計装、受け入れるスタック、対象モジュールとアドレス精度は限定的。任意のコードへの実行許可や顧客間の隔離には使用しない。

### インストール済み 4 窓のアドレス空間

2026-12-28。Linux man-pages 6.20 の [getrlimit(2)](https://man7.org/linux/man-pages/man2/getrlimit.2.html) と [execve(2)](https://man7.org/linux/man-pages/man2/execve.2.html) を確認。実行環境によって初期スタックに予約される仮想領域が異なる。`seat` の子だけ、実行ファイルを切り替える前に 720 行の場合と同じ 2 MiB 以下に制限する。親シェルと、対話仲介側のアドレス空間上限 32 MiB は変更しない。

仲介側が生成する固定背景を両サイズとも行ごとの同色区間で保持する。1024×384 で 1,179,648 バイトから 184,320 バイトへ削減。壁紙の変更には行の区間数と全画素の再確認が必要。展開は 8 画素 24 バイトをまとめ、端の書き込みは同一区間内だけで重ねる。窓から受け取る内容や描画途中の画像は共有しない。

### 大きな静的関数表

2026-12-28。[x64](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170) と [ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170) の MSVC 17.0 向けの例外仕様、[RtlLookupFunctionEntry](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtllookupfunctionentry) と [RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind)（2024-02-22）を参照。12 バイトと 8 バイトのレコードを区別し、昇順、重複、コード領域、巻き戻し情報とハンドラーの検査は全件実施する。

以前は 1 モジュール 4096 件。ローダーが 1 ワーカーの EXE と最大 4 DLL の合計を 32768 件まで検査するようにした。復元ステップ、ARM64 のエピローグとそのステップ、SEH のスコープは合計 1048576 まで。同じメタデータを再参照しても処理のたびに加算する。件数分のホスト用配列を作らず、ロード済みの読み取り専用の表を二分探索する。動的な関数表の登録、連結形式など未対応の符号は含まない。

### 初期化済み領域とスタック検査

2026-12-28。[MSVC 17.0 の /GS](https://learn.microsoft.com/en-us/cpp/build/reference/gs-buffer-security-check?view=msvc-170)、[__security_init_cookie](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/security-init-cookie?view=msvc-170)、[IMAGE_LOAD_CONFIG_DIRECTORY64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64) を参照。仕様から読み取れるのは検査と初期化の役割で、任意の非ゼロ初期値を上書きできるとは仮定しない。PE32+ の既定値候補 0x00002b992ddfa232 と別の非ゼロ値を入れた 2 組の自作 PE で参照環境の挙動を比較する。値の扱いはビルドをまたいだ保証を置かない。

ローダーは配置と保護属性を検査済みのスロットでゼロと既定値候補の 2 種類に限り、ワーカー内の当該モジュール専用の乱数に置き換える。どちらの初期値とも一致しないことを確認する。他の初期値は未対応でエントリー到達前に停止する。試験は置換の有無と比較処理を通過した回数だけを出力し、実行中の値を出力しない。

### MSI の実行停止理由

2026-12-28。[MSI のエラーコード](https://learn.microsoft.com/en-us/windows/win32/msi/error-codes)、[DLL カスタムアクション](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1) と [Template の対象機種](https://learn.microsoft.com/en-us/windows/win32/msi/template-summary) を参照。ゲストへの状態値を保ち、仲介経由の診断にだけ `reason=` を追加する。パッケージの対象機種と言語を調べる段階、アクションの独立した実行許可、DLL とワーカーの ISA、エントリー、アタッチ等の失敗を分ける。理由はランタイム内の長さ制限付き固定文字列。パス、Source や Target の内容、条件の値、秘密情報は追加しない。

### 大きい EXE の読み込み

2026-12-28。PE32+ の [セクションの長さ](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_section_header)、[PE 形式](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)、[VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery) を参照。通常のファイル上限は 8 MiB。起動側が `--large-exe` を指定した場合に限り、メイン EXE の上限を 26 MiB とする。DLL、ドライバーとリソースディレクトリは引き続き各 8 MiB まで。PE の自己申告値は隔離前の割り当てに使わない。実データは従来と同じ 2 MiB 刻みで確保し、ゼロ領域の遅延割り当て込みの仮想範囲は 64 MiB まで。追加の 4 KiB ページごとの許可情報は主モジュールに限って 4608 バイト増やした。

[Linux man-pages 6.20 の getrlimit](https://man7.org/linux/man-pages/man2/getrlimit.2.html) を参照。ワーカーのアドレス空間制限 32 MiB は維持する。この環境では起動時スタック 8 MiB での直接起動はメモリ不足で停止した。`tools/large-exe` は子プロセスの起動時スタックのソフト上限が 1 MiB を超える場合のみ引き下げる。付随 DLL や他の割り当てを含めて上限に収まらなければ失敗する。26 MiB の全プログラムが収まる保証はない。

### PE32+ のスタック検査用初期値の比較

2026-12-28。MSVC 17 の [バッファーの保護](https://learn.microsoft.com/en-us/cpp/build/reference/gs-buffer-security-check?view=msvc-170) と [CRT の初期化](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/security-init-cookie?view=msvc-170) を参照した。CRT のない自作 PE でエントリー時の変化だけを測定し、初期値と OS ローダーの関係は実測を根拠にした。

従来はゼロの格納先も初期化し、既定値以外の非ゼロ値を拒否していた。今回の比較に合わせ、PE32+ 用既定値だけをプロセスごとの乱数で置換する。アドレスの範囲、整列、書き込み可能な保護と他ディレクトリとの重なりは引き続き全件で検査する。ゼロのままの格納先やゲスト指定の値に防御効果を期待しない。独自エントリーで CRT を省いた際の安全な初期化はアプリの責務でもある。ホストの保護やポインター符号化とは独立している。

### DLL の名前と番号が見つからない場合

2026-12-28。[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) と [システムエラー 0～499](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-) を参照。自作 DLL の範囲外の番号に対する失敗を ERROR_INVALID_ORDINAL（182）とする。名前の検索失敗は引き続き ERROR_PROC_NOT_FOUND（127）。番号表の途中にある空きや組み込みモジュールでの結果をこの測定から推定しない。`ordstatus` は kernel32、ntdll、msi 各モジュールで有効な名前を確認後、存在しない名前、65535、0 について NULL とエラー番号を別に観測する。

### 20 MiB を超える主実行ファイル

2026-12-28。`tools/large-exe` で 20 MiB を超えるときだけ、ワーカー 1 個につきヒープ 256 KiB、通常の仮想割り当て 256 KiB、主スレッドを含む最大 3 スレッド、組み込みシステム DLL の内容を直接読むための 6 個分の保管領域を割り当てる。起動前に得た実ファイル長のみを使って選択する。既定のイメージや 20 MiB 以下は通常の設定を使う。保管領域は最初に参照した DLL ごとに 1 個ずつ使い、ゲストから見たベースアドレスを維持する。7 個目が必要なときは対象を表示して停止する。通常のインポート呼び出しは保管領域を消費しない。

割り当て、解放、再割り当て、保護変更、照会、CPU からの読み書きで同じ限界を使う。領域を使い切っても隣のワーカー用データにアクセスさせない。[HeapAlloc](https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapalloc)、[VirtualAlloc](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc)、[VirtualFree](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree)、[CreateThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread) を参照。小さい上限と固有の失敗条件の試験は `--args private` を使い Windows 比較から分離した。

### 保存したサービスの分割読み込み

2026-12-28。Windows Installer 5.0 の [ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table)、[ServiceControl](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table)、[StartServices](https://learn.microsoft.com/en-us/windows/win32/msi/startservices-action)、[CAB](https://learn.microsoft.com/en-us/windows/win32/msi/cabinet-files)、[MS-CFB](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/) と自作サービスの実行試験を参照。

仲介側は PE の長さ、パス、実行を承認する原本、起動可能なプロセスを個別に保持する。従来の 64 KiB までの転送を繰り返せるのは、発行済みの変更不可の領域から起動するサービスと、MSI 導入中の専用サービスだけ。通常ファイル、追加 DLL、別プロセスには従来の上限を適用する。媒体や保存領域から読み出したデータを自動的に承認する機構はない。

最初にファイル全体を照合する。転送時は次の位置と残り容量を仲介側で検算し、保存ページの末端で区切る。読んだ各部分の CRC と全バイトが承認原本に一致した場合のみ送る。未読位置の飛び越し、反復、サイズ違い、完了後の再取得は拒否する。受信側は最後まで受け取る前に PE を解釈しない。導入中は全転送が完了するまでサービス用の要求も拒否し、発行前にも全体を再照合する。

アーカイブの 64 MiB の読み出し予算を変えず、導入中の 3 回読み込みに 20 MiB、保存済みの 2 回読み込みに 26 MiB のファイル長の上限を設けた。8 MiB を超える実行には `--large-exe` が必要。他の確保領域、CPU 時間や読み出し予算により、上限より小さくても起動できない場合がある。実行まで試験した最大値は下記の自作サービスの長さ。

### 組み込み DLL の番号検索

2026-12-28。[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) と [エラー番号表](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-) を参照。モジュールハンドルが有効なら、番号 0 は 87、公開表の上限を超える番号は 182、存在しない名前は 127 とする。これは下記の実測による。番号が飛ぶ場合の注意書きがあるため、表の内部の空きについては別に測る。`ordgap` では公開番号が 7 で始まり、8 は空き、9 は名前なし。空きの結果は NULL か、ベースと一致するか、その他かの分類とエラーだけを記録し、そのポインターを呼ばない。

### 20 MiB を超える自動開始サービスの導入

2026-12-28。Windows Installer 5.0 の [ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table) と [ServiceControl](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table) を参照。試験用 CAB には自作 PE の実際の内容を格納する。32 KiB 全体がゼロのレコードだけ [RFC 1951 3.2.6](https://www.rfc-editor.org/rfc/rfc1951.html#section-3.2.6) の固定符号で表現した。圧縮は試験用作成器のみ。実行側は通常の MSZIP 展開を使う。

20 MiB 超から 26 MiB までの主 EXE を `--large-exe` で明示的に許可したサービスには、次の制限を設けた。

- 保存ページを 3 回読むと 64 MiB の予算を超えるため、最初の比較は仲介側が格納する行で行う。候補の位置、長さ、名前、承認原本を先に照合し、該当範囲を先頭から最後まで 1 回ずつ比較する。差の有無は全体を受け取った後に判定する。導入中のワーカーへの送信時と登録直前にも保存データを読み、CRC と承認原本を照合する。最終部分まで受け取る前に実行できない。
- 仲介プロセスが独立した承認原本を保持するため、当該セッションはコンソール専用とし、ウィンドウと描画の要求を診断して停止する。画面領域を確保せず、書き込みは 16 ページから 4 ページずつに縮小する。待ち時間の更新は従来の 16 ページごとか最後の書き込み時のみ。プロセスごとの仮想メモリ上限 32 MiB、CPU、システムコールの制約は維持した。
- 通常の小型サービスとセッションの上限、DLL の承認条件、アーカイブの形式は不変。大容量 EXE と複数の大容量 DLL の同時読み込みは保証しない。

### ARM64 の予備スロットと保護付き MSI アクション

2026-12-28。[Windows の CFG メタデータ](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata)、[IMAGE_LOAD_CONFIG_DIRECTORY64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64)、[ARM64 の呼び出し検査](https://learn.microsoft.com/en-us/windows/arm/arm64ec-abi#call-checkers) を使用。PE32+ の通常の ARM64 では X15 を検査する。AMD64 の RAX 経由のディスパッチは ARM64 では使えない。ディスパッチ用の欄が設定されているだけでロードを拒否していたため、整列、初期値の実行権限、読取専用配置、他の表やスロットとの重なりを検査し、ARM64 でこの欄を介した呼び出しがあれば診断して停止する。ARM64EC の規約は対象外。

Windows Installer 5.0 の [DLL アクション](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[実行スケジュール](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-execution-scheduling-options)、[PE の TLS](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-tls-section)、[IsWow64Process2](https://learn.microsoft.com/en-us/windows/win32/api/wow64apiset/nf-wow64apiset-iswow64process2) を参照。自作の `msiguard` は 5,120 バイトの DLL を Binary 表の通常 FAT チェーンに格納する。実行順 337、型 257 のアクションで、既定クッキーの更新、スレッドの初期値、TLS コールバック、DllMain の順を検査する。保護付きの間接呼び出しで DLL 内の関数を実行し、さらに GetProcAddress で解決した API からマシン情報を得る。次のアクションは同じ DLL を再ロードし、初期状態からやり直す。製品の導入条件と保存結果で検証する。

### DLL のエクスポート表の欠番

2026-12-28。[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) は欠番がある場合に無効な値が返る可能性を記載している。[PE のエクスポート表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#export-address-table) の基数 7、番号 7 と 9 を持つ自作 DLL と、番号 8 の戻り値を呼び出さずに調べる試験で比較した。PE の表内にあるゼロの RVA を番号で検索すると、表外の番号と同じ 182 にする。名前の不一致 127、番号 0 は 87。実際の Windows 公開番号の一部だけを提供する仮想システム DLL については、未実装の番号を実際の欠番と区別できず、今回の変更は自作 PE の表に限定した。

### Win64 CNG の SHA-256

2026-12-28。MSI 内の各ストリームの同一性を DLL をロードせずに照合する目的で、[FIPS 180-4](https://csrc.nist.gov/pubs/fips/180-4/upd1/final)（2015-08-04 版、[本文](https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.180-4.pdf) 4.1.2、4.2.2、5.1.1、5.3.3、6.2）に沿って独自実装した。FIPS 認証の取得や署名者の検証は範囲外。プロバイダー、状態、入力長はプロセス内で管理し、ブローカーはゲストのハッシュ値で実行を許可しない。

Windows 11 比較用の仕様は Microsoft Learn の [Open](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptopenalgorithmprovider)、[Close](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptclosealgorithmprovider)、[疑似ハンドル](https://learn.microsoft.com/en-us/windows/win32/seccng/cng-algorithm-pseudo-handles)、[プロパティ](https://learn.microsoft.com/en-us/windows/win32/seccng/cng-property-identifiers)、[取得](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptgetproperty)、[作成](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptcreatehash)、[複製](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptduplicatehash)、[追加入力](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcrypthashdata)、[確定](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptfinishhash)、[破棄](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptdestroyhash)、[一括](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcrypthash) を参照。鍵なし SHA256 のみ。追加プロバイダー、HMAC、署名、鍵、乱数は未対応。プロバイダー 8 個、オブジェクト 16 個、入力累計 64 MiB まで。同じプロセスでの複製や作り直しで入力枠を復活させない。呼び出し側のオブジェクト領域には 104 バイトの状態を明示的に記録する。内部の参照先をゲストメモリから復元する経路はない。

### 検査用の MSI 大容量ストリーム

2026-12-28。Windows Installer の [データベースの読み取り専用オープン](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopendatabasew)、[クエリ作成](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseopenvieww)、[パラメーター](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewexecute)、[行取得](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewfetch)、[ストリーム読み取り](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordreadstream) を使用。自作 PE が Binary の Name に完全一致する Data を 1 行取得し、ビューを閉じた後に残り長を問い合わせる。4096 バイト単位で短い読み取りを許容し、0 バイトに到達してから総長と SHA-256 を出力する。実行対象の認可には使用しない。

通常の目録用予算（49152）では大容量の `MsiRecordReadStream` が途中で失敗する。`--check-msi-media` の既存の読み取り専用プロセス 1 本に限定して、キャビネット検査後に 1 本分のセクター索引を再利用する。Binary 表との対応を確認したストリーム 1 本（8 MiB 以下）か静的リンク情報照会のどちらかが索引を占有する。セクターの重複や鎖の不正を検査してから、連続領域をまとめて取得する。レコードごとの読み出し位置を維持し、1 回の転送が失敗した場合は位置を進めず出力も渡さない。通常起動、サービス、承認処理の権限、ブローカーの 72 MiB と 8192 要求の合計上限は不変。

### 追加の保護機能を予約した PE の扱い

2026-12-28。[IMAGE_LOAD_CONFIG_DIRECTORY64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64)、[Guard CF のメタデータ](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata)、[公開 Windows SDK 10.0.28000.3231 の ABI 定義](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h#L21347-L21350) と [GuardFlags の定数](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h#L21508-L21510) を確認した。320 バイトの PE32+ 構造体で、末尾の 5 欄に仮想アドレスが含まれるケースを扱う。XFG、CastGuard、保護付きメモリコピーのいずれかを有効にするフラグがあれば、機能名と値を示してロードを停止する。

有効化されていない欄は、通常の CFG を検査し、指す先が相互に独立した読み取り専用の 8 バイト領域で、初期値が同じイメージの実行コードを指すときに限る。XFG の 3 欄は一式を要求する。既存の検査用スロット、関数表、アドレスを使用するインポート表、各種ディレクトリとの重複を禁止した。5 種類の呼び出しにはそれぞれ停止用のゲストアドレスを割り当て、自動的にイメージ内の既定関数へ戻さない。これは未対応機能を実行しないための独自制限で、Windows における保護機能の実装は未完了。

### IPv6 の TCP と UDP を同一セッションで使う

2026-12-29。Windows 11、Winsock 2.2 の [socket](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-socket)、[SOCKADDR_IN6](https://learn.microsoft.com/en-us/windows/win32/api/ws2ipdef/ns-ws2ipdef-sockaddr_in6_lh)、[Windows のアドレスファミリの既定値](https://learn.microsoft.com/en-us/windows/win32/winsock/dual-stack-sockets) を確認。AF_INET6 は 23。ゲストの 28 バイトのアドレスを明示的に検査し、ポートはネットワークバイト順とする。`::` での待ち受けと `::1` の送受信を扱い、スコープ指定、フロー情報、IPv4 射影アドレスや外部経路を拒否する。既定の IPv6 専用動作に限定する。

ソケット番号の範囲を二分し、出力するアドレス長を、受信キューや接続待ちキューを消費する前に決める。ブローカーでは従来どおりセッション、所有者、番号全体、未受理状態を検査し、宛先はアドレスファミリ、TCP または UDP、ポートのすべてが一致する場合だけ解決する。リスナーから作られる受理ソケットも同じファミリにする。同時に 32 ソケット、番号は各ファミリで 2,097,152 個を発行したら再利用せずエラー。ホストにソケットや経路を作らない。

### IPv6 文字列と IN6_ADDR

2026-12-29。[InetPtonW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-inetptonw) と [InetNtopW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-inetntopw) の AF_INET6 を ANSI 版と共通化した。WSAStartup より前にも使える。ゲストの 16 バイトの IN6_ADDR はネットワークバイト順で、構文エラー時には出力しない。短い出力先は仕様の ERROR_INVALID_PARAMETER を採用し参照 OS で検査する。[RFC 4291、2.2](https://www.rfc-editor.org/rfc/rfc4291.html#section-2.2) の 16 進表記、1 か所の省略と末尾 IPv4 を解釈する。[RFC 5952、4～5](https://www.rfc-editor.org/rfc/rfc5952.html#section-4) に従い最長のゼロ列が同長なら最初を省略し、小文字で表示する。マップされた IPv4 と一部の IPv4 互換アドレスにドット表記を使用する。IPv6 のゾーン番号、ポート、角括弧を含む URL はこの入力形式の範囲外。変換結果から接続権限は付与しない。

### セッション内 DNS の IPv6

2026-12-29。[RFC 3596](https://www.rfc-editor.org/rfc/rfc3596.html) と [RFC 6761 6.3](https://www.rfc-editor.org/rfc/rfc6761.html#section-6.3) を参照。`localhost` とセッション端末名の AAAA は ::1、::1 の ip6.arpa は localhost。A と AAAA、IPv4 と IPv6 の PTR は有効期限を分ける。要求元 PE、Dnscache の PE、仲介プロセスで同じレコードの型・名前を確認し、応答側が選んだ別名や型が違う応答は拒否する。外部サーバーは未構成。

[DnsQuery_W](https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsquery_w) と A、UTF8 でも [DNS_RECORDW](https://learn.microsoft.com/en-us/windows/win32/api/windnsdef/ns-windnsdef-dns_recordw) の共通ヘッダーの後の [DNS_AAAA_DATA](https://learn.microsoft.com/en-us/windows/win32/api/windnsdef/ns-windnsdef-dns_aaaa_data) にネットワーク順の 16 バイトを格納する。正引きの ANY は使用できるローカルの A、AAAA をこの順に返す。リスト全体を専用の単一割り当てとし、[DnsFree](https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsfree) は呼び出し元が改変できる次要素や名前のポインターを使わない。

### Winsock のアドレスリストと逆引き

2026-12-29。[GetAddrInfoW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getaddrinfow) と [GetNameInfoW](https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-getnameinfow) の数値形式とセッション内の名前を実装。狭い文字列も同じ経路を使う。AF_UNSPEC でローカルの両アドレスがある場合は IPv6、IPv4 の順を採用。ルート優先順位を含む Windows の全選択規則は未実装。数値のノードとサービス、AI_PASSIVE、AI_CANONNAME、AI_NUMERICHOST、AI_NUMERICSERV に対応。AI_V4MAPPED など未実装の要求はエラー。正引きのリストは 48 バイトの ADDRINFO と 16 バイトの sockaddr_in または 28 バイトの [sockaddr_in6](https://learn.microsoft.com/en-us/windows/win32/api/ws2ipdef/ns-ws2ipdef-sockaddr_in6_lh) を要素ごとに格納し、解放時にリストをたどらない。範囲 ID は 28 ビットの数値のゾーンを対象とし、ネットワーク接続には使わない。

[082db265 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52417361143/job/162144271934) の iptext が終了 84。`2001:db8::5` 用の 11 文字の出力バッファーで InetNtopW が WSAEINVAL 10022 を返す経路。初回は文書の記載から 87 と予測した。実測を根拠に両入口を 10022 に変更し、狭い文字列でも同じ不足と 12 文字ちょうどの成功を検査する。すべての引数エラーの値は確定していない。

### 自作の MSI で拡張した保護表を検査

2026-12-29。[Microsoft PE metadata の GFIDS と export suppression](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata) と [PE 仕様の GuardFlags](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#load-configuration-layout) を参照。手順 337、型 257 の自作 DLL に、5 個の予約欄、5 バイト幅の関数表、16 バイト境界の公開関数 3 件、GuardFlags 0x10017500 を組み合わせる。保護機能を実際に有効にするフラグや遅延読み込みの IAT、longjmp のエントリ、アドレスを取得した import thunk はない。TLS コールバック、クッキー、動的に取得した関数と移動後の呼び出し検査を併用する。

`tools/msiguard-probe` はこの自作の未署名 DLL だけの生成手順。LLVM 18.1.3 はリンカー自身が作った 4 バイト幅の表とフラグを想定しており、当初 5 バイト版を直接指定したときは 2 項目に警告が出た。そこで中間出力にアセンブラーの RVA 宣言の 5 バイト表と通常の 4 バイト表の両方を作る。前提となる PE 形式、位置、全 7 エントリの一致・昇順、属性、整列を検査してから最終出力に 5 バイト版の参照とフラグを設定する。表の VA にある DIR64 再配置を保つ。最終 DLL は最初の検査用の生成結果と両 ISA とも同一バイト列。受け取った PE やロード時の書き換えには使わない。

### Winsock のオプション

2026-12-29。[getsockopt](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-getsockopt)、[setsockopt](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-setsockopt)、[SOL_SOCKET の各項目](https://learn.microsoft.com/en-us/windows/win32/winsock/sol-socket-socket-options)、[IPPROTO_IPV6 の項目](https://learn.microsoft.com/en-us/windows/win32/winsock/ipproto-ipv6-socket-options) を参照。SO_TYPE と TCP の SO_ACCEPTCONN はエンドポイントの状態を返す。通常は 4 バイト。UDP の IPV6_V6ONLY の返却サイズについては下記を参照。SO_EXCLUSIVEADDRUSE は bind 前だけ変更可能で、同じセッションで占有済みのポートへ bind すると 10013 を返す。共有 bind は未実装で許可しない。[Windows の IPv6 専用の既定](https://learn.microsoft.com/en-us/windows/win32/winsock/dual-stack-sockets) を維持し、デュアルスタックの要求は 10045 で拒否する。

SO_RCVBUF は既存のキューの中で 1～4096 バイトまでを使用可能とする独自の上限。上限を超える要求と受信済みのバイトを捨てる縮小は 10055、0 と負数は 10022。TCP は空きに応じて部分送信し、空きがなければ待機または 10035。待機中の容量拡大でも再評価する。UDP は収まらないデータグラムを単位ごとに落とす。SO_SNDBUF、タイムアウト指定などは未実装。

### Winsock の複数バッファー

2026-12-29。Windows 11 向けの [WSASocketW](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasocketw) と [WSASocketA](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasocketa) の同期ソケットを実装した。プロバイダー指定なし、グループ 0、フラグ 0 または WSA_FLAG_NO_HANDLE_INHERIT のみ。既存のセッション内のソケットは所有者固定で、既定のハンドル継承には未対応。重複 I/O、完了ルーチンや未対応のフラグは成功させない。

[WSASend](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend)、[WSASendTo](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasendto)、[WSARecv](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv)、[WSARecvFrom](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecvfrom) の同期処理は [WSABUF](https://learn.microsoft.com/en-us/windows/win32/api/ws2def/ns-ws2def-wsabuf) の配列を 1 回の仲介要求にまとめる。両ゲストとも 16 バイトごとに長さ 4 バイトとオフセット 8 のポインターを読む。1～16 個。キューを消費する前に各転送先と出力欄を検査。実際に転送する最大 4096 バイトの残りに各長さを制限し、総長の 32 ビット加算を避ける。TCP は空きに応じた部分転送、UDP はデータグラム単位。長すぎる UDP 送信は 10040。受信で収まらない部分は MSG_PEEK 以外で破棄し 10040 を返す。参照先が仮想メモリ外の場合の異常停止を含めたエラーの完全一致は未確認。

### ソケットの重複 I/O と取り消し

2026-12-29。Windows 11 の [Winsock の重複 I/O](https://learn.microsoft.com/en-us/windows/win32/winsock/overlapped-i-o-2)、[WSARecv](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv)、[WSAGetOverlappedResult](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsagetoverlappedresult)、[CreateIoCompletionPort](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport)、[CancelIoEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex)、[closesocket](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket)、[MS-ERREF の状態値](https://learn.microsoft.com/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) を参照。

通常の socket と WSA_FLAG_OVERLAPPED で指定した WSASocketA/W が対象。accept した側もリスナーの属性を継ぐ。WSASend、WSASendTo、WSARecv、WSARecvFrom を同期と非同期の両方で扱う。受理時にワーカーが宛先の WSABUF 配列を写し取り、データは完了時に書く。即時バイト数のポインターは保持しない。仲介に渡す宛先は検査済みループバックのポートだけ。ゲストのポインターをホストで逆参照しない。イベント、完了キー、完了通知の抑制、キャンセル、要求スロットをファイルやパイプと共通化した。1 プロセス当たり合計 16 件。未完了は 997、待たない結果照会は 996、取り消し完了は 995。完了ポートからの取得まで状態を保留する場合はスロットを再利用しない。

非同期のフラグは 0 のみ。完了ルーチン、重複 I/O を指定しなかった WSASocket に OVERLAPPED を渡す場合、外部通信、OS と同じスケジューリングやリセット時の正確な通知順は未対応。WSAGetOverlappedResult の待機には専用の手動リセットイベントを用いる。完了ポートに関連付けイベントなしで発行した場合はキューから取り出す。IPV6_V6ONLY の照会には入力長 4 以上を使い、TCP は 4、UDP は 1 バイトを返す。入力長 1 の場合の挙動は別途比較する。

### Winsock のイベントによる待機

2026-12-29。[WSACreateEvent](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsacreateevent)、[WSASetEvent](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasetevent)、[WSAResetEvent](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsaresetevent)、[WSACloseEvent](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsacloseevent) は既存の手動リセットイベントを利用する。[WSAWaitForMultipleEvents](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsawaitformultipleevents) は共通の待機集合を使い、最大 64 件。

[WSAEventSelect](https://learn.microsoft.com/en-us/windows/desktop/api/winsock2/nf-winsock2-wsaeventselect) はソケットを非ブロッキングにし、仲介プロセス内でイベントへの参照、通知対象、通知可能な事象と発生済みの記録を別々に持つ。[WSAEnumNetworkEvents](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsaenumnetworkevents) は 44 バイトの結果を返し、記録の消去と指定イベントのリセットを同じ要求で行う。イベントの指定がなければ信号を変えない。入力または受理の再試行で残っているデータや未受理の接続を再通知する。書き込みは初回と送信が 10035 で失敗した後の空き通知。TCP の通常の切断は受信済みのバイトを取り出してから通知。accept はリスナーの通知対象とイベントを引き継ぐ。通知を解除してからブロッキングへ戻す。

仮想 TCP の接続判定はその場で行う。FD_CONNECT と FD_CLOSE のエラー欄、通知順、FD_WRITE の発生時刻は実 Windows との詳細比較が残る。緊急データ、アドレス変更や経路変更の通知は扱わない。

### IPv6 のインターフェースと経路

2026-12-29。Windows 11 26H2 の x64、ARM64 向け。Winsock が利用できる 127.0.0.1/32 と ::1/128 を [GetAdaptersAddresses](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getadaptersaddresses) の同じインターフェースで返す。AF_UNSPEC は両方、AF_INET と AF_INET6 は各 1 件。サイズ照会と書き込みで同じ配置手順を使う。[SOCKET_ADDRESS](https://learn.microsoft.com/en-us/windows/win32/api/ws2def/ns-ws2def-socket_address) は末尾の整列用の余白を含めず、[SOCKADDR_IN6_LH](https://learn.microsoft.com/en-us/windows/win32/api/ws2ipdef/ns-ws2ipdef-sockaddr_in6_lh) は 28 バイト。アダプターの両有効フラグ、メトリック、インデックスを設定する。IPv4 専用の GetIpAddrTable は従来通り。

[GetBestInterfaceEx](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getbestinterfaceex) の IPv6 問い合わせではスコープと宛先 16 バイトだけを iphlpsvc のポートに渡す。サービス側は稼働中のアダプターから優先状態のユニキャストを調べ、プレフィックスの最長一致を選ぶ。仲介側は成功応答をセッション固有の宛先・インターフェースと再照合する。直接照会にも同じ到達範囲を適用した。非ゼロのフロー情報は未対応の 50、スコープ指定、外部宛て、IPv4 射影アドレスはこの構成で経路なしの 1003。ホストのアダプターや接続経路は公開しない。

### x64 の volatile アクセス情報

2026-12-29。Windows 11 26H2 向け。[MSVC 14.51 と従来の /volatileMetadata](https://learn.microsoft.com/en-us/cpp/build/reference/volatile?view=msvc-180) では、x64 のメモリ操作を ARM64 でエミュレートする際の最適化用にこの情報を生成する。[Microsoft の PE32+ ヘッダー宣言](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h) と [LLVM 18.1.3 の COFF 宣言](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/include/llvm/Object/COFF.h) で、320 バイト版 Load Config のオフセット 256 にある 8 バイトの VA を確認した。

両 Linux ホストで x64 のゲスト操作を命令順に完了させ、最適化を適用しない。ゲストの VA と参照先のバイトは再配置後のまま保持する。このローダーで受け付ける条件は、参照先の先頭 4 バイトが 4 バイト境界にあるファイル由来の読み取り専用領域に収まり、他のディレクトリ、Guard CF の関数表・インポート表・呼出スロットと重ならないこと。内部形式は公開仕様で確認できず、最適化用の下位レコードは解釈しない。将来これを利用する際は全件の形式と範囲の検査、メモリ順序の再検証が必要になる。ARM64 の同フィールドは引き続き非ゼロを拒否する。

## 保存領域の読み取り専用検査

2026-12-29、対象は Windows 11 26H2 日本語版 26300.10253。製品の有無は [MsiEnumProductsW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsw)、[ProductName](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfow)、[MsiQueryProductStateW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryproductstatew) の INSTALLSTATE_DEFAULT を順に照会する。SCM は [OpenServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openservicew) の失敗 1060 と [QueryServiceStatusEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) が返す状態を区別する。どちらもファイルの存在とは独立。

`--state-scope TENANT/SESSION --inspect-state FILE [--args STRING] READER` は自作の検査 PE 1 本専用。所有者、モード、リンク数、パス、保存データのスコープを通常と同じ規則で検査する。[共有ロック](https://man7.org/linux/man-pages/man2/flock.2.html) と O_RDONLY、[seccomp](https://www.kernel.org/doc/html/latest/userspace-api/seccomp_filter.html) で仲介側からの書き込みと同期を禁止し、変更が生じたら保存前に停止する。[許可する照会](../src/inspectstate.h) を限定し、作成、切り詰め、書き込み権、サービス起動や MSI の実行は認めない。

64 KiB の読み取り要求は通常の通信予算を超える。そこで独自の IBSERVICE の IbGetFileSha256 で仲介側に既存の読み取りハンドルを渡し、最大 32 MiB の 1 ファイルを 1 回だけ SHA-256 で検査する。アーカイブは先頭のずれを補正し、各ページの CRC と読み取り上限を適用。返すのは 32 バイトの結果のみ。カーソルを変更しない。8192 バイト以下では [ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile) と [BCryptHashData](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcrypthashdata) をゲストからも使い、両経路を比較する。CPU と通信の上限は維持した。

## MSI のローカル保存とサービス開始

2026-12-29。対象は日本語版 Windows 11 26H2 26300.10253。[Windows Installer 5.0 のキャッシュ変更](https://devblogs.microsoft.com/setup/changes-to-package-caching-in-windows-installer-5-0/) に合わせ、埋め込み CAB を含めて MSI を保存する。署名の検証は別課題。サポートしている機械単位の RegisterProduct で、従来は 32 KiB の展開バッファ内に原本が収まるものに限られていた。

[仲介側](../src/installstore.h) はサービスと製品を含むマニフェストを事前照合する。最後の領域が Installer\Local.msi、長さがロック中の媒体と一致し、サービスの実行ファイルと異なる場合にだけ、仲介側で原本をコピーする。前半は CAB 展開データ、後半は媒体とする。両者が 64 KiB のページを共有する場合も、境界での埋め草を挿入しない。入力用の FD、コピー元、長さ、転送先は仲介側が決め、進捗が一致する 1 要求で最大 256 KiB を処理する。読み取りエラーでは未公開の取引を破棄。サービス起動時の参照イメージ照合、ページ CRC、時間・CPU と既存のパイプ上限を維持する。仲介側が原本を読むため、ゲストへのパッケージ読み取り許容量は増やさない。

従来のパッケージ領域に加え、`--package-mib 512` で 512 MiB の保存枠を明示選択できる。ゲストが提出できる展開データは最大 256 MiB、原本は最大 256 MiB。保存枠の合計で再検査する。ファイルの署名バイトで容量とスコープを区別する既存形式を使用し、過去の保存先を自動拡張しない。未登録製品、別ユーザーのキャッシュ、修復やアンインストールの互換性は保証しない。

[テスト用の媒体生成](../tests/msicache/extent.c) は [MS-CFB 13.0 の v3 ヘッダー、FAT、DIFAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/53989ce4-7b05-4f8d-829b-d08d6148375b) を使い、既存の自作サービスのストリームを変更せずに空きセクターを増やす。読み戻しは仲介実装を使わず、保存領域のページごとの CRC 欄を飛ばしながら入力と比較し、最終ページの余白も検査する。

## MSI からの依存サービスと説明

2026-12-29、Windows Installer 5.0、日本語版 Windows 11 26H2 26300.10253。[ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table) の Dependencies は [Formatted](https://learn.microsoft.com/en-us/windows/win32/msi/formatted) の `[~]` を U+0000 に展開し、仲介側で終端 2 個を含む MULTI_SZ を再検査する。元の表記と順を保ち、自己参照、大小文字だけの重複、途中の空要素、不正な長さを拒否。今回の対象は通常名のサービス 1～4 件とリテラルの説明文。サービスグループ、任意の式、別のアカウントとコマンドは未対応。

開始を伴う場合は同一セッションのサービス管理テーブルを準備、起動直前、公開時に調べ、[依存先がない場合 1075、停止している場合 1068](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew) を区別する。失敗時に MSI から見える結果は 1603。状態保存形式は依存先のある束縛済みサービスだけが第 3 版を使う。旧形式で依存先が増えることはない。保存するのは設定だけで、実行権・ハンドル・起動中の状態は含まない。[QUERY_SERVICE_CONFIGW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-query_service_configw) のオフセット 40 に対応する文字列と [SERVICE_DESCRIPTIONW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_descriptionw) は検査後にゲストのアドレスに直す。

## 登録済み Windows サービスの再起動

2026-12-29、日本語版 Windows 11 26H2 26300.10253。[StartServiceW の依存関係](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew) と [SetServiceStatus](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-setservicestatus) を参照。`--state-scope SCOPE --package-mib N --state VOLUME --process-image-dir 3 GuestApp --boot-network-service CLIENT HOST JOB` は明示したセッションで自作 Windows サービス 1 本を再起動する。サービス名、保存先、全バイトを別に指定した承認済み PE と照合し、保存領域からワーカーへ渡す。MSI 媒体の同時指定は拒否。外部 DLL の検索権限は渡さない。

まず共有プロセスの 4 サービスが開始し、依存先が揃った時点で登録済みサービスを開始する。ハンドラー登録、終了状態、停止要求を受けられることと実際の RUNNING 報告を再確認してから制御側を開始する。終了は逆順。これは起動時の明示的な構成であり、任意のサービスの自動起動、ホストのサービス登録や依存グラフ全般は未実装。

## 保存したサービスからネットワーク情報を取得

2026-12-29、日本語版 Windows 11 26H2 26300.10253。自作 PE の ServiceMain から [DnsQuery_W](https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsquery_w)、[GetBestInterfaceEx](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getbestinterfaceex)、[GetNetworkConnectivityHintForInterface](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getnetworkconnectivityhintforinterface)、[WinHttpDetectAutoProxyConfigUrl](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpdetectautoproxyconfigurl) を呼ぶ。結果は同じセッションの別の Windows プロセスが生成する。登録済みサービスを明示的に再起動する際、承認済み画像を受領しハンドラーを登録した段階でこの 4 種を許可する。インストール処理中の未公開サービスでは許可しない。

仲介側が通信路から送信元を特定し、返送先を保持する。ポート、通番、要求の長さと応答値を検査する。各照会の 5 秒と起動全体の 30 秒のうち早い方が期限。データの問い合わせによってゲストが開始期限を更新することはできない。外部の名前解決、レジストリの利用、ソケットの作成とインストーラーの呼び出しは許可しない。

### 稼働中と停止中の照会

2026-12-29。起動後も、先に開始した依存サービスを自身の停止報告まで利用できるようにした。1 プロセスが同時に出せる要求は 1 件。処理中にもう片方が要求した場合、送信元専用の領域に残して順番に処理する。別の要求を待っている間に新たに届いた同じ側の重複要求や、インストール処理の入れ子は受理しない。制御側の終了時にサービスの照会が進行中なら、その照会の期限を維持し、応答後も停止処理全体の 10 秒を延長しない。

## 保存したサービス専用の名前付きパイプ

2026-12-29、日本語版 Windows 11 26H2 26300.10253。[パイプ名](https://learn.microsoft.com/en-us/windows/win32/ipc/pipe-names)、[アクセス制御](https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights)、[ConnectNamedPipe](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-connectnamedpipe)、[サーバー PID](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnamedpipeserverprocessid) と [クライアント PID](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getnamedpipeclientprocessid) を参照した。

`--service-pipe SERVICE/ENDPOINT` は `--boot-network-service` 専用。信頼する起動側が 2 要素を明示して、`\\.\pipe\ProtectedPrefix\Administrators\SERVICE\ENDPOINT` の 1 名だけを許可する。英数字・ハイフン・下線を受け付け、英字の大小を同一視する。登録名と SERVICE の一致、独立した参照 PE との照合、ワーカーごとの操作権を確認する。再起動したサービスだけがサーバーを作成でき、操作側だけが開ける。共有サービス、インストール処理中のサービス、継承や再発行は許可しない。通常のパイプ名の規則は変えない。

自作の限定プロファイル。保護されたパイプのアクセス制御を Windows の管理者トークン、DACL、偽装の一般実装としては扱わない。ReadFile と WriteFile はサービス側ハンドルの種類と名前を確認し、専用のパイプ処理で完結する。ファイル操作への転送はしない。認証情報、実ホストの IPC と外部接続は扱わない。

### 非同期パイプを使うサービス

2026-12-29、日本語版 Windows 11 26H2 26300.10253。[非同期の名前付きパイプ](https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-server-using-overlapped-i-o)、[CreateIoCompletionPort](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport)、[CancelIoEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex) と [GetQueuedCompletionStatus](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus) を参照。

明示的に許可した名前のサーバー側ハンドルに限り、重なり合う I/O の開始、取り消しと完了ポートへの関連付けを受け付ける。完了通知と要求の回収はサービスのプロセス内に閉じる。別種のハンドルを渡した場合にファイル、ディレクトリ通知やソケットの共通処理へ転送しない。キャンセル依頼を出しても完了通知を消費するまでは同じ OVERLAPPED を再使用しない。

### MSI 内の DLL の読み取り専用検査

2026-12-29。日本語版 Windows 11 26H2 26300.10253 が比較対象。[Windows Installer の Type 1](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1) の Source は Binary のキー、Target はエクスポート名。[PE32+](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) のロード条件を登録や実行の前に調べるため、専用の入口を追加した。

`--inspect-msi-action MEDIA BINARY_KEY EXPORT HOST.exe` を単独で使用する。所有者専用の読み取り媒体と、ホスト役の自作 PE を指定する。後者で通常の Machine と DLL 配置条件を選択する。seccomp 適用済みのワーカー 1 個に上限 8 MiB の非実行領域を予約する。プロセスのアドレス空間は 32 MiB 以下。仲介側は媒体読み取り、読了通知、診断だけを受理する。読了後は診断に限定する。通常と同じ PE 検査・インポート解決と指定した直接エクスポートの照合を行い、TLS 呼出し、DllMain、命令実行の前に終了する。媒体に書かれたコードをホスト命令として実行する機構もない。

この検査は署名、利用権、動作、導入や実行承認を判定しない。通常のサービスは別途渡した参照 DLL と Binary の全バイトが一致しなければロードに進まない。検査でその許可を発行・保存する手段はない。検査と通常サービスが共有するのは長さ制限付きのストリーム取得処理。通常サービスと同様、PE の全仕様に対応するまでは最初の非対応項目で停止する。

### 未使用の CastGuard 初期値

2026-12-29、Windows 11 26H2 26300.10253 日本語版。[PE の CFG メタデータ](https://learn.microsoft.com/en-us/windows/win32/secbp/pe-metadata) と [IMAGE_LOAD_CONFIG_DIRECTORY64](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-image_load_config_directory64) の CastGuardOsDeterminedFailureMode は、通常の CFG の検査と分岐用の欄から区別する。仕様には OS 依存の動作の詳細がない。非アクティブ時に読み取り専用の独立したゼロの予約先があることを媒体で観測したため、この組み合わせだけを追加した。重複、重なり、整列、書き込み可能な位置と不正な非ゼロ値は拒否する。予約先は従来の未対応診断へ結び、CastGuard 有効指定も引き続き拒否する。CastGuard 自体の実装は未了。

### ARM64 の復帰位置

2026-12-29、日本語版 Windows 11 26H2 26300.10253。[Arm64 の例外処理](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170) の非圧縮形式で 0xec は MSFT_OP_CLEAR_UNWOUND_TO_CALL。復元対象の命令範囲でこの指定があれば、LR を PC に戻し、CONTEXT_UNWOUND_TO_CALL だけを落とす。次の例外探索で通常の戻りアドレスに対する 4 バイトの引き戻しを行わない。通常フレームでは従来どおり同ビットを立てる。隣接するトラップ、マシン、CONTEXT、EC の特殊形式は未対応。[RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind) の実機比較には自作の関数表とスタックを使用する。

### ローカルな例外ハンドラーの検索

2026-12-29。日本語 Windows 11 26H2 26300.10253 を対象に、[x64 の言語固有ハンドラー](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170)、[Arm64 の例外処理](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170)、[Microsoft の公開 ABI のフィールド定義](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h)、[RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind) と [RaiseException](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raiseexception) を参照。

不変の関数表を全件検査してから例外ハンドラー RVA を検索する。C の既知のインポートがあれば従来どおり対応するサンクとスコープ表の整合を要求する。これと独立に、C のサンクを持たない画像で、同じ画像内の別の検査済み RX 関数の先頭を指す場合を扱う。私有データを C のスコープ数として解釈しない。仮想巻き戻しはゲスト内の関数とデータのアドレスを返すだけで呼び出さない。

例外検索時にはゲストスタックに DISPATCHER_CONTEXT と復元結果の複製を作る。ARM64 は x19～x29 と V8～V15 の下位 64 ビットを別途渡す。呼び出し先は検査された Windows ゲストコード。戻り値 1 で検索を続け、0 で継続可能な元のコンテキストを検査して復帰する。入れ子の検索、終了ハンドラーを要する転送、衝突時の巻き戻しは未対応として停止する。OS が扱う任意の例外ハンドラーや混在形式の一般対応は未了。

### 分割した関数と ARM64 の復帰

2026-12-29、日本語版 Windows 11 26H2 26300.10253。[x64 の UNW_FLAG_CHAININFO](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170#chained-unwind-info-structures) は検査済みの先行エントリーの開始、終了、巻き戻し RVA が全部一致する場合に処理する。開始位置の降順、フレームレジスターとバイアスの一致、16 回の連結上限、命令数上限を確認。継承する分割領域には追加のスタック確保を許可しない。途中の命令を復元するのは先頭の領域だけで、親の保存情報は最後まで適用する。例外ルーチンは主エントリーから引く。

PE のヘッダーで観測した 2 件は対象を限定した。分割領域でプロローグ長がゼロの場合、先頭で保存済みの UWOP_SAVE_NONVOL を認める。UWOP_SET_FPREG のバイアスはヘッダーの値だけで計算する。通常ゼロの予約欄は、その同じ値が重複して記録された場合も認め、それ以外は拒否する。この 2 件は全リンカーへの一般化を保留する。

[Arm64 例外処理の圧縮形式と pac_sign_lr](https://learn.microsoft.com/en-us/cpp/build/arm64-exception-handling?view=msvc-170) と [Arm の HINT の下位互換性](https://developer.arm.com/community/arm-community-blogs/b/tools-software-ides-blog/posts/code-reuse-attacks-the-compiler-story) を参照。既存の Armv8.0 ゲストは FEAT_PAuth 非搭載。PACIBSP と AUTIBSP はその構成での HINT の扱いを実装し、圧縮形式 CR=2 と展開形式 0xfc に命令位置を計上する。署名の生成・検証やアドレスのビット除去は行わない。ポインター認証必須の構成には未対応。RETAB は引き続き未対応命令として拒否する。

### エピローグとインポート領域の照合

2026-12-29。Windows 11 日本語版を対象に [x64 の例外処理](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170) と [プロローグとエピローグ](https://learn.microsoft.com/en-us/cpp/build/prolog-and-epilog?view=msvc-170) を参照。UNWIND_INFO v2 の符号化については LLVM で公開された [2024 年 9 月の議論](https://lists.llvm.org/pipermail/llvm-commits/Week-of-Mon-20240923/1464772.html) と [補足](https://lists.llvm.org/pipermail/llvm-commits/Week-of-Mon-20240930/1468846.html) を併用。先頭の UWOP_EPILOG から長さ、末尾指定、各末尾相対位置を読み、プロローグとの分離、順序、重複、パディングを確認する。固定フレームを解放した位置からの非揮発レジスターの POP と末尾の制御移動先頭 1 バイトに限り、保存順と命令幅から復元位置を計算する。未対応の組み合わせは停止する。

[PE/COFF の import directory](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#import-directory-table) の検証で、DLL 名の直前に同じ DLL の記述子 RVA が各関数 1 件ずつ並ぶ媒体を観測した。これは仕様上の必須項目とは見なさない。既に検証した名前または序数のスロット数、記述子の所属、連続性と既存範囲との重なりを確認できた列だけを追加で許可する。外部のアドレスとしては使用しない。

### 保存済みプログラムの読取専用検査

2026-12-29。Windows 11 の [PE 配置とデータディレクトリ](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) を対象とする。`--state-scope T/S --inspect-program STATE RELATIVE_PATH` は通常の EXE ローダーの入力だけを変える専用の起動経路。外部から読み込む検査用の PE、DLL の検索、承認原本の指定を受け付けない。起動引数にある相対パスの 1 ファイルだけを従来の読取専用ボリュームから読み取る。所有者、スコープ、共有ロック、ファイル名、読取権限、共有制限、パッケージのページごとの CRC と読取予算を確認する。

隔離後のワーカーは仲介側が固定したファイルを先頭から 1 回だけ読める。上限は通常 8 MiB、`--large-exe` 指定時 26 MiB。大容量を明示した場合もアドレス空間 32 MiB、CPU 2 秒の上限は同じ。ゲストの追加スタックやヒープは用意しない。最後の応答後は診断以外の仲介要求を禁止する。ワーカーの非実行領域にあるバイト列を `load_set` に渡し、TLS コールバック、エントリーポイント、命令の実行に進まず終了する。`--inspect-state` で自作 PE を使ってハッシュと登録状態を調べる操作や、原本を照合してサービスを起動する操作とは別に扱う。

### セッション内の IPv4・IPv6 経路表とユニキャスト

2026-12-29、Windows 11 64 ビット版。公開の [MIB_IPFORWARD_ROW2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_ipforward_row2) と [MIB_UNICASTIPADDRESS_ROW](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_unicastipaddress_row) をそれぞれ 104、80 バイトとして格納する。表の先頭 8 バイトに件数とパディングを置き、アドレスは 28 バイトの SOCKADDR_INET として扱う。新しい呼び出しごとに専用のゲストヒープ領域を割り当て、[FreeMibTable](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-freemibtable) はこの種別の先頭だけを解放する。

- [GetIpForwardTable2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getipforwardtable2) と [GetUnicastIpAddressTable](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getunicastipaddresstable) はゲストのアドレスファミリーごとに経路があることを確認する。ネットワークサービス起動時には、既存の iphlpsvc に送る。返すアドレスは 127.0.0.1/32 と ::1/128 だけ。作成時刻は同じセッションの全ワーカーが共有する起動時刻を用いる。外部接続や Linux の経路照会は行わない。
- [GetIpForwardEntry2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getipforwardentry2)、[GetUnicastIpAddressEntry](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getunicastipaddressentry) は LUID を先に参照し、未指定のときインデックスを照合する。[GetBestRoute2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getbestroute2) はこの 2 経路について入力側の宛先、任意の送信元とインターフェイスを検査し、選択した行と送信元を返す。既定経路はない。並べ替えオプションや IPv6 フロー情報は 0 に限る。
- [InitializeIpForwardEntry](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-initializeipforwardentry) と [InitializeUnicastIpAddressEntry](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-initializeunicastipaddressentry) は新規行を初期化する。アドレスや経路の追加、通知、転送は別途検証を要する。

### 機能と構成要素の照合

2026-12-29。[Feature](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[Condition](https://learn.microsoft.com/en-us/windows/win32/msi/condition-table)、[FeatureComponents](https://learn.microsoft.com/en-us/windows/win32/msi/featurecomponents-table)、[Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table) の関係を `msifeatures` で照会する。動作条件とキー、属性、レベルを読み取り、プロパティの値やカスタム動作の引数は取得しない。`msiplanslots` は自作の `msislots` と同じく 32 件の公開 API 名について、同じプロセス内で番号と名前を照合する。取得したアドレスを呼び出さず、出力も数値の一覧に限定する。

### 機能の選択と状態の照会

2026-12-29、Windows Installer 5.0 の [Feature](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[Condition](https://learn.microsoft.com/en-us/windows/win32/msi/condition-table)、[FeatureComponents](https://learn.microsoft.com/en-us/windows/win32/msi/featurecomponents-table)、[Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table)、[条件式](https://learn.microsoft.com/en-us/windows/win32/msi/conditional-statement-syntax)、[CostFinalize](https://learn.microsoft.com/en-us/windows/win32/msi/costfinalize-action)、[MsiGetFeatureStateW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturestatew) を参照した。

新規セッションで明示的に渡された読み取り専用の圧縮媒体を対象にする。コスト計算で決まった機能と構成要素を個別に記録する。機能は最大 16、構成要素は 64。インストール処理の上限と読み取り専用の上限は分離する。条件によるレベル変更、INSTALLLEVEL、無効な祖先、複数の機能に属する構成要素、構成要素自身の条件を順に確認する。親の循環、不明な参照、複数条件の同時成立、未対応のオプションや属性はエラーにする。

確定後は & と ! で機能の予定と現在の状態、$ と ? で構成要素の状態を照会できる。未確定、未選択、未知の名前の違いは自作媒体で参照 Windows と照合する。既存製品の変更、ソースからの実行、広告、変換、ADDLOCAL や REMOVE を含む任意のインストール条件は未対応。

### 選択したファイルだけを保存する

既存の自作サービスとは要求を分けた。`IbSelectPackageFilesW` は独自の仲介 API。クライアントは読み取り専用の D:\Package.msi と単一の限定した公開プロパティを渡す。先頭の `+` はこの試験で AppSearch を先に要求する指定。通常の Windows Installer のオプションに加えない。専用サービスにだけ選択展開を許し、インストールの実行、登録、カスタムアクションの実行は要求できない。旧サービスは未知の要求を拒否する。

CAB の非選択ファイルも境界と展開内容を検査する。後続ファイルの辞書を維持し、選択したファイルだけを連続した保存領域に書く。途中の破損、選択が空、既存の保存内容との衝突は巻き戻す。通常のインストール経路の判定や許可リストは変更しない。

### 異なるビット数のカスタムアクションを区別する

2026-12-29、Windows Installer 5.0 の [64-Bit Custom Actions](https://learn.microsoft.com/en-us/windows/win32/msi/64-bit-custom-actions)、[Type 1](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[PE 仕様の Export Directory](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-edata-section-image-only) を参照。64 ビットの MSI でも個々の DLL の Machine とオプションヘッダーを確認する。

`--inspect-msi-export` は専用ワーカーで媒体の読み出しを閉じた後、DLL 属性、ヘッダーとセクション、インポート宣言、最大 4096 個の名前とアドレスの表、指定した直接エクスポートを確認する。名前は大小文字を区別して昇順を確認。順序数表をアドレス表の添字として扱い、転送、データ、仮想末尾、書き込み可能なコード、ARM64 の非整列を拒否する。実行コードには制御を渡さない。PE32 の宣言を扱うために、PE32+ 用の `--inspect-msi-action` やロード時の許可条件を緩和しない。

### サービスを登録する権限を持つ 4 セッション

通常の `--system-services` のテストに加えて `--install-service` の実際のクライアントと仲介経路を使う。セッションごとに状態、読み取り専用の MSI、実行を許す 2 本の DLL の原本、入出力を個別に渡す。自作サービスの名前と相対パスは 4 セッションで同じにする。全クライアントが準備完了するまでインストールを進めず、全員が確認を終えるまで名前付きオブジェクトを解放しない。名前が存在しない瞬間に検査して誤って合格するのを避ける。

再オープン時は異なる ISA のクライアントで保存内容と登録を照合する。隣のセッション用の実行イメージを渡した起動は拒否し、対応するイメージだけで停止中、実行中、停止中の順に確認する。サービスの登録と製品の登録は独立して扱う。さらに同一顧客の別セッションと別顧客の両方について、スコープを入れ替えた試行の前後で保存先全体を比較する。

### 資源上限の読み戻し

2026-12-29。Linux [getrlimit / prlimit](https://man7.org/linux/man-pages/man2/getrlimit.2.html)、[mmap](https://man7.org/linux/man-pages/man2/mmap.2.html)、[seccomp filter](https://www.kernel.org/doc/html/latest/userspace-api/seccomp_filter.html) を参照。設定直後にソフトとハードの両上限を再照会し、継承した厳しい方を超える場合は起動を拒否する。非対話のインストール試験ではワーカー 2 個と仲介 1 個それぞれで CPU 2 秒、アドレス空間 32 MiB 以下。全体の cgroup 制限と実測 RSS は別に評価する。フィルター適用後の直接の上限操作も禁止する。

### 独立した 2 媒体の同じ名前のレコードを比較する

2026-12-29。[MS-CFB 仕様](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/53989ce4-7b05-4f8d-829b-d08d6148375b)、Windows Installer 5.0 の [Binary](https://learn.microsoft.com/en-us/windows/win32/msi/binary-table) と [_Streams](https://learn.microsoft.com/en-us/windows/win32/msi/-streams-table)、Linux の [pread](https://man7.org/linux/man-pages/man2/pread.2.html) と [stat](https://man7.org/linux/man-pages/man2/fstat.2.html) を参照した。

試作でゲストの標準出力に約 420 KiB を流したところ、両リーダーとも 65536 の IPC 予算で停止した。この試作は配布に含めない。ゲストは固定済みの msidigest で Binary 行を検査して長さと SHA-256 を返す。別途、明示した 2 組の媒体とレコードの識別値をホスト側で照合する。

比較専用の `tools/record-source` が生成する補助プロセスは PE の実行系を持たない。入力は所有者専用 0400 の単一リンクの通常ファイル、出力はパイプ限定。追加の FD は継承しない。指定した媒体の全体と、4 MiB 以内の `Binary.<key>` の双方の SHA-256 を検証するまでバイトを出さない。専用の seccomp フィルターは標準入力の位置指定読み取り、標準出力への書き込み、終了だけを許す。CPU 上限 8 秒、アドレス空間上限 32 MiB。通常のゲストや仲介プロセスの出力権限と予算は変更しない。

`tools/compare-msi-record` は 2 プロセスの出力を匿名パイプで比較する。両プロセスの終了値、全バイトの一致、媒体の不変性を要求する。内容が同じ MSI 同士は比較の入力にできない。操作者が信頼できる別経路で媒体とレコードの識別値を確認する必要がある。比較結果を実行許可リストに追加しない。

### Windows Installer の ANSI 版の状態とディレクトリ

2026-12-29。Windows Installer 5.0 の [MsiGetComponentStateA](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetcomponentstatea)、[MsiGetFeatureStateA](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturestatea)、[MsiGetSourcePathA](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetsourcepatha)、[MsiGetTargetPathA](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigettargetpatha) を追加。順序数は参照 PE [msiplanslots](../tests/msiplanslots/observed.txt) の 50、57、75、79。番号 56 は引き続き未定義。

A と W は同じコスト計算結果を読み、既存の CP932 変換でキーとパスを変換する。A の戻り長は終端を除くバイト数。壊れた多バイト列は状態を書き換える前に拒否する。外部圧縮媒体にホストのソースディレクトリを割り当てない。未実装の文字の変換、保守インストール、再コスト計算中の完全な一致は未検証。

### 既存の Linux 権限の持ち越しを防ぐ

2026-12-29。親の実効権限が空とは限らない。`prepare_process` は [no_new_privs](https://man7.org/linux/man-pages/man2/PR_SET_NO_NEW_PRIVS.2const.html) を設定し、読み戻しの値も検査する。次に [capget と capset](https://man7.org/linux/man-pages/man2/capget.2.html) の ABI v3 で、現在スレッドの effective、permitted、inheritable の上位と下位を全て空にする。既に空なら変更は不要。取得失敗、変更後の不一致、想定外の ABI は起動前に拒否する。[ambient](https://man7.org/linux/man-pages/man7/capabilities.7.html) は permitted と inheritable の共通部分に制限される。既存の dumpable 無効化、コア禁止、CPU とアドレス空間の上限、FD の制限、seccomp を併用する。

本体、座席プロセスと原本読み出し用の補助プログラムに適用。UID、グループ、bounding set は変更しない。Kubernetes で runAsNonRoot と capabilities.drop=ALL は引き続き必要。同じ Linux UID を使う他のホストアプリの保護や、本番の顧客間隔離の証明には使わない。番号は Linux v6.12 の [x86-64](https://github.com/torvalds/linux/blob/v6.12/arch/x86/entry/syscalls/syscall_64.tbl) と [AArch64 が使う共通の表](https://github.com/torvalds/linux/blob/v6.12/scripts/syscall.tbl) で確認。

### 条件式の未定義の名前と状態未確定を区別する

2026-12-29。Windows Installer 5.0 [MsiEvaluateCondition](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msievaluateconditionw) と [条件式](https://learn.microsoft.com/en-us/windows/win32/msi/conditional-statement-syntax) を参照。公開照会では初期状態の名前と未定義の名前は空文字列。CostInitialize と FileCost 後の既知の機能とコンポーネントは -1、CostFinalize 後は確定したインストール状態と操作を使う。空文字列と数値 -1 では真偽と比較結果が異なる。構文エラーは 3。内部の実行順とファイル選択には確定前と未解決の状態を許可しない。

### MSI の DLL 初期化失敗を特定する

2026-12-29。Windows の [DllMain](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain)、[ローダーロック下の制限](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-best-practices)、[GetLastError](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-getlasterror) を参照。DLL_PROCESS_ATTACH 中の DllMain が偽を返した場合に、仲介した Win32 API が最後に生成したエラーを表示する。直前の API のエラーと初期化拒否には必ずしも因果関係がない。初期化時のエラーがなければ従来の短い診断を維持する。

MSI の許可済みアクションに限定し、API 名はランタイム内の定義から選ぶ。ゲストが渡した文字列、アドレス、プロパティ、呼び出し履歴を記録しない。TLS と DLL_PROCESS_DETACH 中のエラー、初期化失敗に伴う 1114 による上書きを防ぐ。1 件のエラー出力の上限は 256 バイト。通常ゲストの SetLastError と GetLastError の動作は変更しない。

### 実行イメージのデータページを保護する

2026-12-29。Windows 11 向けの [VirtualProtect](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotect)、[VirtualProtectEx](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotectex)、[VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery)、[保護定数](https://learn.microsoft.com/en-us/windows/win32/memory/memory-protection-constants) を参照。ゲストが自プロセスの EXE と DLL 内の読み書き可能なデータを 4096 バイト単位で読み取り専用にできるようにした。復元は元の範囲まで。ローダーが検証した属性と実行時の権限を分け、CPU のアクセスと API の照会の両方で後者を使う。

先頭から末尾までのページと元の割り当てを調べ、拒否時に途中まで変えない。以前の属性は先頭ページから得る。ゼロ初期化領域が物理的には未割り当てでも仮想アドレスで管理し、保護変更で裏付けを増やさない。ロードごとに DLL の保護をリセットする。追加領域は最大 64 MiB 分のページごとに 1 ビット、実行ファイルと DLL 4 個の合計で 10240 バイト。Linux のマッピングや W^X の制約に変更なし。

### 一つのプロセス内で多数のロックを管理する

2026-12-29。Windows 11 の [クリティカルセクション](https://learn.microsoft.com/en-us/windows/win32/sync/critical-section-objects)、[初期化](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-initializecriticalsectionex)、[削除](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-deletecriticalsection)、[SRW](https://learn.microsoft.com/en-us/windows/win32/sync/slim-reader-writer--srw--locks) を参照。

従来の 64 個の線形検索を、ゲストアドレスから引く 256 バケットと 512 個の固定枠に変更した。ホストの OS ロックを増やさず、待機中のスレッドが参照している枠を移動しない。使い終わった枠は削除時に連結を外して次の割り当てに使う。使用中のクリティカルセクションや待機者のいる枠は再利用しない。同一バケットに集中しても最大 512 回の照合で打ち切る。枠当たり 24 バイト、枠と索引と管理用の 2 カウンターで 12804 バイト。CPU、アドレス空間、命令数の上限は不変。512 はこの試作の資源枠であり Windows の上限とは異なる。

### Windows の即時異常終了

2026-12-29。Microsoft の [__fastfail](https://learn.microsoft.com/en-us/cpp/intrinsics/fastfail?view=msvc-170) と [IsProcessorFeaturePresent](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-isprocessorfeaturepresent) を確認。Windows 11 の仮想プロセッサの機能 23 を公開し、x64 は INT 29h の RCX、ARM64 は BRK #0xf003 の X0 から理由を受け取る。ほかの割り込みに許可を拡張しない。0xc0000409 で即時にプロセスを終了し、例外ハンドラー、DLL 通知、APC を実行しない。

[UnhandledExceptionFilter](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-unhandledexceptionfilter) の明示呼び出しと即時終了命令を区別する。未対応の報告画面を必要とする場合にも、[例外レコード](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record) の同じ例外コードの先頭の小さな理由番号を区別する。追加の引数は記録しない。[Microsoft の説明](https://devblogs.microsoft.com/oldnewthing/20190108-00/?p=100655) にあるとおり、例外コードだけから原因を断定しない。

### x64 ローダーの保護値の表現

2026-12-29。対象は [Windows 11 26H2 26300.10253](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) 日本語版。Microsoft の [/GS](https://learn.microsoft.com/en-us/cpp/build/reference/gs-buffer-security-check?view=msvc-170)、[初期化関数](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/security-init-cookie?view=msvc-170)、[PE32+ のロード構成](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-load-configuration-structure-image-only) は保護と初期化を説明している。上位 16 ビットの扱いは下記の自作 PE の観測に基づく。

AMD64 ゲストでは検証済みのロード構成が指す既定値に限り、ワーカー分離後にカーネルから取得したモジュール別の乱数を下位 48 ビットで表す。ゲストの比較関数に渡る値は全 64 ビット。格納先、書き込み属性、ほかのディレクトリとの重複、異常終了は従来どおり検査する。ゼロで指定されたスロットや初期化済みの値を変更しない。ホストの ABI や EncodePointer のマスクは変更しない。ゼロ、既定値、モジュール間で重複する乱数は最大 4 回の取得内で破棄して再取得し、不足、継続的な不適合や取得エラーでは実行を開始しない。ARM64 は別途測定する。

### CT_CTYPE1 の欧文と記号

2026-12-29、Windows 11 を対象に [GetStringTypeW](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-getstringtypew) と [GetStringTypeExW](https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-getstringtypeexw) の公開フラグを確認。Latin-1 補助と Windows-1252 の追加の印字可能文字を、文字範囲と個別の属性の組み合わせで分類する。上付き数字には数字と句読点、ソフトハイフンには制御と句読点が共に付く。未確認の文字が混じると既存どおり 50 を返し、一部だけを書き出さない。日本語の既定コードページは 932 のまま。

### x64 の近接リターン

2026-12-29。[Intel 64 and IA-32 SDM Vol. 2B の RET](https://cdrdv2-public.intel.com/671200/325462-sdm-vol-1-2abcd-3abcd.pdf#page=1784) と [RtlVirtualUnwind のエピローグ標識](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind) を確認。AMD64 の C2 iw は 64 ビットの戻り先を読んだ後で符号なし 16 ビット即値だけ余分に RSP を進める。バイト単位で、フラグは変えない。戻り先を読み取れない場合、レジスター更新前にアクセス例外にする。F3 C3 も 1 回の近接リターンとして扱う。セグメントをまたぐ far RETは対象外。バージョン 1 の巻き戻しでも C2 とその後の 2 バイトが関数内にある場合だけ同じ順序で復元する。

### 特権レベルの照会

[Arm A-profile Architecture Registers 2026-03 CurrentEL](https://support.arm.com/documentation/ddi0601/2026-03/AArch64-Registers/CurrentEL--Current-Exception-Level) は EL0 からの読み取りを Undefined と定める。Windows が [例外レコード](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record) に変換する場合と仮想化する場合の違いを、自作の同じ命令とベクトル例外ハンドラーで調べる。例外の発生位置と保存されたコンテキストを照合し、対象の読み取りのときだけテスト内の次の命令に戻る。利用環境側の制御レジスターは読み出さない。

### DLL の完全解放と再ロード時の保護

2026-12-29、[Windows Server 2025 x64 による比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52460992405/job/162289572556) の guardload は `two=1 high-clear=1 new=1`。ロード構成の既定値をローダーが初期化した DLL に限り、2 回目以降の有効化で独立した乱数に更新する。データの復元後、TLS と DLL 通知より前に適用する。同一参照が残る LoadLibrary は再初期化しない。

[Linux getrandom(2)](https://man7.org/linux/man-pages/man2/getrandom.2.html) の 256 バイト以内に収め、ワーカーの生成後、seccomp 前に通常 48 バイト、動的ロードが必要な場合は 240 バイトを取得する。再ロード 24 回分の乱数を予約し、不要な場合や使用のたびに破棄。使い切ったら診断を出して停止する。アプリの値は変更しない。フィルターにシステムコールを追加しない。

### 配布媒体の独立した比較経路

2026-12-29。単体 MSI と一括配布版は署名対象も SHA-256 も異なる。一括版内の MSI が単体版と一致することを確認してから、両方の Binary 行を読み比べる。前版との比較で異なる行を流用しない。同一発行者の別の配布物であり、発行者の侵害には耐えない。署名判定、配布経路の確認、個別の実行許可、顧客間の隔離は各々の検査が必要。

[比較用リーダー](../src/cabinet-source.c) には外側の長さ上限 512 MiB、CAB の位置と長さ、1 始まりのメンバー番号、期待長、外側と内側の SHA-256 を明示する。通常の MSI 処理は従来の 256 MiB 制限と圧縮方式のまま。CAB のファイル名をホストのパスに使わず、外側の実行形式やスクリプトは解釈しない。所有者のみ読み出せる通常ファイルを共有ロックし、128 KiB ごとのダイジェストも保持する。全体の一致、末尾までの復号、該当部分の長さとダイジェストを確認後、`--copy` の場合だけ再読時にも各ブロックを照合しパイプへ送る。転送中の失敗を含め終了値の確認が必要。CPU 32 秒、仮想メモリ 32 MiB、seccomp 後の入出力は fd 0 の位置指定読み取り、fd 1 の書き込みに限定する。

[MS-CAB v20110304 形式 1.3](https://download.microsoft.com/download/4/D/A/4DA14F27-B4EF-4170-A6E6-5B1EF85B1BAA/%5BMS-CAB%5D.pdf)、[FCIAddFile](https://learn.microsoft.com/en-us/windows/win32/api/fci/nf-fci-fciaddfile)、[MS-PATCH 14.0、2025-05-20](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-patch/cc78752a-b4af-4eee-88cb-01f4d8a4c2bf) の共通の符号化規則を参照した。[CAB 用の LZX](../src/lzx.h) は単一フォルダー、15～21 ビットの辞書、32 KiB フレーム、verbatim/aligned/非圧縮のブロック、差分符号長、距離履歴、E8 変換に対応。参照辞書を使う LZX DELTA、分割 CAB、任意の拡張や複数フォルダーは対象外。

### ユーザー権限と未処理アクセス違反

[Intel SDM 325462-090 MOV、8C](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf#page=1313) に沿い、x64 はコンテキストに保存する CS と同じ 0x33 を読む。レジスターの 16 ビット書き込みでは上位を保持し、32、64 ビットではゼロ拡張する。メモリは REX.W があっても 2 バイト全体を事前検査してから更新する。セグメントの変更は許可しない。

[Arm DDI0601 2026-03、CurrentEL](https://support.arm.com/documentation/ddi0601/2026-03/AArch64-Registers/CurrentEL--Current-Exception-Level) の EL0 での MRS は UNDEFINED。宛先とフラグを保存し、ゲスト内で不正命令例外を配送する。ホストのシステムレジスターにはアクセスしない。Windows 11 ARM64 の例外種別と再開点は比較待ち。

[EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/desktop/api/winnt/ns-winnt-exception_record) のアクセス種別と拒否理由は、CPU が生成した時だけハンドラー呼び出し前に退避する。未処理の場合だけ固定名を出し、対象アドレスやバッファ内容を追加出力しない。公開の [ユーザー共有ページ](https://devblogs.microsoft.com/oldnewthing/20221216-00/?p=107598) はページ内のオフセットまで区別する。RaiseException が渡した任意の数値はこの分類に使わない。

### CreateThread のスタック領域

2026-12-29。[CreateThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread)、[Thread Stack Size](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-stack-size)、[PE32+ の Optional Header](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)、[GetCurrentThreadStackLimits](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadstacklimits) と [VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery) を基にした両ゲスト共通の部分実装。

- 予約指定 0x10000 と一時停止 4 を分離。既定のセキュリティ属性は LLP64 の 24 バイト。継承や個別のセキュリティ記述子は未対応として拒否する。
- [拡張スタック](../src/threadstack.h) は明示的な大きめのスタックに使用。初期コミットはゲストの 4 KiB、予約は 64 KiB 境界とし、予約指定時は EXE の初期コミットを使う。仮想予約は 1 スレッド 64 MiB 以内、追加の実メモリの割り当て枠はワーカーあたり合計 8 MiB 以内。32 MiB のアドレス空間上限下で必須の領域確保後、フィルター適用前に確保できた範囲から使う。追加枠が足りない場合も初期コミットが小さければ通常枠を使用。開始時のコミットが収まらなければハンドル発行前に拒否する。
- 本人の CPU アクセスで直下のガードを 1 ページずつコミットする。TEB、仮想メモリ照会、コールバック、例外処理、スレッドのコンテキスト検査を同じ境界に合わせた。解放時点で旧アドレスを無効化し、再利用する各ページはゼロにする。任意の別スレッドによる拡張、飛び越し、実行は不可。
- 既定・小サイズと主スレッドは従来の 64 KiB。複数のガード、スタック保証、割り当て枠を超えた場合の Windows のスタックオーバーフロー配送は未実装。スレッド数 8（大規模 EXE は 3）と CPU 制限は維持。失敗時にアプリが続行できる保証はない。

### DLL 初期化中のスレッド生成

[CreateThread の直列化規則](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread) と [DllMain の通知順](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain) に従い、初期化中のスレッド生成は可能、エントリーの実行は初期化が終わるまで保留する。MSI の即時 DLL 処理の最外層に限って通常のスケジューラーに戻れるようにし、呼び出し元のフレームを保持したまま別スレッドを実行する。ネストした通知や DllMain 自身でのブロックは禁止したまま。補助スレッドによる MSI API の使用、スレッドを生成した後の初期化失敗、生存中のスレッドを残した DLL 解放はこのプロファイルでは停止する。アクションをまたぐ常駐スレッドは未対応。

画面なしで個別に許可された MSI アクションを使う場合、サービス側の追加スタック用領域をオプションのビットマップ・コントロールより先に確保する。上限は不変。領域不足時には GUI 作成側が失敗し得る。

### ARM64 実測による CurrentEL と初期ガードの訂正

[Windows 11 ARM64 25H2、26200.10251 en-US の比較結果](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52464413872/job/162300808764) では MRS CurrentEL がユーザーアプリに EL0 を返し、例外ハンドラーは呼ばれなかった。ISA だけから推定した不正命令例外の挙動を訂正した。EL0 の読み取りをゲスト内で実装し、XZR への読み取りで SP を変更しない。書き込み、他の特権状態、ドライバーの動作はこの結果から推定しない。

同じ Windows の自己生成 EXE と再ロードした DLL の両方で、初期ガードは上位 16 ビットが 0。自作の両 ABI ともこの形式で初期化し、再ロード時に更新する。既に値を設定したイメージ、ホスト側のポインターマスク、エントロピーの検査には変更なし。

### 画面なしのインストーラーのスレッド用メモリ

Linux のワーカー 32 MiB、ゲストの拡張スタック合計 8 MiB、再配置の仮想間隔を固定したまま、必須の MSI 作業領域を先に確保する。画面なしのサービスで承認済みアクションを使う場合のみ、小さいイメージとスタックに連続した非実行領域を使う。フィルターの前に参照するのは元ファイルの長さだけ。DLL 全バイトの照合とメディア読み取りの閉鎖後、ローダーは各イメージに元の枠を確保して検証する。密なイメージは有効なセクション末尾までと、DLL では書き込み可能な各ページの復元用領域を残す。遅延割り当てするゼロ領域を含むイメージと大きいファイルの元の領域は回収しない。最後のイメージの後に残った範囲だけで追加スタックを作る。

制約として、同じ上限内で利用できる任意のビットマップ領域は減ることがある。GUI 付きの通常のワーカー、カーネルドライバー試験、保護機構、許可した Linux システムコールは変更していない。

### 共有ページの CPU 機能一覧

Microsoft の [!kuser](https://learn.microsoft.com/en-us/windows-hardware/drivers/debuggercmds/-kuser)、[KUSER_SHARED_DATA](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-kuser_shared_data)、[IsProcessorFeaturePresent](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-isprocessorfeaturepresent) を 2026-12-29 に確認。Windows 11 の両 64 ビット ABI で `0x7ffe0000+0x274` から始まる 64 要素の CPU 機能配列に限り、ユーザープロセスへ読み取り専用で公開する。34 番は ARMv8.1 のアトミック命令。値は自作のゲスト CPU プロファイルから生成する。ホストメモリのマッピングはない。

ローダーは共有ページと重複する枠を選ばない。未実装の項目、配列境界をまたぐアクセス、書き込み、実行は拒否する。VirtualQuery の型と領域長は暫定値で、[自作 PE](../tests/sharedcpu/client.c) が公開 API との違いと属性だけを比較する。全ページを実装した扱いにはしない。

### プロセス固有の乱数

対象は Windows 11 Win64。Microsoft の [ProcessPrng、2025-07-14](https://learn.microsoft.com/en-us/windows/win32/seccng/processprng) と [BCryptGenRandom、2025-07-22](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptgenrandom)、[Linux getrandom(2)](https://man7.org/linux/man-pages/man2/getrandom.2.html) を参照した。合成システムモジュール `bcryptprimitives.dll` に前者、`bcrypt.dll` にシステム推奨 RNG の後者を公開する。Windows のプロバイダーや認証取得状況との一致は未検証。

初期化と同時にワーカーごとに独立した 16 KiB を getrandom で取得する。clone 後、seccomp 適用前のみ。短い取得と EINTR を処理して全量が揃うまで公開しない。イメージのガード値、CRT の rand、他プロセスとは別枠。渡し先の全範囲を検証し、消費後の領域を消去する。供給を繰り返さず、予算を超えたら BCrypt では STATUS_QUOTA_EXCEEDED、失敗を返す規約のない ProcessPrng では書き込み前に停止する。任意のプロバイダー指定や長時間セッションでの補充は未実装。暗号用途への適合や VPN 稼働を保証しない。

### ARM64 のメモリ先読み

Arm DDI 0602 の [PRFM 即値、2022-06](https://support.arm.com/documentation/ddi0602/2022-06/Base-Instructions/PRFM--immediate---Prefetch-Memory--immediate--)、[レジスター、2023-09](https://support.arm.com/documentation/ddi0602/2023-09/Base-Instructions/PRFM--register---Prefetch-Memory--register--)、[リテラル、2026-03](https://support.arm.com/documentation/ddi0602/2026-03/Base-Instructions/PRFM--literal---Prefetch-memory--literal--?lang=en)、[PRFUM、2024-03](https://support.arm.com/documentation/ddi0602/2024-03/Base-Instructions/PRFUM--Prefetch-Memory--unscaled-offset--) を参照。先読みの効果は実装依存。キャッシュを持たないインタープリターは PLD・PLI・PST 各 L1～L3 の KEEP と STRM で PC だけを進める。実際の読み取り、SP アラインメント検査、排他予約やガードページの変更を行わない。一般の LDR、拡張形式、書き戻しとの取り違えはエラーになるよう検査した。

### 動的解決に失敗したときの診断

[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) は任意機能にも使用される。未解決の場合はエラーを返し、その時点で異常と断定しない。ゲスト先頭ページでの命令取得が未処理のアクセス違反になった場合だけ、同じスレッドで解決できなかった直近のシステム DLL とエクスポートを付記する。例外処理開始時に退避し、ハンドラー内の別の失敗と区別する。表示はランタイム内の固定名か `other` のみ。引数の文字列、任意のパスやアドレスを保存しない。先行した検索失敗との因果関係はこの情報だけでは確定しない。

[公開名の比較](../tests/ntlookup/client.c) は Windows 11 で既に読み込まれた ntdll、kernel32、kernelbase の 3 つについて、40 個の名前を指定して取得の可否を記録する。関数アドレスの出力や解決先の実行はしない。インポート可能な名前と実際の処理の一致は個別に評価する。

未処理の先頭ページ実行違反で、同じスレッドの最初と最後のシステム関数解決失敗が異なる場合は両方を記録する。ランタイムが設定した直近の Win32 エラーも、既知の API 名と数値に限定して記録する。ゲストが任意に指定した文字列は出力しない。

### インストール時の公開プロパティ

[Windows Installer の公開プロパティ、2021-01-07](https://learn.microsoft.com/en-us/windows/win32/msi/public-properties) と [MsiInstallProductW、2023-02-09](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiinstallproductw) に基づく限定対応。オペレーターが `--msi-property NAME=0` または `NAME=1` の全体を一つだけ許可し、アプリの MsiInstallProductA/W が同じ文字列を渡す。対象は明示した MSI だけ。アプリ・ブローカー・サービスの三者でそれぞれ要求の形式と適用結果を検査する。指定なし、条件の追加、違う値を許さない。コマンドはシェルに渡さない。導入先やメンテナンスを変える一部の標準プロパティは対象外。

アプリ用の `tests/msioption` とサービス側の `guest/option` は別プロセスで実行。サービスは TARGETDIR と指定プロパティを MsiSetPropertyW で設定し、通常の INSTALL を呼ぶ。既存のファイル限定の選択フラグとは排他。DLL やサービスの個別承認は引き続き必要。MSI の全コマンド構文や Windows のポリシー全体は未対応。

### 実行中のプロセス情報

Windows 11 Win64 の [TEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-teb)、[PEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-peb)、[NtQueryInformationProcess](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryinformationprocess) を確認。`RtlGetCurrentPeb` は現在のゲスト TEB の ProcessEnvironmentBlock を読み取る。返すのは 64 ビットのゲストアドレスで、ホスト側のポインターとして使わない。内部レイアウトは将来変更され得る。関数の公開可否と最終エラーの保持は自作の比較試験で確認する。

別途、Microsoft の [NtCreateWaitCompletionPacket](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcreatewaitcompletionpacket)、[NtAssociateWaitCompletionPacket](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntassociatewaitcompletionpacket)、[NtCancelWaitCompletionPacket](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcancelwaitcompletionpacket)（各 2023-09-14）に基づき、自作の `tests/waitpacket` を追加。無名イベントとタイマーの通知、再利用、キャンセル、取り出し時のキーとデータを比較する。最初は Windows 参照専用。

### 例外後の復帰検査

Windows 11 Win64 の [EXCEPTION_POINTERS](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_pointers) と [EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record) の区別に従う。復帰先の検証で拒否するときも、CPU が最初に記録したアクセス種別と公開領域の相対位置を残す。ハンドラーが変更できるレコードを診断に逆輸入しない。復帰先、スタック範囲とアラインメントの合格条件は変更していない。

### セッションの共有時刻

Windows 11 Win64 の [KUSER_SHARED_DATA](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-kuser_shared_data)、[QueryInterruptTime](https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryinterrupttime) と [QueryInterruptTimePrecise](https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryinterrupttimeprecise)（2024-07-11）、[GetSystemTimeAsFileTime](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemtimeasfiletime)（2024-02-22）を参照。共有ページの +8 と +20 は KSYSTEM_TIME で、各値の下位 32 ビットと上位 32 ビット 2 個を格納する。アクセスごとに必要なフィールドを各 1 回だけサンプルする。直接の 64 ビット読み出しと上位値を再確認する分割読み出しを試験する。

InterruptTime はセッション開始からの経過時間、SystemTime は UTC の FILETIME。既存ブローカーから 100 ns 単位で取得し、解像度を再現していない通常版と精密版は同一時間源を参照する。休止・復帰、時刻補正や Windows のタイマー割り込み間隔は未検証。他オフセットの読取可否は変更せず、書き込み・実行は禁止。

### 大きなアドレス予約

Windows 11 Win64 の [VirtualAlloc](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc)、[VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery)（2024-02-06）、[VirtualFree](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree) と [VirtualProtect](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotect)（2024-02-05）を確認。大きな予約をコミットから分離。PE を配置できない上位のゲスト仮想領域 4 TiB に最大 64 個の範囲を許可し、64 KiB 単位で割り当て、4 KiB 単位でコミットする。既存の NX バッファ末尾を共有し、二重割当を拒否する。ホストの mmap とシステムコールの追加なし。配置の指定は既存領域か専用範囲に限定。

`src/sparsealloc.h` では、予約内の飛び飛びのコミット済みページをゲストアドレス順で保持する。重なりを含む再コミットで保護と内容を維持し、デコミットしたページをクリアする。通常領域に連続空きがなくなると確保は失敗する。仮想サイズと実ページを別々に上限検査。保護変更、ガード、実行権限、例外とコンテキスト、命令キャッシュ、NT の返却サイズにも同じ境界を適用する。

### NT の待機完了通知

Windows 11 Win64 の [作成](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcreatewaitcompletionpacket)、[関連付け](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntassociatewaitcompletionpacket)、[取消](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcancelwaitcompletionpacket)（各 2023-09-14）を実装。ブローカーがプロセス内のハンドルを引き直し、イベント、セマフォ、タイマーの待機権限を確認。関連付け時にキュー 1 件分を予約して失敗時にシグナルを消費しない。自動リセットと手動リセットを分け、通知を受け取った時点で再利用を許可する。キューの位置を内部の番号で管理し、同じキー・コンテキストの別の通知を取り消さない。関連付けたタイマーの期限をブローカーのスリープ期限に反映する。

プロセスごとに無名の 16 件まで。継承、ミューテックス、他のプロセスの完了ポート、現行の Win32 受信形式に収まらない 32 ビット超の情報量は拒否。ホスト I/O や関数ポインターへの変換なし。無関係なサービスとデバイスの権限は変更していない。

### 初回アクセスで割り当てる私有ページ

[VirtualAlloc の MEM_COMMIT](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc)（Windows 11 Win64、2026-12-29 参照）に沿い、大きな領域のコミットと常駐ページを分離。先の `src/sparsealloc.h` の連続詰め替えを廃止。`src/sparse.h` が予約範囲、同一の保護属性が連続する区間、常駐ページ番号を別々に保持する。仮想コミットは大きな領域の合計 128 MiB、属性区間 256 件を上限とする。区間の分割と結合が全部収まることを確かめた後で反映する。照会と命令キャッシュ検査だけでは実データに触らない。

読み書きの最初にゼロ初期化し、既存の実ページだけを使う。通常構成では計 512 ページ、縮小構成では 64 ページ。ゲスト仮想アドレス順に並べるのは検索用の索引だけで、データの移動で既に取得した別オペランドの位置を変えない。ホストで W+X を作らず、ゲストの書き込み可能・実行可能の同時指定も拒否。実ページ不足や、1 命令または API が要求する連続範囲を既存の配置から提供できない場合はその場で専用のアクセス違反とする。Windows のコミット保証を完全に再現していない。スワップやホストのメモリ追加は使っていない。

### 無期限のサービス待機の通信量

`WaitBatch` は 512 命令ごとの切り替えで待機先と期限を確認する。制御要求とサービスの専用ポートだけは期限が無限のときに 16 バイトを 1 バイトで送る。`src/waitwire.h` でマスクと個数、ポート番号を検査して元の形式に復元後、従来どおり所有者、登録、待機可能な状態を検査する。応答は従来のヘッダーにある起床マスクと制御番号を使用し、この場合に固定で空の 8 バイトだけを省く。一般のイベント、I/O、タイマーと期限指定は変更しない。スケジュールの間隔、セッションの IPC 上限 65536、CPU 命令数上限、外部通信の禁止は変更していない。

### ntdll の時計と公開先

[NtQueryPerformanceCounter](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntqueryperformancecounter)（2021-03-22）、[GetCurrentProcessorNumberEx](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentprocessornumberex)、[RtlCaptureContext](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlcapturecontext)、[RtlVirtualUnwind](https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind)（各 2024-02-22）を参照。NtQueryPerformanceCounter はカウンター出力を必須とし、任意の周波数出力も書き込み前に確認する。Rtl と Win32 の照会は同じセッション基準と 10 MHz の仮想周波数を参照する。プロセッサー番号には既存のゲストのグループと論理 CPU 数を使う。

Windows Server 2025 x64 の `ntlookup` と `sharedtime` で測定した関数ごとの公開先を反映。例外の展開に使う実装済み 5 関数を ntdll からも呼べるようにした。時刻関数 QueryInterruptTime と QueryInterruptTimePrecise の公開先は KernelBase に修正。未測定の全関数を一括で転送する動作は加えていない。

### SSE2 のワード並べ替え

Intel SDM Vol.2 文書 325383 の [PSHUFLW 掲載版 774492](https://cdrdv2-public.intel.com/774492/325383-sdm-vol-2abcd.pdf#page=1162) と [PSHUFHW 掲載版 782156](https://cdrdv2-public.intel.com/782156/325383-sdm-vol-2abcd.pdf#page=1158) のレガシー形式を参照。接頭辞 F2 と F3、0F 70、ModR/M と 8 ビット即値を検証し、下位または上位の 16 ビット語 4 個をそれぞれ 2 ビットずつで選ぶ。対象外の 64 ビットもソースから複製する。同一レジスターの入出力は変更前の値を使い、RIP 相対の基準は即値の直後。未対応の接頭辞は命令番号も診断する。VEX、EVEX は対象外。

### 現在のスレッドを参照するハンドルの複製

2026-12-29。Win32 の [GetCurrentThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthread)、[DuplicateHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-duplicatehandle)、[アクセス権](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-security-and-access-rights)、[GetThreadId](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadid)、[GetExitCodeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodethread) の公開契約を使用。疑似ハンドルは複製した時点のゲストスレッドに固定し、別のスレッドからも同じ ID と終了状態を参照する。終了時のスタック解放、元のハンドルのクローズ、複製の寿命を分離した。

既存のプロセス内のスレッド表を参照し、元のハンドルと各複製の権限・保護属性を分ける。待機、照会、優先度、APC、コンテキスト、一時停止と再開には各操作のアクセス権が必要。権限拡大は拒否し、同時 64 件、プロセス通算 960 件を超えると枯渇エラー。番号は再使用しない。プロセスをまたぐ複製、継承、セキュリティ記述子の再評価は未対応。Linux の FD は発行しない。

### 無名の待機完了通知のアクセスマスク

2026-12-29。Win32 の [汎用アクセス権](https://learn.microsoft.com/en-us/windows/win32/secauthz/generic-access-rights)、[MapGenericMask](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-mapgenericmask)、[NtCreateWaitCompletionPacket](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntcreatewaitcompletionpacket) に従い、作成時の `GENERIC_ALL` をこのオブジェクトで実装済みの権限へ展開する。上位ビットをハンドルに残さない。明示した未対応ビットがあれば拒否。関連付けは引き続き別のハンドル表で完了ポート、待機対象、同期権限を独立に確認する。

`tests/packetaccess` は 15 のマスクごとに、作成エラーか、付与マスク、関連付け、取消の結果を十六進で記録する。付与マスクは [NtQueryObject](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryobject) の公開 ObjectBasicInformation を取得できる環境のみ。未実装機能は `-`、照会失敗は `?`、作成失敗は `!` で識別。汎用の読み書き・実行と MAXIMUM_ALLOWED への写像、Windows の正確な付与ビットは実測後に確定する。

### NT と Win32 のアドレス待機

2026-12-29。Windows 11 の [WaitOnAddress](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitonaddress)、[単独起床](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-wakebyaddresssingle)、[一斉起床](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-wakebyaddressall)、[NT の時間指定](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntwaitforsingleobject) を参照。3 個の RTL 名の存在は 3464dd1e の自作 `ntlookup` で Windows 11 ARM64 25H2 と Windows Server 2025 x64 の双方で確認。非公開部分の ABI は [NtDoc の引数説明](https://ntdoc.m417z.com/rtlwaitonaddress) を補助に自作試験で検証する。開発版では NT の 100 ns 単位の符号付き期限を使用。

待機のキーはプロセスと仮想アドレス。共通キューの登録順で 1 人または全員を起こす。登録側の ABI を保存し、RTL では成功が 0、時間切れは 258 で LastError を保持。Win32 の時間切れは FALSE とエラー 1460。TLS コールバック等からのブロックは禁止。即時アクションの通常の実行フレームは既存のスケジューラで待機できる。

### メディアからインストーラーだけを起動する構成

2026-12-29。通常のシステムサービスは制御スレッドと 5 件の ServiceMain で 8 枠中 6 枠を占める。[StartServiceCtrlDispatcherW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatcherw)、[ServiceMain](https://learn.microsoft.com/en-us/windows/win32/services/service-servicemain-function)、[状態の照会](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatus) と [エラー 1062](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--1000-1299-) を参照し、`--installer-only` で起動するサービスを msiserver 1 件に限定した。専用 PE の登録表は 1 件。実行前にホストが選び、ゲストからの変更を許さない。通常の 5 サービスの起動条件は変わらない。

媒体を指定した `--system-services` または `--install-service` とのみ併用する。残る 4 サービスは SCM で停止状態 1 とし、実行を要求すると 1062。依存サービスの状態検査は継続する。ファイルだけの展開、起動との一括処理はこの経路では拒否。許可した DLL の照合、アクション順、公開プロパティ、終了とロールバックの条件は共通。8 スレッド、アドレス空間 32 MiB、ゲストの追加スタック合計 8 MiB の上限を維持。枠を再利用せずに済むため閉じたハンドルの復活もない。アクション中の CreateThread の資源不足は最初の分類だけを保持し、プロセスの異常終了時に報告する。

### 例外ハンドラーの登録元をまたぐ試験

2026-12-29。Windows 11 の [例外ハンドラーの追加](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredexceptionhandler)、[継続ハンドラーの追加](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredcontinuehandler)、[例外の登録解除](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-removevectoredexceptionhandler)、[継続の登録解除](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-removevectoredcontinuehandler) を参照。両補助参照環境の `ntlookup` に現れた ntdll の Rtl 接頭辞付き 4 名を、同じプロセス内の登録表につないだ。登録したモジュールにかかわらず先頭指定と削除が働き、例外と継続では登録を共有しない。Windows 側での順序確認には自作の継続可能なソフトウェア例外だけを用いる。

### 待機先と期限の送信量

2026-12-29。WaitBatch はワーカーの最大 8 スレッドを一緒に送る。要求の固定ヘッダーに 1 件 1 バイトで、同期オブジェクトの待機組、完了ポート、パイプ、レジストリ、仮想ソケットの種別とスレッド番号、または時計だけの待機を符号化。無期限は追加のデータなし、有限は 64 ビットの期限を省略せず送る。従来の制御、サービス用の短縮形とメッセージ待機の通常形も混在可能。応答では同じヘッダーを起床マスクに戻し、状態とエラーを 1 人あたり 8 バイト、最大 64 バイトまで受け取る。

前回の結果は再使用しない。ブローカーで要求全体を検証してから、各待機時点の所有者、起床条件、期限、イベント消費を従来の手順で評価する。欠けた期限、重複指定、未定義番号、9 人目を拒否。1 要求と各送信バイトの課金、65,536 の上限、CPU とメモリの制限は変更なし。

### AMD64 のダブルシフト

2026-12-29。[Intel SDM](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) Vol. 2 v093（12 月 17 日更新の版案内、分冊 PDF の本文は取得不可）、命令欄の照合は [SHLD](https://www.felixcloutier.com/x86/shld) と [SHRD](https://www.felixcloutier.com/x86/shrd)（非公式転記）、自作命令列と x86-64 CPU の実測による。即値または CL の回数を幅に応じてマスクし、両オペランドを読んでから書く。CF、ZF、SF、PF、1 ビット時の OF を試験。実効回数 0 ではフラグ保持、32 ビット宛先の上半分を消去する。16 ビットで回数が 16 を超える未定義域は内部の連結回転に固定し、この範囲や未定義フラグを CPU 一致の件数に含めない。LOCK は拒否する。

### デバッガーのないゲストのデバッグ出力

2026-12-29。[OutputDebugStringW](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-outputdebugstringw)（2024-02-22）、[A](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-outputdebugstringa)（2023-02-09）と [IsDebuggerPresent](https://learn.microsoft.com/en-us/windows/win32/api/debugapi/nf-debugapi-isdebuggerpresent) を参照。プロセス用とシステム用の双方にデバッガーの受信先がない。戻り値なしの 2 関数はゲスト文字列にアクセスせず、外部出力も行わない。PEB のフラグを変更してもホストへの出力経路は発生しない。デバッガーの接続、通知イベント、文字列変換とデバッグ例外の観測は対象外。

### 無名の待機完了パケットに付与される権限

2026-12-29。[NtQueryObject](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryobject)、[汎用権限](https://learn.microsoft.com/en-us/windows/win32/secauthz/generic-access-rights) と補助参照 Server 2025 の自作 `packetaccess` で観測。新しく作る当人専用のパケットだけで GENERIC_ALL と MAXIMUM_ALLOWED を `0x000f0001`、他の汎用ビットを `0x00020001` に展開。明示要求時の SYNCHRONIZE は残し、対象外の種類固有ビットを付与しない。システムセキュリティと予約済み上位ビットは範囲外。対象、ポート、他プロセスへの権限を追加しない。

`NtQueryObject` はこの種類の ObjectBasicInformation のみ。仲介が所有、ハンドルの世代、閉鎖保護、実効権限を確認し、56 バイトの公開構造体を組み立てる。権限 0 でも自己照会は可能。HandleCount は有効なハンドル数、PointerCount はそれに照会中の一時参照と関連付け中の 1 件を加えた仮想値。予約領域はゼロ。内部のカウントや非公開領域まで Windows に一致するとは扱わない。

### NT から完了ポートを取り出す

2026-12-29。[NtRemoveIoCompletion](https://learn.microsoft.com/en-us/windows/win32/devnotes/ntremoveiocompletion)、[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block)、[Win32 の待機中の閉鎖](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus)、[MS-ERREF の NTSTATUS](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55)。既存の完了ポートと保留枠を使い、1 要素の取り出し結果と要素内の処理結果を分ける。キーと文脈は不透明な 64 ビット値。件数の上限は既存の Win32 と共用のため 32 ビット。

期限は呼び出し時に一度だけ取得し、再開時に期限ポインターを読み直さない。ポーリング、相対待機、無期限、別スレッドからの投入、失敗状態の通知、閉鎖済みハンドル、LastError の保持を試験した。待機中の破棄を `0x80` とする点、時間切れ時の出力維持は日本語版 Windows 11 で要比較。

### オフライン専用インストーラーの処理枠

2026-12-29。既定の上限は同じ。起動側が `--installer-only --install-slices N` を明示すると、1 回 100 万命令を初回込みで 2〜8 回だけ予約できる。スコープ付き永続状態、読み取り専用の MSI、承認した埋め込みアクション DLL が必要。通常 PE、初回起動を伴う構成、対話セッションでは使用できない。従来より長い計算を受け付ける分、このモードでは仲介も各子も Linux の CPU 上限を 2 秒から 1 秒に絞る。継承した厳しい上限、仮想空間 32 MiB、リクエスト予算 65,536、外部通信の禁止と既存の 5 秒の同期サービス要求期限を維持する。セッションには開始から 30 秒の期限も設ける。ホスト FD のブロックまで中断できる外部監督は別途必要。

仲介はアクションの読み取り経路を閉じてから、2 本中インストーラー専用パイプでのみ、消費数、次の通番、残り回数、期限を検査する。要求自体も通信枠を使う。消費数はインタープリターの計数で、ワーカー侵害時の CPU 制限は Linux 側で強制する。アクションがセッションを借りている間だけ既存の 1 枠を消費し切ると次に進める。スレッド、DLL、呼び出し単位で再発行しない。ゲスト API から総数や期限を変更できない。

実測で CPU を消費した一因は 512 命令ごとの制御待機照会。専用の同期要求中は依頼主が応答まで待機し、切断すると仲介が処理を中止する。実行可能スレッドがあり、仲介への照会対象がスレッド 0 の無期限のサービス制御待ちだけで、未完了 I/O も通知もない場合に限り非ブロック照会を省略する。スレッド切り替えは継続。タイマーや他の待機先がある場合は毎回仲介する。

根拠は Linux man-pages オンライン版（同日確認）の [RLIMIT_CPU と RLIMIT_AS](https://man7.org/linux/man-pages/man2/getrlimit.2.html)、[ppoll](https://man7.org/linux/man-pages/man2/poll.2.html)、[CLOCK_MONOTONIC](https://man7.org/linux/man-pages/man2/clock_gettime.2.html)。確認環境は 4.19.0-gvisor で物理ベアメタルは未検証。

### 命令読み取り時の PE 探索

2026-12-29。[PE32+ のイメージとセクション](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)。両インタープリターの実行属性付き読み取りでは、最後に使ったプロセス内モジュールの番号を先に試す。ページの実行権限、現在のベースと長さ、物理配置を毎回確認する。ホストポインター、命令列、権限を保持しない。予約アドレス、ページ境界をまたぐ読み取り、違反時は既存の解決処理に委ね、最初に読めなかったゲストアドレスを報告する。

### 他の通知元がない無期限の待機

2026-12-29。非ブロック照会で起床がなかったとき、仲介側が次の通信まで他からの通知が起こり得ないことを確認する。対象は単一プロセスの非対話環境、または専用インストーラーの応答を依頼主が待っている 2 プロセスの環境。通知元は同じワーカーの操作に限られる。非同期 I/O、作動中のタイマー、期限付き待機、入力、レジストリ、パイプ、仮想ソケットは除外する。

ワーカーは無期限のオブジェクト待ち・完了ポート・制御待ちの種別とスロットの順序を 1 件 1 バイトで表し、実行可能スレッドのマスクも照合する。待ちの解除、信号、ハンドルの閉鎖を含むすべての仲介呼び出しの冒頭で無効化する。省けるのは同じ条件での空の照会だけ。ブロックする際には必ず仲介へ戻る。命令数の計上、スレッドの切り替え、プロセスの CPU 制限、仲介側の期限の検査は従来どおり。

### インストーラーの資源消費の確認

2026-12-29。Linux man-pages 6.20（2026-02-08）の [wait4](https://man7.org/linux/man-pages/man2/wait4.2.html)、[getrusage](https://man7.org/linux/man-pages/man2/getrusage.2.html) を参照。起動側の `--install-usage` は `--install-slices` と組み合わせる。既存の wait4 の結果から、回収できた子ごとにユーザーとシステムの CPU 時間、得られた場合に最大 RSS、終了コードかシグナルを標準エラーに表示する。経過時間は隔離開始からその子の回収まで。issued はインストーラーに許可済みの枠数であり、最後の枠の消費量は含意しない。作業メモリ、命令列、ファイル名、認証情報を付加しない。ゲストと共有する標準エラーは認証済みの監査記録には使わない。

### 専用インストーラーと DLL のプロセス寿命

2026-12-29。Microsoft の [MSI Type 1](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[DLL カスタム処理](https://learn.microsoft.com/en-us/windows/win32/msi/dynamic-link-libraries)、[GetModuleHandleExW の PIN](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandleexw)、[FreeLibraryAndExitThread](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibraryandexitthread)、[ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess)、[DllMain](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain)、[MsiCloseHandle](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiclosehandle) を確認。DLL を解放した後も生きているスレッドの復帰先を保証できない。個別解放を既定にして生存中の解放を引き続き拒否し、1 件専用プロセスで使う保持方式を選べるようにした。この選択は互換層の方針。対象 Windows 11 のホスト再利用規則、通知順序との一致は未検証。

`--installer-only --install-slices 8 --retain-msi-dlls` では仲介が MSI 要求を 1 件だけ受理する。読み取り経路封印前に独立な参照ファイルと同一性を確認した DLL のみが対象。最初の呼び出しでプロセスへの接続と TLS 初期化を行い、承認済みの同胞 DLL も、実際に呼ばれたものは終了まで保持する。固定されたベースで同じ DLL に再入し、1 回の呼び出しごとにその時点のセッションハンドルを貸し出す。各呼び出しの終了、失敗、取消でハンドルを回収する。補助スレッドには MSI 操作を許さず、ゲストからの明示的な解放も従来どおり拒否する。スレッド数、命令、時間、IPC、メモリの上限は同じ。通常の終了時には補助スレッドを再実行せずプロセス終了通知を行い、ワーカーを破棄する。異常終了時の通知は保証しない。

### 仲介側で集約するサービス照会結果

2026-12-29。[SCM 権限](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights) と [QueryServiceStatusEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) 参照。既存の `--install-usage` のみを対象に、引受済みの同一要求で公開前に生じた最初の照会拒否を 1 分類だけ表示する。拒否がない場合、稼働中以外の状態を読み取ったかを表示する。対象名、権限値、アドレス、命令や API の履歴は出力しない。正常なアクセス検査でも拒否を試すことがあるため、表示した分類からインストール失敗の直接原因を断定できない。制御権限、要求番号、照会範囲は従来と同じ。

### 分離した 2 組のサービスホスト

2026-12-29。Windows 11 向け Win32 の [サービスプログラム](https://learn.microsoft.com/en-us/windows/win32/services/service-programs)、[StartServiceCtrlDispatcherW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatcherw)、[RegisterServiceCtrlHandlerExW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexw)、[SERVICE_STATUS_PROCESS](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status_process) に基づく。`--install-with-peers CLIENT INSTALLER NETWORK` は既存の `guest/installer` と `guest/network` を起動する。両方のホストで 1 組の共有サービスを動かす。従来は 1 プロセスで 5 サービスとディスパッチャーを動かし、最大 8 スレッドのうち残り 2 本しか DLL で使えなかった。専用プロセスの空き 6 本を維持し、別プロセスで 4 サービスを実行する。ホスト全体のメモリとプロセス数は増える。

スコープ付きパッケージ、承認済み DLL、明示した命令枠が必須。サービスの即時起動、ネットワーク担当への追加 DLL、`--installer-only` の同時指定は不可。プロセス別に 1 CPU 秒、32 MiB、既定の通信回数上限。セッションの期限と同期要求期限を維持する。各組のセッション内 PID は 8 と 12。名前、登録、状態更新、制御の受領と応答、要求受付、完了のすべてで仲介側が送信元を照合する。制御は 1 件ずつ進め、ネットワーク 4 本、インストーラー 1 本が実際に稼働して受付に入ってからクライアントを解放する。停止は逆順。ネットワーク担当の通信はサービス処理、プロセス内スレッド情報、時刻、診断、ローカル DNS に限定する。インストーラー用の待機省略は、ネットワーク担当が制御と 4 ポートの同じ無期限待機に入り、ほかに起床要因がない場合に限る。

### インストール要求専用のサービスカタログ

2026-12-29。Windows 11 Win32 の [OpenSCManagerW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openscmanagerw)、[OpenServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openservicew)、[アクセスマスク](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights)、[QueryServiceConfigW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfigw)、[QueryServiceConfig2W](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfig2w) と [遅延起動情報](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_delayed_auto_start_info) を参照。

`--install-catalog` は `--install-with-peers` 専用。引き受けた 1 件のインストール要求について、起動時に設定した 5 つの名前だけを扱う仮想カタログを提供する。管理オブジェクトの権限マスク `0xf003f` とサービスの `0xf01ff` はこのカタログだけに適用する。管理オブジェクトへの接続権限は暗黙に含む。ゲストへ渡す番号は所有者・世代付きで、制御用と異なる種別。状態、構成、説明、即時起動の照会だけを対応する権限で受理する。名前から保存済みサービスやホスト資源を検索する経路はない。照会時に限り権限を 2 ビットに絞って稼働状態・ゲスト PID・実行イメージなどを読み出す。終了、公開、要求番号の変更で失効。起動、停止、削除、登録や設定変更は仲介規則で拒否する。一般の管理者権限や Windows のアクセス制御リスト全体は未実装。

### 仮想カタログの汎用アクセス権

2026-12-29、Windows 11 用 Win32 の [汎用アクセス権](https://learn.microsoft.com/en-us/windows/win32/secauthz/generic-access-rights)、[MapGenericMask](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-mapgenericmask)、[サービスとマネージャーの権限](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights)、[AccessCheck](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-accesscheck) 参照。`--install-catalog` の独立オブジェクトだけで GENERIC_READ、WRITE、EXECUTE、ALL の対応を種別ごとに展開する。MAXIMUM_ALLOWED の結果もカタログ内だけに限定する。個別指定の不明ビット、同期ビット、監査情報へのアクセスは、ほかの権限の組合せや全権指定があっても拒否する。既存のコントローラーとワーカー間の操作許可には影響させない。

### Windows Installer の製品 ID プロパティ

2026-12-29。Windows Installer 5.0 の [ValidateProductID](https://learn.microsoft.com/en-us/windows/win32/msi/validateproductid-action)、[PIDKEY](https://learn.microsoft.com/en-us/windows/win32/msi/pidkey)、[PIDTemplate](https://learn.microsoft.com/en-us/windows/win32/msi/pidtemplate)、[MaskedEdit](https://learn.microsoft.com/en-us/windows/win32/msi/maskededit-control)、[ProductID](https://learn.microsoft.com/en-us/windows/win32/msi/productid) を参照。既存の ProductID を保持し、不足・不一致時には空のままとする。成功時に設定された値を次の条件判定から参照する。処理の戻り値だけでは有効性を判断できない。固定文字、数字、任意文字、表示区間、フィールド終端の初期解釈を実装。乱数置換や表示スタイルは未対応で拒否。データベースや実マシンの登録は変更しない。製品の認証やアプリ利用許諾を代行する機能はない。

インストールの後段で拒否した場合は、`--install-usage` に限り、表の構成、表の読込、レイアウト、ファイル処理順、必要容量、キャビネット、ファイル、サービスのどこで失敗したかを固定した分類で報告する。ID やプロパティの中身は報告しない。

### 共有サービスの追加構成

2026-12-29。Windows 11 向け Win32 の [QueryServiceConfig2W](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfig2w)、[障害時のフラグ](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_failure_actions_flag)、[サービス SID](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_sid_info)、[保護された起動](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_launch_protected_info) を参照。起動時に一括登録する共有サービスだけが対象。遅延開始、障害時の追加動作、個別 SID と保護付き起動の指定がないことを、各サービスに対する照会権の検査後に 4 バイトで返す。後からこれらを変更する機能はない。永続化した個別サービス等への推測による応答は禁止。カタログ側でも同じ検査を通す。

`--install-usage` では、処理枠ごとの承認情報やサービス名を出さず、試行の結果に対し仲介側の拒否理由を一度だけ表示する。必要量照会の 122 は拒否に含めない。`no-refusal` は仲介側で拒否や非稼働を記録しなかったという意味だけを持つ。計測行の途中で中断する確率を抑えるため、上限付きバッファーで一行を組み立てて送る。

### x64 命令の読み出し

2026-12-29。[Intel SDM Vol.2 文書 325383 掲載版 671110、第 2 章](https://cdrdv2-public.intel.com/671110/325383-sdm-vol-2abcd.pdf#page=39) の命令形式を参照。プレフィックス、命令、ModR/M、SIB、変位、即値のたびに同じページを探す処理を減らす。各ステップで実行可能な現行イメージの同一ページ内 15 バイトを指せる場合だけ一時的に参照し、実際の読み出しはデコードに必要なバイトに限る。端数、境界、他領域と範囲外は従来の個別検査。アドレス、命令列、保護情報を次のステップまで保持しない。最長命令を超える全符号化の例外処理を保証するものではない。

サービスの終了状態と停止の報告は、唯一の終了遷移が立てる再スケジュール要求があるときに検査する。要求を落とすのは検査後のスケジューラーだけ。サービスが動き続ける間の全命令でスレッド一覧を繰り返し走査する費用を抑える。システムモジュール未満の PC は実行権を調べる CPU に直行できる。共有ユーザーページと排他アクセス処理の後、スタックより低い領域にあるイメージへのデータアクセスも元のイメージ検査に直行する。命令の残数、例外確認、スケジュール、CPU、メモリ、IPC の上限は同じ。

### Windows Installer のエラーと警告

2026-12-29。Windows Installer 5.0 の [MsiProcessMessage](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiprocessmessage)、[Error テーブル](https://learn.microsoft.com/ja-jp/windows/win32/msi/error-table)、[英語のヘッダー](https://learn.microsoft.com/en-us/windows/win32/msi/error-table) を参照。レコードのフィールド 0 に書式のあるエラーと警告を、当該 PE 内の UI ハンドラーへ通知する。正の番号にはパッケージ指定のヘッダーを優先し、既定値の対象は 1041 と 1033。通知フィルター、静音時、コールバックの返値、レコードの変更を分けて扱う。メッセージ文字列は外部に送らない。既定のダイアログ、書式のない番号だけのエラー、致命的エラーは未対応。

### セッション管理者による単一 MSI の割り当て

2026-12-29。Windows Installer 5.0 の [Privileged](https://learn.microsoft.com/en-us/windows/win32/msi/privileged)、[管理者による割り当て](https://learn.microsoft.com/en-us/windows/win32/msi/installing-a-package-with-elevated-privileges-for-a-non-admin)、[インストールの対象範囲](https://learn.microsoft.com/en-us/windows/win32/msi/installation-context)、[Package Code](https://learn.microsoft.com/en-us/windows/win32/msi/package-codes)、[LaunchCondition](https://learn.microsoft.com/en-us/windows/win32/msi/launchcondition-table) を参照した。Privileged の成立理由のうち、特定のパッケージの割り当てを実装する。UAC、グループポリシー、AdminUser、実トークンの昇格は対象外。

信頼する起動側で `--assign-msi '{大文字の PACKAGE CODE}'` を明示する。起動引数、読み取り専用の単一媒体、承認 DLL とセッションの選択はゲストや他顧客に委ねない。識別子は Summary Information の 9 番であり、署名やハッシュ検査を代替しない。`--install-service` または `--install-with-peers` の専用ボリュームで、仲介側が実際に所有する要求と空の保管域を確認したときだけ、要求番号に対応する割り当てをインストーラーに返す。この通信はゲストに見える要求の外にある。マシン指定の検証、元の ALLUSERS=1、圧縮された per-machine 媒体、現在の PackageCode と要求の一致を確かめる。INSTALL 実行中のそのセッションだけで Privileged が 1 となる。誤った割り当てはカスタムアクション前に 1625。明示の割り当てがないときは空のまま。プロパティ表、タイプ 51、ゲスト API による上書きを 5 で拒否する。

このプロパティは既存の仲介権限を反映する。書き込み権、管理者トークン、セッション間アクセス、サービス制御、ホストへの操作を追加しない。AlwaysInstallElevated は使わない。失敗時は `--install-usage` 指定で条件表の行番号だけを加える。行順は当該媒体をこの実装で読んだ順序で、Windows Installer が検査する順序に関する保証はない。

### Windows Installer のシステム表

2026-12-29。Windows Installer 5.0 の [`_Tables`](https://learn.microsoft.com/en-us/windows/win32/msi/-tables-table)、[`_Columns`](https://learn.microsoft.com/en-us/windows/win32/msi/-columns-table)、[列定義](https://learn.microsoft.com/en-us/windows/win32/msi/column-definition-format) を参照。両表の行は検証済みの列指向ストリームに残す。索引と型を照合してから SQL、キー、表の存在確認に公開する。最大 64 個のパッケージ定義表とは別に 2 枠確保し、導入対象の表数と媒体読込キャッシュには入れない。同名の定義、重複列番号、欠番、破損したキーは受理しない。参照はビューが閉じるまで維持する。

### 実行シーケンスでの原価計算

Windows Installer 5.0 の [CostInitialize](https://learn.microsoft.com/en-us/windows/win32/msi/costinitialize-action)、[FileCost](https://learn.microsoft.com/en-us/windows/win32/msi/filecost-action)、[CostFinalize](https://learn.microsoft.com/en-us/windows/win32/msi/costfinalize-action) を私有インストーラーの実行シーケンスにも接続。対象とするマシン単位の新規インストールでは、3 行の順序を検証してから、既存の計算器でサイズ、フォルダー、機能とコンポーネントの選択をセッションに保存する。以降の条件式と [Type 51](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-51) は同じ状態を使う。再起動要求・保存先の再指定は計算済みのまま適用できないので中止する。
[MigrateFeatureStates](https://learn.microsoft.com/en-us/windows/win32/msi/migratefeaturestates-action) は Upgrade 行と同じスコープのカタログを照合し、移行対象のない場合のみ続行する。旧版の選択情報を読み出して移行する処理、既存製品の変更は未対応。InstallValidate 以降の表と操作の検査は引き続き必要。

### 計算済みの場所を参照する書式

Windows Installer 5.0 の [Formatted](https://learn.microsoft.com/en-us/windows/win32/msi/formatted)、[File](https://learn.microsoft.com/en-us/windows/win32/msi/file-table)、[Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table)、[MsiFormatRecordW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiformatrecordw) に基づく。型 51 とレコードの展開器が同じ計算済みのデータを参照する。`[#filekey]` は長いファイル名を含むローカル対象、`[$componentkey]` は末尾の区切り付き対象フォルダー。初回導入で未選択、計算前、キー不在は空。実際のファイルを開かず、選択マスク、セッションのディレクトリと既存のゲストパス制限を適用する。`[!filekey]` の短い名前、ソースからの実行と保守時のパスは対象外。

`tests/msiactionform` は [CustomAction 表](https://learn.microsoft.com/en-us/windows/win32/msi/customaction-table) の宣言を読み取る自作ツール。出力するのは操作名、型、型 35 と 51 の参照種別だけ。`format` は順にプロパティ 1、ファイル 2、コンポーネント 4、短い名前 8、環境 16、区切り 32、エスケープ 64、波括弧 128 のビット和。引数、対象の値、DLL の内容を出力せず、インストール処理を実行しない。

### UI なし・基本 UI での実行対象

Windows Installer 5.0 の [InstallExecuteSequence](https://learn.microsoft.com/en-us/windows/win32/msi/installexecutesequence-table)、[InstallUISequence](https://learn.microsoft.com/en-us/windows/win32/msi/installuisequence-table)、[AdminExecuteSequence](https://learn.microsoft.com/en-us/windows/win32/msi/adminexecutesequence-table)、[AdvtExecuteSequence](https://learn.microsoft.com/en-us/windows/win32/msi/advtexecutesequence-table) を参照。計算済みの初回サービス導入だけ、実行しない UI、管理、アドバタイズ用シーケンス等の宣言を認識する。スキーマ検査は残し、当該行の読み込みを省く。表数による判定をやめ、必須名、許可された表名、サービスや DLL 起動権限との対応を検査する。

[InstallInitialize](https://learn.microsoft.com/en-us/windows/win32/msi/installinitialize-action) 以降はシーケンス番号に従って条件と即時プロパティ設定を処理し、残った必須操作の順序を検査する。処理できない有効な操作の名前・番号・型を記録して、永続化前に停止する。すでに評価した条件は後続の設定で評価し直さない。現段階ではスクリプトの事前検査であり、InstallValidate の空き容量計算やアプリケーション終了交渉などは未対応。

### 製品・コンポーネント API の参照

[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) を使う合成 PE `tests/msiclientslots` を追加。Windows Installer 5.0 のコンポーネントと機能関係の名前を比較する。名前と番号で得た値の一致だけを調べ、番号指定で関数を呼び出さず、アドレスは保存しない。不在は 0、複数一致は 65535。既存の番号を詰めたり未観測の番号を仮定したりしない。

`tests/msirowplan` はインストールを実行せず、読み取り専用媒体の機能選択と各表の対応を調べる。`--query-msi-media` で起動し、引数 `+名前=値` の先頭の + はプロパティ設定前の AppSearch を指示する。操作を実行するシーケンスとは別に集計する。コンポーネントを持つ行はローカル選択の件数、数値属性、文字数と参照形式を出力。パス、レジストリの値、コマンドライン、SDDL の本文は出力しない。MsiLockPermissionsEx と MsiFileHash の件数は表全体で適用数とは限らない。

### 新規インストールの部品登録とファイル選択

Windows Installer 5.0 の [ProcessComponents](https://learn.microsoft.com/en-us/windows/win32/msi/processcomponents-action)、[UnpublishFeatures](https://learn.microsoft.com/en-us/windows/win32/msi/unpublishfeatures-action)、[PublishFeatures](https://learn.microsoft.com/en-us/windows/win32/msi/publishfeatures-action) を参照した。空の製品領域で、選択された部品の GUID、ファイル又はディレクトリのキーパス、機能名と選択結果を一つの登録にまとめる。シーケンスに必要な処理がなければ該当する情報を公開しない。最大 64 部品と 16 機能、可変長部分は計 2,048 バイト。重複と不正な長さ・経路を保存前と再読込時に検出し、既存形式に追加部分がなくても読める。サービス、原本、選択したファイルと同じ世代で確定する。他製品との部品共有、修復、保守、レジストリをキーパスとする部品には未対応。

仲介側が確定時にファイルの所属と種類を独立に検証する。確定後のディレクトリ削除は有効な操作で、次の起動を妨げない。[MsiGetComponentPathW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathw) の有無判定を [MsiQueryFeatureStateW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestatew) の登録状態と分けた。読み取り専用の検査から任意の経路を問い合わせる権限は増やさず、仲介側が登録済みキーパスの有無だけを同時に返す。削除後の 2 と経路の組み合わせは自作試験の暫定値で、日本語 Windows 11 との比較が残る。

[RemoveFile](https://learn.microsoft.com/en-us/windows/win32/msi/removefile-table) の初回対象はリテラル名に限り、該当ファイルの不在を準備時と確定時に確認する。既存ファイルやワイルドカード、選択中の [RemoveRegistry](https://learn.microsoft.com/en-us/windows/win32/msi/removeregistryvalues-action) 行は失敗させる。[RemoveShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/removeshortcuts-action)、[RemoveFolders](https://learn.microsoft.com/en-us/windows/win32/msi/removefolders-action)、[RemoveEnvironmentStrings](https://learn.microsoft.com/en-us/windows/win32/msi/removeenvironmentstrings-action) は旧製品なし、全対象未導入、新規ローカル又は処理なしを確認する。[CreateFolder](https://learn.microsoft.com/en-us/windows/win32/msi/createfolder-table) で必要な親も登録する。削除実行や書き込み側のアクションをこの判定で許可することはない。

[File](https://learn.microsoft.com/en-us/windows/win32/msi/file-table) の数値の版・言語と Vital 属性、[MsiFileHash](https://learn.microsoft.com/en-us/windows/win32/msi/msifilehash-table) の列、Options、版なしファイルへの参照を確認する。CAB は全件の配置を照合し、展開時に選択分だけを保存する。既存ファイルの再利用を認めないので、ハッシュ値による置換判定は未実装。原本は仲介側が固定した媒体から追記し、原本と選択したファイルの合計が収まらない場合は全体を 1603 とする。

### ローカルファイルへのシェルリンク

[MS-SHLLINK 10.0、2025-11-21](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/16cb4ca1-9339-4d0c-a68d-bf1d6cc0f943) の [Header](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/c3376b21-0931-45e4-b2fc-a48ac0e60d15)、[LinkInfo](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/6813269d-0cc8-4be2-933f-e96e8e3412dc)、[VolumeID](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/b7b3eea7-dbff-4275-bd58-83ba3f12d87a)、[StringData](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/17b69472-0f34-4bcf-b290-eccdb8de224b) から `src/shelllink.h` を実装。ゲスト C ドライブの固定ディスク、空ラベルでパスを ANSI と Unicode の両方に記録する。ターゲットは現在 ASCII で損失なく表せるパスに限定し、説明、作業ディレクトリ、引数、アイコン位置には UTF-16 を使う。時刻は未設定。UNC、代替ストリーム、親への移動、不正な UTF-16、容量不足は書き込み前に拒否。シリアライズだけで起動権限は付与しない。広告ショートカットと追跡情報は未実装。

### 導入時のローカルショートカット

Windows Installer 5.0 の [CreateShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/createshortcuts-action)、[Shortcut](https://learn.microsoft.com/en-us/windows/win32/msi/shortcut-table)、[Icon](https://learn.microsoft.com/en-us/windows/win32/msi/icon-table) に基づき、選択済みファイルを参照する非広告リンクを作成。インストール操作の該当時点で対象、引数、作業先を確定する。リンク先は原価計算でローカルになった File 行の完全パスに限り、作業先は計算済みフォルダーに限定。説明、表示方法、ボリューム番号、ファイルサイズとアイコン参照を記録する。同一キーの ICO は 1 個だけを共有する。Icon 表は Binary 表とは独立の名前空間に結び、実行イメージの許可対象にしない。

[ICO のファイル構造](https://devblogs.microsoft.com/oldnewthing/20101018-00/?p=12513) はディレクトリと各画像の範囲を確認し、画像自体はデコードしない。ICO は 1 MiB・64 項目まで。PE 内アイコンや表示リソースの指定は未対応。リンクと ICO は同一の私有ボリュームの範囲内で、選択 CAB メンバーの後、仲介側の原本キャッシュの前に格納する。容量、重複、親ディレクトリ、登録の検証を経て一括確定。スタートアップフォルダー内のリンクを作っても、起動権限や自動実行は付与しない。

### 導入先ごとのレジストリの読み取り

[Windows Installer 5.0 Registry 表](https://learn.microsoft.com/en-us/windows/win32/msi/registry-table) のマシン単位導入に備え、既存のキー予算を共有し、キーの永続識別にハイブを含めた。従来のデータは HKCU のまま。利用者からの HKLM は読み取り専用に保つ。製品の 64 ビット側 Software と組込み Microsoft を別に管理し、製品で OS の版を上書きできない。保存時の親子関係、復元時の所属、同名キー、列挙を区別する。HKCR で利用者とマシンの Classes の統合が必要なら未対応とする。製品キーを与える処理は別に検証する。

### ID リストを持たないローカルリンク

[MS-SHLLINK 10.0 2.5.4](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/2224d03c-f417-44a0-81e3-df169938ba72) の 788 バイトのブロックに固定パスを両形式で記録し、HasExpString と PreferEnvironmentPath を設定。環境変数を参照しないよう対象パスの % を拒否する。LinkInfo だけでは Windows の IShellLinkW がこの入力のパスを返さなかったため。実在する対象の探索、リンクの移動後の追跡や起動は対象外。

### WriteRegistryValues とコンポーネント

[Windows Installer 5.0 の Registry 表](https://learn.microsoft.com/en-us/windows/win32/msi/registry-table)、[WriteRegistryValues](https://learn.microsoft.com/en-us/windows/win32/msi/writeregistryvalues-action)、[Component 表](https://learn.microsoft.com/en-us/windows/win32/msi/component-table)、[MsiGetComponentPathW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathw) に基づく。新規の割り当て済みパッケージでローカルに選択された 64 ビット部品だけを処理する。Root -1 はマシン、0 はマシンの Classes、1 は利用者、2 はマシン。Software の下に限定し、HKLM の Microsoft は予約。既定値、空文字列、展開可能文字列、数値、バイナリ、キーだけの作成、アンインストール専用の区別を試験する。未対応の書式や 32 ビット側、既存値置換は失敗とする。部品パスは 20～22 のルート番号で表し、キーのみなら末尾に区切りを加える。

仲介側でも PackageCode と割り当て、型、長さ、キーの所属、重複、空き数、部品の参照が今回の変更にあることを検証する。PackageCode は署名の代わりにはならない。準備と確定のたびにキーと値のみを複製し、確定時にファイル、サービス、製品と同時に反映する。ハンドルと登録済み通知は残し、利用者の変更だけを通知する。合計 2,048 バイトの追加データも従来の 4,096 バイト要求内に収める。実行中の削除、更新、ロールバック用スクリプト、多重文字列、一般のマシン設定は未対応。

### 導入時の外部プログラムの識別と署名比較

[Windows Installer 5.0 の型 34](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-34) は Source で作業ディレクトリを、Target で実行ファイルと引数を指定する。[実行時期](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-in-script-execution-options) と[戻り値の扱い](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-return-processing-options) は独立する。3170 は同期の遅延処理で、終了コードを無視する指定を含む。未実行を成功として扱わない。コマンドをホストに渡さない。

検査 PE はコマンド文字列や引数を出力せず、公開表のアクション識別子、作業先・プロパティの種類と参照形式だけを分類する。比較 Windows のみで [MsiRecordReadStream](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordreadstream)、[SetupIterateCabinetW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupiteratecabinetw)、[通知の仕様](https://learn.microsoft.com/en-us/windows/win32/setupapi/spfilenotify-fileincabinet) と [Win32 公開定数](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/SetupAPI.h) を参照。マシン別に固定した MSI の署名と一致を確認し、専用ディレクトリで 1 回 1 要素を検査する。対象名からパスを作成しない。第三者のプログラムは起動・登録・公開しない。

### MSI 内の実行ファイルの原本照合

既存の `tools/cabinet-source` の外側全体と範囲ごとの SHA-256 検査を、MS-CFB の通常・ミニストリーム内の MS-CAB 1.3 にも適用した。指定された名前を完全一致で探し、ローカルのパスには使わない。読み取り回数、32 MiB、seccomp、単一リンク、所有者のみ読み取り、出力はパイプだけという境界を維持。全ブロックとメンバーの確認後に再読して比較する。`tools/compare-msi-member` は異なる 2 つの固定された媒体の読み取りが両方とも成功し、全バイトが一致した場合に限定して一致を報告する。署名・許諾や起動許可は別に確認。

### 大容量 PE32+ の実行を伴わない配置検査

[PE 形式のセクション表と例外ディレクトリ](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)と [MSVC 17.0 の x64 例外情報](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170)を参照。対象は引き続き AMD64 と ARM64 の PE32+。`--inspect-paged-program` は明示指定の単一ファイルに限定する。32 MiB のプロセス上限、26 MiB のイメージ領域、64 MiB の仮想イメージ上限は維持する。検査だけのプロセスと仲介側は文字変換用の 256 KiB を予約しない。

仲介側は利用者に紐づけた読み取り専用のボリュームから順に 1 回だけ転送する。フィルター内で先頭 64 KiB から RX かつ書き込み不可のセクションを探す。ファイルの 512 KiB 付近から、ゲスト RVA が 4 KiB 境界となる位置で 8 MiB を省く。全セクションを再検証し、オフセットと RVA の対応、前後の長さ、圧縮後の領域、後続するゼロ初期化区間を確認。証明書、デバッグ情報、再配置などが省いた領域の実データを必要とすれば拒否する。開始位置と例外関数の範囲は全ページで実行権限を検査する。検査モードにはゲスト命令への制御移行も再読込もない。

### 必要になった実行ページの転送

`--paged-exe FILE` は単独プロセス用。26 MiB 超、32 MiB 以下で上記の RX 区間を持つ PE32+ が対象。指定ファイルは所有者だけが読み取れる 0400 の通常ファイル、リンク数 1 に限定し、親ディレクトリもシンボリックリンクをたどらない。既存のメディア用読み取り FD とフィルターを使い、MSI メディア、永続ボリューム、追加 DLL と併用しない。ロックは協調的なので、ホストからの改変を防ぐにはファイルを信頼できる作業領域に置く必要がある。

起動前にファイル全体を写す方式は 32 MiB のアドレス空間に収まらなかった。代わりに仲介側が 1 回だけ順に読み、既定オフセットから 8 MiB と 4 KiB を匿名領域に保持する。受信完了後の原本再読込を拒否する。ワーカーからの要求は 4 KiB ごとに 1 回だけ認め、経路、512 バイト単位のずれ、同一区間内のページ番号、返信サイズを検査する。IPC の回数制限は既存と同じ。ゲストの LastError と長い入出力用のデータは保持する。

PE の検証とインポートの解決が終わるまでページ取得は有効にしない。実行中も命令取得と通常の読み取りはページ権限を再検査する。取得したページは主イメージの 26 MiB 内でゼロ初期化領域と容量を共有し、ポインターを無効にする追い出しは行わない。CPU のページ境界をまたぐ最大 32 バイトの読み取りを試験。連続したバッファーを確保できない API、領域を使い切った場合、未対応の巻き戻しでは停止する。Linux の実行可能マッピングは作らない。

### アプリケーションの互換性宣言と DPI の比較

[Microsoft のアプリケーションマニフェスト](https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests) は Windows 10 1903 以降の `maxversiontested` を 1 件と説明している。複数宣言の扱いは同じ PE を Windows でも動かして判定する。[プロセスの高 DPI 設定](https://learn.microsoft.com/en-us/windows/win32/hidpi/setting-the-default-dpi-awareness-for-a-process) に従い、Windows 10 1607 以降での新旧 2 形式の優先順位を比較する。`tests/appsettings` は複数の対応バージョン、宣言上の Per Monitor V2、旧設定の Per Monitor と [Common Controls 6](https://learn.microsoft.com/en-us/windows/win32/controls/cookbook-overview) を組み合わせた自作のコンソール PE。コンテキスト値は不透明なので [AreDpiAwarenessContextsEqual](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-aredpiawarenesscontextsequal) を使う。

### Windows 11 向けのアプリケーション宣言

[Application manifests](https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests)、[プロセスの DPI](https://learn.microsoft.com/en-us/windows/win32/hidpi/setting-the-default-dpi-awareness-for-a-process)、[共通コントロール v6](https://learn.microsoft.com/en-us/windows/win32/controls/cookbook-overview) の公開仕様を確認した（Win32、2026-12-29 参照）。対応 OS の GUID、最大試験版、DPI 設定を分けた。`maxversiontested` は最大 64 件、各項目は 0〜65535 の 4 成分として最大値を保持する。`dpiAwareness` の列挙順と従来の `dpiAware` の優先順位を反映し、不明の設定や曖昧な宣言はロード時に停止する。

[DPI コンテキスト](https://learn.microsoft.com/en-us/windows/win32/hidpi/dpi-awareness-context) はプロセスの初期値をスレッドから照会できる。モニターは単一の 96 DPI、スレッド個別の変更とモニター間移動は未対応。`Microsoft.Windows.Common-Controls` v6 の依存を検証し、[DLLVERSIONINFO](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/ns-shlwapi-dllversioninfo) の 20 バイト形式に対応。`DllGetVersion` は OS ビルドと別の値を返すため、Windows Server の比較結果を仮採用する。任意のアセンブリの探索、テーマ適用、`DLLVERSIONINFO2` は未対応。

### MSI の遅延 EXE 呼び出し

Windows Installer 5.0 の [種類 34](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-34)、[戻り値](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-return-processing-options)、[遅延実行](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-in-script-execution-options)、[セキュリティ](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-security) を確認した。`--assign-msi` 付きの新規インストールで `--msi-program 3170 RunJob 'GuestApp\job.exe' 29363712 SHA256 '--local verify'` のように 1 件だけ明示許可できる。`--msi-program-bare` は空白がないパスの引用符なし表記を指定する。どちらも引数の解釈やシェル起動はしない。作業ディレクトリ、インストール先、アクション名、展開後コマンド、種類、ファイル長を照合する。26 MiB 超のページ供給型 EXE に限定した。

実行計画を確定し、非公開領域で全ファイルが揃った後に独立ワーカーへ渡す。ブローカーは対象ファイルを先頭から SHA-256 に入力し、末尾まで一致する前に命令取得を許可しない。開始前、読み取り中、実行中、終了報告後の各段階で IPC を制限し、通常終了を確認するまで公開を禁止する。3106 は終了 0、3170 は通常終了なら非 0 も許す。どちらもローダーの失敗・例外による中断・終了報告の欠落は失敗。DLL 検索、任意の子、シェル、外部通信、ホスト権限の付与は未許可。通常の MSI が遅延 EXE から別ファイルやレジストリを操作する場合や、複数の副作用を交互に実行する場合の再現は未対応。

### ゲストで切り替えたスタック

Win32 の [GetCurrentThreadStackLimits](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadstacklimits)、[VirtualAlloc](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc)、[ベクター例外](https://learn.microsoft.com/en-us/windows/win32/debug/vectored-exception-handling)、MSVC 17.0 の [x64](https://learn.microsoft.com/en-us/cpp/build/stack-usage?view=msvc-170) と [ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170) の ABI を確認した。ユーザーモードではスレッド作成時の領域外でもスタックを使える。システムが割り当てた範囲の照会値を保持したまま、例外・コールバック用のフレームは実行中の SP を起点に検証する。追加で認めるのは単一のプライベート予約内の連続した読み書き可能なコミット範囲。ガード、解放・未コミット、他の予約への復帰は拒否する。ファイバー API、任意の GUI 再入、複数の予約を横断する巻き戻しは未対応。

20 MiB 超の主イメージで PE 検証後の未使用領域を最大半分かつ 2 MiB まで切り分け、`VirtualAlloc` の裏付けに使う。初回参照・コミット時にゼロ化し、命令・未初期化データの格納上限を同じバイト数だけ下げる。バッファーの重複、実行可能なホストメモリ、新しいマッピング、プロセスの 32 MiB 制限の変更はない。

### インストール後の Path

Windows Installer 5.0 の [Environment テーブル](https://learn.microsoft.com/en-us/windows/win32/msi/environment-table) と [WriteEnvironmentStrings](https://learn.microsoft.com/en-us/windows/win32/msi/writeenvironmentstrings-action) を 2026-12-29 に確認した。新規の明示割り当てに限り、選択されたコンポーネントによる `=-*Path` と `[~];[ディレクトリ識別子]` の 1 件に対応。接頭記号の順序と変数名の大文字小文字には依存しない。実行計画で展開結果と原価計算時のディレクトリを比較し、ブローカーで相対パスとディレクトリの存在を検証する。一般の MSI レジストリ書き込みでは SYSTEM 配下を許可しない。専用の追記操作だけを HKLM の `SYSTEM\CurrentControlSet\Control\Session Manager\Environment` に反映する。

登録内容は、同じボリュームを次回開く際に製品・読み取り専用レジストリ・実在ディレクトリと照合する。ブローカーから渡すのは検証済みの相対ディレクトリ 1 件。既定のプロセス環境内で合成し、ホストの PATH、起動済みの環境、呼び出し元から渡された環境や継承ブロックを変更しない。アンインストール時の削除、任意変数、複数行の追記、環境変更のブロードキャストは未対応。

### 明示した起動時の命令数

`--startup-slices N` で、単独の一時プロセスか事前に割り当てた遅延 EXE に、初回を含め 2〜8 区間を許す。1 区間は 100 万命令。指定なしは従来の 1 区間。新たにインストーラーや対話セッションの枠を転用することはできない。ブローカーは送信元、起動段階、通し番号、消費量、単調時計によるセッション開始後 30 秒の期限を照合する。指定時はプロセス CPU 時間を 1 秒に制限する。アドレス空間 32 MiB と IPC 上限は維持する。

### 外部 MSI の文字列

`_StringPool` を索引に変換し、`_Tables` と `_Columns` の読み取りと検証を終えた場合に限り、32 KiB の作業領域のうちスキーマより後ろを追加の UTF-16 文字列用に使う。通常の格納領域に入らない 1 文字列を丸ごと移し、サロゲートペアや参照先を分割しない。重複や不正な符号化を検出した場合はカーソルを進めない。両方の容量を使い切った場合は 50 を返す。ローカルの MSI ではファイル全体を保持するのでこの領域を再利用しない。

### PE リソース検証のスタック使用量

リソースの重複検出用ビットマップは、8 MiB のディレクトリ上限に合わせて小さな入力でも 256 KiB を要した。ルートと各子ノードはそれぞれディレクトリまたはデータエントリを 1 件だけ追加するため、4097 件を上限とするソート済みの区間列で置き換えた。半開区間の終端を二分探索し、名前が 4 バイト境界の途中で始まる場合を含め、メタデータとの重なりを拒否する。名前同士の共有は引き続き許す。ペイロードの容量、ノード数、再帰の深さ、保護属性の制約は変えない。

### 起動時の書き込み領域

`--startup-slices` の対象 EXE に限り、疎な仮想メモリの裏付けを最大 4 MiB にした。通常の 2 MiB のゲストアドレス範囲、予約範囲、コミット上限、ページ保護、32 MiB のプロセス上限は維持する。通常サイズの単独実行ではフィルター設定前に確保できるときだけ 2 MiB 追加する。大型 PE では検証済みの未使用イメージ領域から、ゼロ領域とコード補充用に最低 2 MiB 残せる場合だけ既定の分割より多く割り当てる。実行中の移動・追加マッピングはない。疎なページが追加領域に収まる間は通常の割り当て範囲を狭めない。

### インストールスクリプト内の DLL

2026-12-29。Windows Installer 5.0 の [DLL 型](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[スクリプト内の実行](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-in-script-execution-options)、[実行時に参照できる情報](https://learn.microsoft.com/en-us/windows/win32/msi/obtaining-context-information-for-deferred-execution-custom-actions)、[セキュリティ](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-security)、[戻り値](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-return-values) を確認。割り当て済みの新規サービスインストールに限定し、`InstallServices` 後、`StartServices` と `RegisterProduct` より前の 3073（DLL、同期、遅延、NoImpersonate）を 1 件扱う。承認済み Binary キー、対象 ISA、直接エクスポート、ロード状態を計画時と実行時に照合する。ホストの権限は変更しない。後続の setter が同名のプロパティを変更しても、計画時の値を `CustomActionData` として渡す。

スクリプト内で借りるパッケージ、作成したレコードとそれ以前のハンドルを区別する。`MsiGetMode` は Scheduled のみ真。`ProductCode`、`CustomActionData` の取得と書式展開に対応する。[UserSID](https://learn.microsoft.com/en-us/windows/win32/msi/usersid) は対象 OS で未定義なので [MsiGetPropertyW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetpropertyw) の空文字列を返す。[MsiGetLanguage](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetlanguage) は現在の製品言語を返す。番号 63 は自作の [msiplanslots](../tests/msiplanslots/observed.txt) で観測した。生のデータベース、パスの展開、プロパティ更新、再帰実行を拒否する。共有ライブラリの静的データは同一の信頼単位内にある。DLL 間の隔離、非同期・ロールバック・コミット用 DLL、未公開サービスの設定変更はこの機能の対象外。

### 通常ファイルのオープンと常駐ページの診断

2026-12-29。[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)、[再解析ポイント](https://learn.microsoft.com/en-us/windows/win32/fileio/reparse-points)、[アクセス権](https://learn.microsoft.com/en-us/windows/win32/fileio/file-access-rights-constants) を確認した。ローカル仮想ディスクには先読みキャッシュ、再解析ポイント、偽装を行うサーバーがない。順次・ランダムアクセスのヒント、通常のファイルを再解析せず開く指定、匿名・識別レベルの指定をこの範囲で扱う。パイプやデバイス、UNC に同じ扱いを広げない。再解析を無効にした CREATE_ALWAYS を拒否し、共有・権限検査はブローカーで行う。未対応のフラグ、アクセス権、共有、テンプレートは別に診断する。

通常レイアウトの大きな EXE（8 MiB 超の枠、最大 20 MiB）の明示的な起動時は、プロセス全体の制限内で疎なページを含む領域を最大 5 MiB まで試す。ページ不足と物理的に連続した範囲を提供できない場合を区別する。前回の CI で `MsiGetLanguage` の実装を反映していなかった `tests/installer-linkage` は、Windows 参照結果の 25 項目目だけを新たに照合する。未実装の名前は引き続き解決不可とする。

### 新規インストールの公開順序

2026-12-29。Windows Installer 5.0 の [RegisterUser](https://learn.microsoft.com/en-us/windows/win32/msi/registeruser-action)、[RegisterProduct](https://learn.microsoft.com/en-us/windows/win32/msi/registerproduct-action)、[PublishProduct](https://learn.microsoft.com/en-us/windows/win32/msi/publishproduct-action)、[InstallExecute](https://learn.microsoft.com/en-us/windows/win32/msi/installexecute-action)、[RemoveExistingProducts](https://learn.microsoft.com/en-us/windows/win32/msi/removeexistingproducts-action) を確認。`ProductID` が未設定ならユーザーの登録は発生しない。設定済みの登録は未対応として停止する。製品公開は新規のマシン単位、選択されたローカル機能あり、コンポーネント・製品・機能の登録順を検証できる場合に対応する。

実行スクリプトは 1 個。`InstallExecute` から `InstallFinalize` の間に実行対象がないか、削除対象のない `RemoveExistingProducts` だけなら、全体の事前検査後に既存のスクリプト実行と公開処理に進む。既存製品の有無と Upgrade テーブルの検証に加え、全行の ActionProperty が空であることを要求する。途中の状態を観測・変更する処理、実際の削除、保守モード、広告のみのインストールには対応しない。

### 非連続な常駐ページと作成時の属性（2026-12-29）

ゲストで連続する二ページの裏付けが別々でも、命令の読み書き（32 バイト以下、二オペランドまで）を扱う。全域のコミット状態とアクセス権を検査し、既に他のオペランドが参照したページを動かさず一命令だけの領域で結合する。保留例外時は書き戻さない。実行権、API の連続バッファ、常駐上限は変更していない。並列 CPU 間のアトミック性は未検証。

[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) と [File Attribute Constants](https://learn.microsoft.com/en-us/windows/win32/fileio/file-attribute-constants)（Win32、2026-12-29 参照）に基づき、作成時の `FILE_ATTRIBUTE_READONLY` を保存。作成時に得た書き込みハンドルは使える。再オープン時の書き込みと削除を拒否し、既存のファイルを開く場合に作成属性を上書きしない。暗黙の ACL やファイルシステム全般の再現は対象外。

### 条件式の決定と二つの公開プロパティ（2026-12-29）

[Conditional Statement Syntax](https://learn.microsoft.com/en-us/windows/win32/msi/conditional-statement-syntax) と [MsiEvaluateConditionW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msievaluateconditionw)（Windows Installer、2026-12-29 参照）。費用計算後の内部シーケンスで、存在しない構成要素の状態を一時的に未確定として保持する。論理和の他方が真、論理積の他方が偽など結果が決まる場合だけ判定する。両辺の構文を検査し、不正な構文や未確定の最終結果は 13。これは安全側に限定した実装。公開照会での欠落名の扱いは `tests/msistates` の比較結果のまま。

完全インストールの `--msi-property` は異なる公開キーを二つまで受け付ける。起動時の承認列、MsiInstallProduct の引数、仲介側の要求を UTF-16 の順序と空白まで照合する。固定長要求の上限を変えず、保守や変換指定、パス、重複を拒否。専用サービスが文法を検査して各値を設定し、実行側でも値と対象フォルダーを照合する。一般の MSI コマンド行構文は未対応。

### インストール中の依存サービス起動（2026-12-29）

Windows Installer 5.0 の [ServiceControl](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table)、[InstallServices](https://learn.microsoft.com/en-us/windows/win32/msi/installservices-action)、[StartServices](https://learn.microsoft.com/en-us/windows/win32/msi/startservices-action) を参照。`--install-start-with-peers client.exe installer.exe job.exe network.exe` では、導入を担当するプロセス、登録するサービス、四つの依存サービスを持つプロセスを別々のスロットと専用パイプに割り当てる。仲介側が検証したイメージと要求が一致したときだけ開始する。遅延 EXE の待機枠を通常のデスクトップや外部のプロセス番号として公開しない。停止通知も各ディスパッチャーの所有者へ送る。完了待ちキューはクローン後の仲介側だけに配置して、子のアドレス空間を節約する。

子ウィンドウ番号は従来どおり `ClientLimit` 個のデスクトップ利用者にだけ割り当てる。インストール中だけ存在できる画面なしの第 5 プロセスには割り当てない。全世代を使い切った後の拒否、4 面の描画、非表示面とフォーカスの試験でも同じ上限を使う。

### SSPI のパッケージ照会（2026-12-29）

Win64 の [SecPkgInfoW](https://learn.microsoft.com/en-us/windows/win32/api/sspi/ns-sspi-secpkginfow)、[QuerySecurityPackageInfoW](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-querysecuritypackageinfow)、[EnumerateSecurityPackagesW](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-enumeratesecuritypackagesw)、[FreeContextBuffer](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-freecontextbuffer) を参照。`secur32.dll` の A/W で名前の大文字小文字を区別せず、構造体と文字列を呼出ごとの専用領域に格納する。配列全体を一括解放し、内部ポインターと別種の割り当てを拒否する。

列挙対象は Negotiate、NTLM、Kerberos の 3 件だけ。バージョン、RPC ID、最大長、能力フラグは自作 PE が Windows Server 2025 で観測した対象の記述。コメントは互換層の説明。Windows 11 日本語版の全一覧や認証処理との一致は未確認。[AcquireCredentialsHandleA](https://learn.microsoft.com/en-us/windows/win32/api/sspi/nf-sspi-acquirecredentialshandlea) と W では資格情報を読まず、既知の名前にも `SEC_E_UNSUPPORTED_FUNCTION` を返す。認証、トークン交換、ネットワーク接続には使用できない。

### MSI の権限指定を検査する（2026-12-29）

Windows Installer 5.0 の [MsiLockPermissionsEx](https://learn.microsoft.com/en-us/windows/win32/msi/msilockpermissionsex-table)、SDDL 改訂 1 の [ACE](https://learn.microsoft.com/en-us/windows/win32/secauthz/ace-strings)、[SID 別名](https://learn.microsoft.com/en-us/windows/win32/secauthz/sid-strings)、[サービスのアクセス権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights) を参照。`tests/msirights` は読取専用の自作 PE。対象の表、コンポーネントの選択、条件の評価、継承指定、既知の権限と主体だけを報告し、未知の SID やプロパティの内容は出力しない。`tools/author-msi --permissions` で生成する自作 MSI には無効な条件を持つ 2 番目の同一フォルダー指定も含める。読み取り、競合の検出、権限の保存、アクセス判定は別々に確認する。

### 同じ導入で大型のサービスと遅延 EXE を検証する

Linux 4.19.0-gvisor x86-64 で検証した限定構成。通常の参照 PE に加えて `--msi-service-pin BYTES SHA256` を指定する方式を、製品の割当、カタログ、遅延 EXE の承認と同時起動を使う場合に限定した。サービス名の引数はゲストのファイル名だけに限る。個別の 32 MiB のアドレス空間に二つの EXE を常駐させず、サービス起動前に遅延実行のページ置場を再利用する。導入中に保持するサービスの先頭部分は、遅延プログラムの終了後に元のアーカイブから戻し、元の先頭部分のハッシュと突合してから渡す。

全ゲストを作った後、媒体を開く前に検証用のプロセスを二つ作る。片方はサービス全体と復元した先頭、最後の再照合、もう片方は遅延 EXE 全体の検証を担当する。親の状態ロック下で、非公開領域の読み取り順、回数、要求元を仲介側が固定する。検証側にのみ対象 FD に対する pread を許可し、ゲストへの FD 委譲は行わない。パッケージと PE の読み取りはプロセスごとに独立した読み取り専用の受け渡し領域を使う。他のゲストの領域は外し、要求と応答は既存の専用パイプで同期する。Linux の [mmap](https://man7.org/linux/man-pages/man2/mmap.2.html)、[mprotect](https://man7.org/linux/man-pages/man2/mprotect.2.html)、[seccomp](https://man7.org/linux/man-pages/man2/seccomp.2.html) の公開仕様を参照した。

個々の CPU 上限 1 秒、アドレス上限 32 MiB、読み取り予算、待機期限を据え置いた。補助プロセス分はセッション合計に加わる。合計の CPU、メモリの制限と他テナントとの隔離は別途 cgroup と実機で検証する。

### 導入時のアクセス制御と階層化した PE の格納先

2026-12-29。Windows Installer 5.0 [MsiLockPermissionsEx](https://learn.microsoft.com/en-us/windows/win32/msi/msilockpermissionsex-table) と Win32 の [継承規則](https://learn.microsoft.com/en-us/windows/win32/secauthz/ace-inheritance-rules)、[アクセス判定](https://learn.microsoft.com/en-us/windows/win32/secauthz/how-dacls-control-access-to-an-object)、[サービス権限](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights)、[監査](https://learn.microsoft.com/en-us/windows/win32/secauthz/audit-generation) を参照した。

* 新規導入で選択したサービス、フォルダー、ファイルを MSI のキーから解決する。条件を満たす行の重複と無効な記述子を拒否する。仲介側で型、長さ、対象、ACL を検査し直し、同じトランザクションで作成した対象に限って適用する。既存フォルダーへの権限追加、レジストリの ACL、所有者指定、未知の ACE は未対応。
* ファイル系の明示指定は保護された DACL に限定。導入で設定した所有者を仮想 SYSTEM とし、現在の利用者に所有者固有の変更権を与えない。親から子へ設定し、継承する汎用権限と具体化した権限が異なれば、ディレクトリでは有効な ACE と次の子へ渡す ACE を分ける。内部の所有者印はゲストの制御フラグに含めない。管理者、通常ユーザー、サービスの全トークンを区別した運用は未対応。
* サービス用には DACL と任意の監査 SACL を同じ保存レコードの版 4 に保持し、以前の形式も読み取る。OpenService の要求権限と ACE を順番に評価する。監査は仲介プロセス内の直近 16 件だけを保持し、Windows のセキュリティイベントログや永続的な監査ポリシーは未実装。
* `--image-dir`、`--peer-image-dir`、`--process-image-dir` のディレクトリ指定は仮想ボリューム内の相対名。通常のファイル要求と同じ規則を各階層で適用し、全体長、ファイル名、承認バイトの照合を残す。Linux 上の参照ファイルとゲスト内で起動するパスを分離する。

### 一つのボリュームにフォルダー、登録値、権限を収める

2026-12-29。Windows Installer 5.0 の [Directory](https://learn.microsoft.com/en-us/windows/win32/msi/directory-table)、[Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table)、[CreateFolder](https://learn.microsoft.com/en-us/windows/win32/msi/createfolder-table) を参照。`DefaultDir` が `.` の場合や異なるキーから同じ配置先を指す場合、ソース側の指定とキーごとのパスは保持し、作成要求を一つにまとめる。KeyPath が空の部品は、ファイルの配置先と明示的な作成先が決まってからディレクトリの存在を確認する。空のディレクトリを暗黙に追加しない。

パッケージ領域を明示したスコープ付きボリュームは 22 項目までとした。Win32 の一覧は最大長の名前とドット項目を含めて 4096 バイト以内に収まる。NT の詳細な一覧は 4096 バイトを上限にハンドルが持つ位置から再開する。通常の上限 16 件、ACL 総量 16 KiB、既存スロットの長さ、媒体やペイロードの予算は維持する。この拡張を使った保存物の旧版での読込は保証しない。

ファイル一覧とサービス登録の合計が 4096 バイトを超える場合、ファイル一覧の上限を保ち、登録記録だけを最大 7168 バイトの専用領域に分けて同じパイプで受け取る。仲介側で受信前に送信者と進行中のインストール要求を検査する。準備済みの記録への上書きは禁止し、公開時にも意味を再検証する。一般の IPC メッセージは従来のまま。

### 製品登録とインストール済みアプリの照会

2026-12-29。Windows Installer 5.0 の [Uninstall キー](https://learn.microsoft.com/en-us/windows/win32/msi/uninstall-registry-key)、[RegisterProduct](https://learn.microsoft.com/en-us/windows/win32/msi/registerproduct-action)、[ARPSYSTEMCOMPONENT](https://learn.microsoft.com/en-us/windows/win32/msi/arpsystemcomponent)、[ARPNOMODIFY](https://learn.microsoft.com/en-us/windows/win32/msi/arpnomodify)、[ARPNOREMOVE](https://learn.microsoft.com/en-us/windows/win32/msi/arpnoremove)、[ARPNOREPAIR](https://learn.microsoft.com/en-us/windows/win32/msi/arpnorepair) を参照した。

対象はスコープごとの新規、全ユーザー向けの製品 1 件。旧形式では一覧非表示の製品を保持する。一覧に載せる場合は製品情報の版 2 に明示的な表示フラグと任意のアイコン参照を保存する。読み取り専用の `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{ProductCode}` を確定済みの製品情報から仲介側で構築する。インストール前、一覧非表示、32 ビットビューではこの製品を公開しない。既存の Microsoft 以下への書き込み禁止を維持する。

* パス全体が従来の単一名の長さを超えるため、マシンキーのオープン時に各階層を照合する。InstallDate は仮想時刻の日本時間、EstimatedSize はキャッシュに先行するインストール済みデータの合計を KiB に切り上げる。Windows 独自の見積もりと完全に同じかは未検証。
* アイコンは MSI の Icon 表から取得し、ショートカットと同じ対象は共用する。仲介側は同じ導入で作成する Installer 内の ICO に限り登録を受理する。アプリの登録情報から直接コードを実行する経路は設けない。
* 変更、削除コマンドの表示と保守処理は別項目。保守モード、コントロールパネルの画面、すべての任意プロパティ、正規 Windows 11 日本語版との一致は未対応。未対応の追加属性は拒否する。

### 保護された DACL の自動継承指定

Windows 11 26H2 日本語版向け、Windows Installer 5.0 での新規作成。Microsoft Learn の [Security Descriptor String Format](https://learn.microsoft.com/en-us/windows/win32/secauthz/security-descriptor-string-format)、[SECURITY_DESCRIPTOR_CONTROL](https://learn.microsoft.com/en-us/windows/win32/secauthz/security-descriptor-control)、[Automatic Propagation of Inheritable ACEs](https://learn.microsoft.com/en-us/windows/win32/secauthz/automatic-propagation-of-inheritable-aces)（2026-12-29 参照）に従い、`P`（親からの変更を遮断）と `AI`（自動継承モデルを使用）の併記を扱う。`AI` は各 ACE の継承元を示すフラグとは独立。新しく作成する子には継承対象の ACE と `AI` が伝わる。既存の子の書き換えを要求する `AR` は 50 で拒否する。作成時の保護指定、対象検証、既存のアクセス判定は維持した。

ブローカーへ渡す種類の上位ビット 0x0400 だけをファイルとディレクトリに許す。サービスへの流用、SACL 制御、余分なビットを拒否する。保存時と再読込時に制御語を検証し、ゲストに公開する自己相対記述子には内部所有者フラグを出さない。既存サービスの ACL 形式に変更はない。

### インストール中の失敗と使用量

`--install-usage` に限り、保管領域の準備、CAB 展開、追加データ、原本コピー、遅延プログラムと DLL、確定のどこでエラーになったかを報告する。報告するのは固定された段階名と処理の戻り値だけ。ゲストへ返す MSI の結果は従来どおりで、インストーラーの失敗を握りつぶさない。

### 大容量 MSI の保存処理の計測

32 MiB 以上の割当で `--install-usage` が有効なとき、準備完了、ペイロード転送完了、コピー完了、32 MiB 境界を記録する。固定の段階名、バイト数、開始からの経過時間、取得できる場合に仲介プロセスの累積 CPU 時間を出す。コピー完了後も再検証と確定が必要。小さな MSI の既存の出力順序を保つ。Linux 6.12 の [時刻 ID](https://github.com/torvalds/linux/blob/v6.12/include/uapi/linux/time.h)、[clock_gettime(2)](https://man7.org/linux/man-pages/man2/clock_gettime.2.html) と [getrlimit(2)](https://man7.org/linux/man-pages/man2/getrlimit.2.html)（2026-12-29 参照）を確認した。経過時間だけで CPU 制限への到達とは判定しない。

保管ページの CRC-32 は 16 バイトずつ計算する。従来の多項式、シリアル上下、ページ番号、ディスク形式を維持した。CRC は書き込み破損の検出用で、実行の承認には別に SHA-256 とバイト比較を要求する。作業表は 4 KiB から 16 KiB に増える。各ゲストに不要なレジストリの下書きは仲介側が同期処理中だけ確保し、過去の処理のポインターを持ち越さない。

### 大容量のインストーラーと保存境界の試験

自作 MSI と 2 本の大きな自作 PE で `tests/install-coupled --cache-start` を実行する。外部ダウンロード不要。`tools/author-msi --cache-start` は CFB v3（512 バイトセクター）の FAT と DIFAT を延長し、未使用セクターをゼロで埋める。既存の CAB と内部の PE はそのまま使う。全長 171966464 バイトの各媒体を `tests/msicachestart/PACKAGES.sha256` と照合する。参照は 2026-12-29 閲覧の MS-CFB v3 [ヘッダー](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/05060311-bfce-4b12-874d-71fd4ce63aea)、[FAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/30e1013a-a0ff-4404-9ccf-d75d835ff404)、[DIFAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/0afa4e43-b18f-432a-9917-4f276eca7a73)。

1. 誤ったサービスファイル名やパスを渡したら、公開領域に変更がないことを確かめる。別途 `tests/install-coupled` で 2 本それぞれのハッシュ不一致を検査する。
2. 正しい入力のとき、インストール元と同じ ISA のクライアント、インストーラー、遅延実行 EXE、サービスを、反対 ISA のネットワーク役と実行する。外部接続は許可しない。標準出力、保存の進捗順、全役の終了を調べる。
3. 終了後に反対 ISA の PE からキャッシュサイズを読み、製品が一意に登録済みで、停止済みサービスの EXE が承認済みの長さと SHA-256 を持つことを調べる。

試験はキャッシュの大きさと確定の境界を再現する。実製品のカスタムアクション、圧縮データの比率、ログイン、接続の代用にはできない。

### インストール元の読出しと未公開領域への書込み

遅延 EXE と大きなサービスの組で、読取専用の入力が 32 MiB 以上かつ保管量に余裕がある場合だけ補助プロセスを 2 個追加する。ボリュームや専用パイプをゲストが継承しないように生成順を固定する。既存のハッシュ照合用の 2 プロセスとは権限を分ける。各役のリソース制限は従来どおり。セッション全体の CPU とメモリ消費は個別に合算して評価する必要がある。

- 読出し側はロック済みの 1 媒体だけを読み、連番、シリアル、境界を検証する。先頭や末尾の端数と CAB メンバーとの境界は仲介側で処理する。
- 書込み側は入力媒体を閉じ、共有バッファを読取専用にする。最初の seccomp で公開状態と EXE の最小領域を除外し、確定した端数の後から末尾までの完全なフレームだけが収まる区間に 2 枚目のフィルターで絞る。`pwrite` の fd、ポインター、長さ、オフセットを検査する。書込み処理自体もフレームを順に進める。両者とも他のファイルを開けず、状態の公開や同期はできない。
- 1 フレームは 64 KiB と CRC 4 バイトを 4 組。準備完了と書込み確認を一方向ごとの専用パイプで渡す。仲介側の要求は 8 MiB 境界までに制限し、コピー総量、要求の課金、期限を検査する。双方の確認まで進捗を確定しない。終了時に両方を回収する。`--install-usage` の `helper` は Linux の `wait4` による各補助役の測定値。`archive broker` は仲介側の終了直前の計測。最大 RSS は共有メモリの重複を含み得る。

2026-12-29 閲覧の Linux 6.12 [seccomp フィルターの追加規則](https://docs.kernel.org/6.12/userspace-api/seccomp_filter.html)、[pread / pwrite](https://man7.org/linux/man-pages/man2/pread.2.html) を参照。パイプごとの検査順を誤ると正規の確認応答を拒否したため、`tests/isolation` に使用可能な両方向、逆向き、無関係なパイプ、別のファイル、範囲の前後、長さ違い、アドレス違い、上位ビット付きオフセットの試験を加えた。`tests/deploy.c` は順序の逆転、再送、改変したシリアル、範囲と端数の検査を含む。

### MSI メタデータの読み取り

遅延起動の大きな EXE とサービスを同時に承認したとき、既存の片方向の読取専用配送ページを `ReadMedia` でも使う。上限は通常のメッセージのデータ欄と同じ 4096 バイト。`ReadImage` と `ReadPackage` の 64 KiB の転送配列とは区別する。要求された範囲だけをコピーし、ヘッダーの受信後に読み出す。読み取り元、アクセス制御、回数とバイト数の上限を保持する。パイプだけの構成も維持する。

`--install-usage` を指定したこの構成では入力照合の終了、保存準備、ペイロード転送完了の各段階で、要求総数、メタデータとパッケージの読み取り回数、読み取り量を累積で記録する。個々のアプリの命令、API 引数、ファイル名やオフセットは記録しない。

### 待ち状態の時計

`WaitBatch` で期限がすべて無限、かつ作動中のタイマーがないときだけ、その回の満了判定に使う時計を省く。サービス制御、オブジェクト、パイプ、完了通知などの確認は続ける。期限が一つでも有限なら従来どおり照会する。インストールとサービスの期限確認が連続する場合は同じ単調時刻を使う。待機直前のタイムアウト計算には新たに取得した時刻を使う。ファイル制御情報を変更しない中間転送時は UTC 時刻も不要。`--install-usage` の入力集計に、待ち合わせと時計の要求の累計を加えた。追加の外部依存はない。

### ロック済み MSI から展開した行の受け渡し

大きなサービスと遅延 EXE の同時インストールに限り、インストーラーが展開した未検証のバイトを専用の匿名共有領域に置く。配信用の読取専用ページ、検査領域、ファイル記述子とは分ける。インストーラーの生成直前に確保し、他のワーカーと補助プロセスはマッピングを解除する。仲介側は読取専用に変更し、全員のフィルターで保護変更を禁止する。[mmap(2)](https://man7.org/linux/man-pages/man2/mmap.2.html) と [mprotect(2)](https://man7.org/linux/man-pages/man2/mprotect.2.html) の Linux 向け記述を 2026-12-29 に確認した。

要求ヘッダーは従来の専用パイプで渡す。仲介側が所有者、インストール要求、現在位置、長さ、残りの割当を検査し、定めた長さだけを自分の領域に一度コピーする。共有領域の内容は競合による変更を含めて信頼しない。CRC、実行ファイルの照合とファイル出力は私有コピーを使う。保存前のハッシュ照合と公開処理を維持した。許可対象外のワーカーからのデータは受け取らない。試験はコピー後の変更、隣接する 2 領域、異なる経路、長さの不一致を含む。

最初の 4 行用の追加領域では、手元の x86-64 で 32 MiB のアドレス空間に状態スロットが収まらず `ENOMEM` だった。この版では外部製品を実行していない。2 行、データ 128 KiB と CRC 用の 8 バイトに変更。1 フレームのディスク形式は 4 行のまま。2 回分の通信費を課す。

### MSZIP の非圧縮ブロック

[RFC 1951 第3.2.4節](https://www.rfc-editor.org/rfc/rfc1951.html#section-3.2.4) と [MS-MCI の構造](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-mci/3048c471-f739-4d30-bcb3-a962cfe84a69)（2026-12-29 参照）。`LEN` と `NLEN` を照合して入力と出力の残量を検査後、先読み済みの完全なバイトだけを取り出し、残りをまとめてコピーする。長さゼロで既に読み込んだ次のブロックのヘッダーを失わない。

### サービス待機の通信と空の照会結果の有効期限

2026-12-29。最大 8 スレッド。無期限の制御待ちとサービスポート番号も、既存の待機マスクと 1 件あたり 1 バイトのタグで表す。個数、番号、マスクと使用中の登録を検査する。省略したバイト分の料金を維持した。非ブロック照会で何も起床しないことを既に確認した場合、タイムスタンプ、UTC、媒体、パッケージに限って既存の結果を継続使用できる。単独の実行または同期的なインストール要求で相手がすべて停止中であることを、仲介側が応答時にも検査する。通知、媒体エラー、活動中のタイマーや非同期 I/O、期限付き待機、実行可能なスレッドの変更があれば再照会する。`tests/mailbox.c` でマスク、課金、現行の待機に対する通知と無効化を確認。512 命令の交替と CPU 上限は維持。

### 小さいストリームの連続読み取り

[MS-CFB の Mini FAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/c5d235f7-b73c-4ec5-bf8d-5c08306cd023)（v3、v4、2026-12-29 確認）。ミニセクターの各 64 バイトについて、Mini FAT の次の番号と重複を検査し、同じ 512 または 4096 バイトのセクターで隣り合う範囲だけをまとめる。逆方向の移動や境界で要求を分割し、論理上の元の呼び出し回数とバイト予算を課す。空きや他ストリームのデータは含めない。`tests/range.h` に端数を含む連続・分断・逆行、循環、範囲外、早期終端、長過ぎる列、途中の読み取り失敗、各予算の不足を追加。

### メニューの確保先

ゲストのウィンドウが作成するメニュー 16 件は実行ワーカー専用。`WorkerMemory` の一部としてクローン後に確保する。BSS から配列 115584 バイトを除き、仲介プロセス、保存・検証用の補助プロセス、静的なイメージ検査でこの領域を占有しない。メニューの上限、所有権、破棄処理、ページ保護、32 MiB のアドレス空間制限は維持した。

### MSI の文字列参照をまとめて読む

[Windows Installer のコードページと文字列プール](https://learn.microsoft.com/en-us/windows/win32/msi/code-page-handling-windows-installer-)と[データベースのテーブル](https://learn.microsoft.com/en-us/windows/win32/msi/database-tables)（Win32、2026-12-29 確認）。これらは文字列を共有する論理モデルの資料。物理配置の全般については既存の自作 MSI の範囲で検査した。

外部媒体の列を調べ、既存の 16 KiB のバッファに入る参照番号の集合を作る。割当を検査済みの通常ストリームでは、必要な文字列が隣接するときだけ転送を結合し、セクターの境界で区切る。元の順に復号し、同じ文字列の重複、コードページ、NULL、バンクの上限を確認。不要な文字列は先読みしない。転送を省略した位置にも 1 回分を課すため、元のメタデータ読み取りの回数とバイト数の上限を維持する。`tests/range.h` と `tests/compound.c` で 512 と 4096 バイトの両方、参照の逆転、欠番、セクター境界、バッファ切り替え、通信失敗、残量の境界を確認。

### 待機要求の期限と起床状態

`WaitBatch` の符号化後に残るデータが 8 バイトの場合、唯一の絶対期限を固定ヘッダー内で送る。実行可能マスク 8 ビットと 2 個のフラグを 1 ワードに収め、空いた 2 ワードに期限の全ビットを格納する。復元前に予約ビットを拒否し、復元後はタグ、期限、所有状態を引き続き検査する。待機の長さと課金は同じ。起床マスクが 0 の返信は、各スレッドの結果がすべて 0 と確定しているので、ヘッダーの通知とエラーを保持して結果欄を受信側で 0 に戻す。その他の待機データは送信時にヘッダーと同じ書き込みにまとめる。パイプの部分転送は `exact` で引き続き扱う。`tests/mailbox.c` は期限 0 と 64 ビット上限付近、8 個の起床位置、続く別要求、不正な長さとフラグを同じパイプで検証する。

### MSZIP フォルダーの展開単位

MS-CAB 1.3 と [MS-MCI](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-mci/3048c471-f739-4d30-bcb3-a962cfe84a69)、[RFC 1951](https://www.rfc-editor.org/rfc/rfc1951.html)（2026-12-29 確認）。`cab_packet` で各 CFDATA の入力長、出力長、チェックサム、フォルダー内の残量を検査する。通常の 1 ブロックごとの展開と、最大 8 ブロックずつの展開で同じ前処理を通す。辞書はフォルダー単位。グループの先頭が直前のグループの末尾を参照できる。1 度でも失敗した辞書は再利用しない。`tests/mszip.c` が 9 ブロックを 2 組に分けて通常経路と照合し、途中の障害、余剰、切り詰め、最後のチェックサム、累積上限、辞書なしの参照を検査する。非圧縮 CAB と別ツールの LZX は従来経路を維持する。

### 大きなサービス導入時の MSZIP 展開プロセス

2026-12-29。実製品では保存準備だけでインストーラーが CPU 上限近くまで進む場合があった。大きなサービスを独立に照合する導入時には、仲介が私有媒体を開く前に、1 インストールにつき展開専用の子を 1 個だけ生成する。インストーラーと 2 本の専用パイプだけで通信する。全 PE のスナップショットと引数を除去し、標準入出力とゲスト用の全パイプを閉じる。ファイル、ネットワーク、プロセス生成の権限は与えない。親の死亡時は停止。インストーラーの作成直後、仲介は専用パイプの両端と 2 つの匿名共有領域を解放する。後で作るサービス、検査、書き込み担当に継承させない。

圧縮データは最大 8 × 32780 バイト。展開側は読み取り専用で受け、パイプで受信した各長さ、ブロック数、総入力 72 MiB、総出力 256 MiB を検査してから 1 ブロックずつ私有領域へコピーする。出力 8 × 32768 バイトはインストーラー側が読み取り専用。エラー時には完了通知を成功として扱わず、その辞書は破棄する。承認や永続化の権限は持たず、仲介は従来のスナップショット、CRC、サービスとプログラムの照合を続ける。子の状態の回収はインストーラーが終了してから行う。実行役ごとの CPU 1 秒、アドレス空間 32 MiB とセッション 30 秒は維持。プロセスが 1 個増えるので、全役の合計 CPU と RSS も別に評価する必要がある。共有マッピングの RSS は重複し得る。

根拠は Linux man-pages オンライン版の [pipe(2)](https://man7.org/linux/man-pages/man2/pipe.2.html)、[mprotect(2)](https://man7.org/linux/man-pages/man2/mprotect.2.html)、[seccomp(2)](https://man7.org/linux/man-pages/man2/seccomp.2.html)、[wait(2)](https://man7.org/linux/man-pages/man2/wait.2.html)（同日確認）。

### Windows 11 の Universal CRT と 2 種類の CRT

2026-12-30 UTC。[Windows 11 リリース情報](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) で一般提供の 26H2、26300.10253、KB5143899 を再確認。照合対象はこの日本語環境とする。英語版の補助比較を別に残す。

[CRT の構成](https://learn.microsoft.com/en-us/cpp/c-runtime-library/crt-library-features?view=msvc-170) と [API セットの解決](https://learn.microsoft.com/en-us/windows/win32/apiindex/api-set-loader-operation) に基づき、`ucrtbase.dll` を独自のゲスト用 PE の 1 枚にする。静的インポートと動的な名前解決に同じ[版付き対応表](../src/contract.h)を使う。未登録の版、未実装の関数は解決しない。比較アプリは対応表の確認に必要な関数名だけを照会し、ポインター値を出力しない。

- [ヒープ](../src/universal.h) は既存のプロセス内割当器を使う。割当元の識別と各スレッドのエラー領域を旧 CRT と分離する。失敗時に元の領域を保持し、積の上限を乗算前に検査する。[realloc](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/realloc?view=msvc-170)、[_recalloc](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/recalloc?view=msvc-170)、[_msize](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/msize?view=msvc-170)、[_get_errno](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/get-errno?view=msvc-170) の MSVC 17.0 向け資料を参照。
- [文字列](../src/crtstrings.h) は 1 バイトまたは UTF-16 の符号単位でゲストメモリを読む。[長さ](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strlen-wcslen-mbslen-mbslen-l-mbstrlen-mbstrlen-l?view=msvc-170) や [文字検索](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strchr-wcschr-mbschr-mbschr-l?view=msvc-170) は終端の先を読まない。[部分文字列](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strstr-wcsstr-mbsstr-mbsstr-l?view=msvc-170) は接頭辞表を使い、同じ文字が繰り返されても走査量を線形に保つ。現状の上限は走査 16 MiB、パターン 65,535 符号単位。上限超過は診断停止する。比較は正負と一致を検査する。
- 現在の範囲は有効なポインターを使う呼び出しが中心。引数違反時のすべてのイベント、ロケール別処理、全エクスポート、Visual C++ の起動処理一式の互換性は未確認。

### ゲストの C ランタイム起動時の引数と環境

2026-12-30。Microsoft Learn の MSVC 17.0 向け [C のコマンド行の解析規則](https://learn.microsoft.com/en-us/cpp/c-language/parsing-c-command-line-arguments?view=msvc-170)、[argc と argv](https://learn.microsoft.com/en-us/cpp/c-runtime-library/argc-argv-wargv?view=msvc-170) を参照。Shell32 の CommandLineToArgvW は独立に扱う。C の argv[0] では実行ファイル名内の引用を解釈し、後続の引数では引用符直前のバックスラッシュの偶奇、引用中の連続する引用符、空引数を区別する。日本語環境を想定して UTF-16 で分割し、狭い文字列の要求だけ CP932 に変換する。ゲストのコマンド行は現在 512 符号単位。ワイルドカード展開が必要な指定はエラーにする。

[環境変数](https://learn.microsoft.com/en-us/cpp/c-runtime-library/environ-wenviron?view=msvc-170)、[getenv_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/getenv-s-wgetenv-s?view=msvc-170)、[_dupenv_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/dupenv-s-wdupenv-s?view=msvc-170)、[_putenv_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/putenv-s-wputenv-s?view=msvc-170) に基づく。初期化時点のゲスト環境ブロックを保持し、窓口ごとの現在値を別に管理する。Win32 側からの変更は初期化済み CRT の控えに反映しない。CRT 側からの更新では必要な両方の文字列配列と Win32 の新しい環境を準備できた時点で一括して切り替える。固定領域の上限は 2 KiB。返す配列はすべてゲスト側のメモリにあり、書き換え可能なゲストのポインターを解放元の判定に使わない。Linux の環境変数を列挙・転送しない。

#### UCRT の標準入出力

2026-12-30。[標準ストリーム](../src/ucrtio.h) のアドレスはゲスト専用領域に割り当て、対応するハンドル、先読み、再帰ロック、EOF、エラー、テキストモードは各プロセスの内部に保持する。旧 CRT の FILE と混ぜない。既存のブローカーを通じて標準パイプと仮想ディスクにアクセスする。標準入力の 512 バイトの先読みは生のバイト列で保持する。改行の途中で読み取りが区切られた場合は次のバイトを調べ、単独の CR を保存する。バイナリモードでは変換を行わない。出力は同期的に送り、LF を CRLF に変換しても返す長さは変換前の単位で数える。

根拠は Microsoft Learn の MSVC 17.0 版の [内部エントリ一覧](https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions?view=msvc-170)、[_read](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/read?view=msvc-170)、[_write](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/write?view=msvc-170)、[_setmode](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/setmode?view=msvc-170)、[fread](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fread?view=msvc-170)、[fgets](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fgets-fgetws?view=msvc-170)、[vfprintf](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/vfprintf-vfprintf-l-vfwprintf-vfwprintf-l?view=msvc-170) と [vsnprintf](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/vsnprintf-vsnprintf-vsnprintf-l-vsnwprintf-vsnwprintf-l?view=msvc-170)。

内部関数の引数とフラグは自作 PE で検証する仮説。書式は両 ISA の Windows 可変長引数から整数、文字、文字列などを処理する。ゲストの書式をホストに渡さない。浮動小数点、明示ロケール、%n、未対応オプションは診断して停止する。完全なバッファリング方針、複数文字の押し戻し、Unicode モード、名前付きパイプの再開処理、ブロック時の同一プロセス内スレッドの進行は未検証。

#### UCRT からの仮想ファイル操作

2026-12-30。[ファイル仲介](../src/ucrtfile.h) は Windows のモードと共有指定を解釈し、通常の Win32 と同じセッション内のボリュームを開く。Linux のファイル名や記述子は受け取らない。通常のドライブ内だけを解決し、デバイス経路と UNC は対象外。x64、ARM64 とも long は 32 ビット、fpos_t と _lseeki64 のオフセットは 64 ビット。共有規則は既存ハンドルの要求と新しい要求の両方向を検査し、失敗時に切り詰めない。追記時は WriteAtDisk を使い、仲介要求単位で末尾を決定する。読み取り後の ftell と相対 fseek は先読みの未消費バイトを除き、位置の変更が成功してから EOF と先読みを破棄する。

対象は MSVC 17.0 の [fopen と _wfopen](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fopen-wfopen?view=msvc-170)、[fopen_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fopen-s-wfopen-s?view=msvc-170)、[_open](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/open-wopen?view=msvc-170)、[_sopen](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/sopen-wsopen?view=msvc-170)、[fseek](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fseek-fseeki64?view=msvc-170)、[ftell](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/ftell-ftelli64?view=msvc-170)、[_commit](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/commit?view=msvc-170) などの部分集合。先頭 3 枠を含む 32 記述子、1 バイトの押し戻し、512 バイトの先読みに制限した。Unicode ストリーム、追記モード a+ での末尾の CTRL+Z の特例、CRT 記述子の子プロセス継承、他スレッドが使用中の fclose、全エラー値の一致は未対応。複数の仲介要求にまたがる追記の不可分性は保証しない。

### DLL ごとの関数入口と共通の実装番号

2026-12-30。従来、各 DLL の位置は全 DLL 共通のサービス番号で決まり、1,435 番号の時点で残りが 101 件だった。この制約を解消するため、[DLL ごとの表](../src/sysimage.h) にその DLL が公開する番号だけを宣言順に並べる。16 バイトの入口を 1 DLL あたり最大 1,536 個置ける。公開名とアドレス表は別に 64 KiB のイメージ内に収める。DLL を最初に使う時に必要分だけ初期化し、番号から入口への逆引きは二分探索。ゲストがヘッダーや関数のコードを読まない場合はイメージの生成を省く。ネイティブなホストコードはマップしない。

[PE/COFF のエクスポート表](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-edata-section-image-only) と [GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) に従い、公開名の辞書順、序数表の添字、欠番の 0、呼び出す関数のアドレスを独立に扱う。番号の配置は選んだ DLL だけを実測済み。日本語版での全序数の一致は未検証。資料は Microsoft Learn Win32 オンライン版を同日参照。

[間接呼び出し制御](https://learn.microsoft.com/en-us/windows/win32/secbp/control-flow-guard) と命令実行で同じ検証を使う。ロード済みの DLL に属し、入口の先頭に一致し、その DLL に対して解決済みの場合だけ許可する。共有関数を別の DLL から解放しても、他の DLL の有効な入口は残る。各サービスと各 PE の依存先を示すビット列を 64 ビットに広げ、上限をビルド時に検査する。ドライバーの直接のサービス番号とゲストの構造体の幅は変更していない。

[32 ビットと 64 ビットの _filelength](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/filelength-filelengthi64?view=msvc-170)、[_tell](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/tell-telli64?view=msvc-170)、[_lseek](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/lseek-lseeki64?view=msvc-170) は Win64 でも返却幅が異なる。位置を変更する前にブローカーで 32 ビット符号付き結果の上限を確認する。Win32 SetFilePointer、SetFilePointerEx の規則とは分けた。補助参照環境との比較で個別のエラー値を確定する。

[参照側の計測](../tests/reference-memory.ps1) は Windows 上だけで実施する。Microsoft Learn Win32 オンライン版の [GetProcessMemoryInfo](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessmemoryinfo) と [PROCESS_MEMORY_COUNTERS](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters) を参照し、子のハンドルを解放する前に PeakWorkingSetSize をバイト単位で取得する。取得不能時は警告と空欄を残す。

### 共通ファイルダイアログ（2026-12-30）

Microsoft Learn の Win32 デスクトップ API オンライン版を参照した。[OPENFILENAMEW](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/ns-commdlg-openfilenamew) と [OPENFILENAMEA](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/ns-commdlg-openfilenamea) はどちらの ISA でも Win64 のオフセットで復号する。従来の 136 バイトと 152 バイトを受け付ける。ファイル名、拡張子の位置、必要容量の単位は W が UTF-16、A が既存の CP932 変換後のバイト。`full_path` の戻り値は終端を含まない UTF-16 の単位数。ファイル名の先頭を引く前に範囲を検査する。

[開く・名前を付けて保存](https://learn.microsoft.com/en-us/windows/win32/dlgbox/open-and-save-as-dialog-boxes) のうち単一選択を実装した。既存の USER32 の編集欄、リスト、コンボボックス、ボタンを使い、同じスレッドでメッセージを処理する。セッションの仲介プロセスがディレクトリを列挙する。選択された名前のディスクへの書き込みはアプリが行う。フィルターは最大 8 組。拡張子の補完、上書き再確認、OFN_NOCHANGEDIR、ファイルの存在と読み取り専用属性を扱う。キャンセル、構造体サイズの不一致、結果領域の不足を [CommDlgExtendedError](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-commdlgextendederror) で区別する。[GetFileTitleW](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/nf-commdlg-getfiletitlew) の表示名は現状では拡張子を残す。シェル設定による表示差は参照機で比較する。

独立したプロセスが同時に前面化を求めた場合、入力権を得られない窓を入力先の背後に置く。変更前には奥の保存ダイアログに Enter が届いていた。`tests/mailbox.c` は前面化の拒否、物理入力による切り替えと子プロセスへの許可を分けて検査する。

現在は所有者のないダイアログ 1 個、仮想ルート相対で最大 63 UTF-16 単位、独自の日本語 UI に限定。既存の親ウィンドウ、フック、テンプレート、多重選択にはエラーを返す。候補の自動更新、シェルの履歴、リンク解決、保存先への試し書き、IFileDialog と Windows 11 実機での表示・操作順の比較は残る。権限と共有違反は最終的にアプリのファイルオープンでも検査する。

### C ランタイムの終了とワーカー（2026-12-30）

Microsoft Learn の [終了関数の表](https://learn.microsoft.com/en-us/cpp/c-runtime-library/execute-onexit-table-initialize-onexit-table-register-onexit-function?view=msvc-170)、[exit と _exit](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/exit-exit-exit?view=msvc-170)、[_cexit と _c_exit](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/cexit-c-exit?view=msvc-170)、[_onexit](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/onexit-onexit-m?view=msvc-170) の MSVC 17 系と [Win32 の _crt_atexit](https://learn.microsoft.com/en-us/windows/win32/memory/crtatexit) に基づく。Win64 の 24 バイトの表は不透明な値として扱い、ゲスト側に識別子、世代と件数を保持する。登録先やホストのアドレスの復元にゲストの表を使わない。明示的に確保した表は同時に 32 個、全体で 1024 件まで。取り出した項目を登録表から外し、実行時点で命令ページの属性を再検査する。別の表の入れ子を許し、同じ表の再帰と内容の不整合を区別する。

UCRT の通常終了、quick_exit、MSVCRT の通常終了は別々の登録先を持つ。プログラム終了と呼出元への復帰を分けた。通常終了時には標準ハンドルをプロセスに残し、UCRT で開いた FILE の共有権を返す。[_commode](https://learn.microsoft.com/en-us/cpp/c-runtime-library/p-commode?view=msvc-170) と [fopen](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/fopen-wfopen?view=msvc-170) の c・n はオープン時に反映し、書き込みの確定を選んだファイルには fflush で仲介プロセスの FlushDisk を送る。[_set_new_handler](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/set-new-handler?view=msvc-170) と [_set_new_mode](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/set-new-mode?view=msvc-170) による再試行時はゲストから戻った後に再度割当先を調べる。[purecall のハンドラー](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/get-purecall-handler-set-purecall-handler?view=msvc-170) は設定と取得のみ。

[_beginthread と _beginthreadex](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/beginthread-beginthreadex?view=msvc-170) は Win64 でもスタック指定を 32 ビットで読み、既存の CreateThread と同じスケジューラーで動かす。[_endthread と _endthreadex](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/endthread-endthreadex?view=msvc-170) に合わせ、前者が管理する元のハンドルだけを解放する。スレッド ID と終了状態は複製から引き続き読める。

同じ終了表への再帰、終了とロック競合の並行処理、C++ のスレッド局所デストラクター、DLL のアンロードを伴う実行順、実際の純粋仮想関数の呼出しは未対応。ホストのスレッドをゲストへ直接渡す経路は設けない。

### 所有者を持つモーダルダイアログ（2026-12-30）

対象は Windows 11 日本語版の Win64。Microsoft Learn の Win32 オンライン版を同日に確認した。[モーダルループ](https://learn.microsoft.com/en-us/windows/win32/dlgbox/about-dialog-boxes)、[MessageBoxW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-messageboxw)、[DialogBoxParamW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dialogboxparamw)、[EndDialog](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enddialog) を基に、同じ UI スレッドの WndProc からゲストのメッセージ処理へ再入する。所有者を [EnableWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enablewindow) で無効化し、閉じた後で元の有効状態と入力先を復元する。コールバックが窓を破棄し得るので、退避前に再検査する。[GetParent](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getparent)、[GetWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindow)、[GetLastActivePopup](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getlastactivepopup) の所有者と子の区別を記録する。

メモリの上限を維持するため、仲介側で公開済みの所有者の画面を保持し、作業用の画面領域を二分してダイアログを合成する。非表示の試験では一つの領域を二分する。退避時に子の描画領域と更新範囲を予約する。表示、復帰、寸法変更の要求は送信元のパイプに所属するスロット内で検証する。所有者の手前でクリックを遮り、背後の別プロセスにも届かないようにする。

[WNDCLASSW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-wndclassw) と [FillRect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-fillrect) で使える色番号＋1 を解釈し、[WM_ERASEBKGND](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-erasebkgnd) でクリップ内に描く。[GetSysColor](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsyscolor) と [GetSysColorBrush](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsyscolorbrush) は同じ独自の明色パレットを参照する。EDIT は WS_BORDER の枠を内側に描く。テーマの切替、色の完全一致、非クライアント寸法、任意のクラスブラシは未検証または未対応。

範囲はワークスペースと非表示の単一 UI スレッドで、所有者一つとダイアログ一つ。固定タイル、二重のモーダル、別スレッド、使用中の描画コンテキスト、退避領域を超える寸法は拒否する。所有者への既存の投稿とタイマーは復帰まで保留する。所有者への任意の同期通知や複数の独立したトップレベル窓、他プロセスからの所有者操作、非同期の再入順序は残る。

### 共有メモのウィンドウ（2026-12-30）

Windows 11 の Win64、Microsoft Learn オンライン版。同一デスクトップで両 ISA の [自作アプリ](../tests/ownerfile/client.c) を起動する。引数は左右の配置だけを選ぶ。[標準 EDIT](https://learn.microsoft.com/en-us/windows/win32/controls/about-edit-controls) で確定した日本語を、ゲストが BOM 付き UTF-16LE で書く。[CreateFileW](https://learn.microsoft.com/ja-jp/windows/win32/api/fileapi/nf-fileapi-createfilew) の CREATE_NEW で一時ファイルを作り、書き込み、[FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)、クローズのすべてが成功した後に [MoveFileExW](https://learn.microsoft.com/ja-jp/windows/win32/api/winbase/nf-winbase-movefileexw) で置換する。既存の一時ファイルは上書きしない。一行 256 UTF-16 符号単位までで、競合編集の統合や電源断時の復旧は未対応。

ボタンの通知は DispatchMessage 内で発生する。外側の描画をまとめたまま別の入力を待つと、ダイアログが見えず操作できない。そこで所有者の表示を確定し、モーダルループに専用の描画深度を持たせ、終了後に元に戻す。テストは画面が現れてから次の入力を渡す。左と右の起動順による差は、表示された両窓を確認しビューアーの「次へ」で一度切り替えてから左の入力欄を選ぶことで抑えた。

### CRT の整数変換と引数エラー（2026-12-30）

Win64 の long は 32 ビット、long long は 64 ビット、wchar_t は 16 ビット。ゲストの符号なし整数上で限界値の商と余りを求め、乗算の前にあふれを判定する。あふれた後も有効な数字列の末尾を探して endptr にゲストアドレスを書く。基数 0 の判定と 16 進接頭辞、符号なしへの負数、最小負数の出力を分けた。書き出しは 2〜36 進。符号付き負数の 10 進以外は対象ビット幅で表す。非 ASCII はワイド入力の全角数字を試験し、任意ロケールと他の数字体系は未検証。

UCRT と旧 CRT の関数名が同じでも、errno の保存先と公開する関数を DLL ごとに分ける。今回の UCRT 変換で引数エラーが起きると、スレッド、プロセスの順で登録先を選び、リリース版の 5 引数でゲストへ制御を返す。未登録なら診断停止する。既定の Windows エラー報告処理や、他の全 API への適用は未実装。追加の 6 API セットは [照合したロード先](../tests/ucrtdll/observed.txt) を使用。名前解決から先の未実装関数は従来通り診断する。

参照した Microsoft Learn の MSVC 17.0 版

* [strtol と wcstol](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtol-wcstol-strtol-l-wcstol-l?view=msvc-170)、[strtoll](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtoll-strtoll-l-wcstoll-wcstoll-l?view=msvc-170)、[strtoull](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtoull-strtoull-l-wcstoull-wcstoull-l?view=msvc-170)、[_strtoi64](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtoi64-wcstoi64-strtoi64-l-wcstoi64-l?view=msvc-170)、[_strtoui64](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtoui64-wcstoui64-strtoui64-l-wcstoui64-l?view=msvc-170)
* [atoi](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/atoi-atoi-l-wtoi-wtoi-l?view=msvc-170)、[atol](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/atol-atol-l-wtol-wtol-l?view=msvc-170)、[atoll](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/atoll-atoll-l-wtoll-wtoll-l?view=msvc-170)、[_atoi64](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/atoi64-atoi64-l-wtoi64-wtoi64-l?view=msvc-170)
* [_itoa](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/itoa-itow?view=msvc-170)、[_itoa_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/itoa-s-itow-s?view=msvc-170)、[引数エラー処理](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/invalid-parameter-functions?view=msvc-170) の [登録](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/set-invalid-parameter-handler-set-thread-local-invalid-parameter-handler?view=msvc-170) と [取得](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/get-invalid-parameter-handler-get-thread-local-invalid-parameter-handler?view=msvc-170)

### モーダルウィンドウの表示とフォーカス（2026-12-30）

[EndDialog](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enddialog) と [WM_INITDIALOG](https://learn.microsoft.com/en-us/windows/win32/dlgbox/wm-initdialog) に従い、初期化中に閉じられる窓と実際にアクティブになる窓を区別する。対象は Windows 11 Win64、参照は Microsoft Learn の Win32 オンライン版。所有者を [無効化](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enablewindow) した時点ではアプリ独自クラスの論理的な入力先を保持する。実際にアクティブにするときだけ非アクティブ化の通知とフォーカス移動を行う。仲介側の退避した描画面は更新せず、変更した子の再描画を復帰時に予約する。閉じた後の入力先は [WM_ACTIVATE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-activate) の既定処理とゲストの WM_SETFOCUS 処理で選ぶ。元の子に強制的に戻すのは退避できなかった場合に限る。

[GetWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindow) の GW_ENABLEDPOPUP は、対象がなければ呼出時と同じ HWND を返すとの記載がある。一方、[比較した所有者](../tests/ownfocus/observed.txt) では NULL かつ LastError を維持した。そこで現時点の最上位窓はその実測に合わせ、表示中で有効な子ダイアログだけを返す。[GetLastActivePopup](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getlastactivepopup) は別に判定する。Windows 11 日本語版の指定ビルドでの再確認が必要。IME の未確定入力がある場合、定義済みクラスの所有者、退避中のウィンドウへの任意操作、多重のモーダルループと別スレッド間での所有はこの遅延処理の対象外。

### CRT のサイズ指定と継続位置（2026-12-30）

対象は Windows 11 26H2 日本語版の Win64。Microsoft Learn MSVC 17.0 版を同日に参照した。サイズ付きの [メモリコピー](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memcpy-s-wmemcpy-s?view=msvc-170) と [移動](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memmove-s-wmemmove-s?view=msvc-170) でエラー時の宛先消去を区別する。移動は重なりを考慮し、共有ビューは従来の分割転送を通す。1 回 16 MiB まで。バッファはゲストの権限で検証する。

[コピー](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strcpy-s-wcscpy-s-mbscpy-s?view=msvc-170)、[連結](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strcat-s-wcscat-s-mbscat-s?view=msvc-170)、[文字数付きコピー](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strncpy-s-strncpy-s-l-wcsncpy-s-wcsncpy-s-l-mbsncpy-s-mbsncpy-s-l?view=msvc-170) と [連結](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strncat-s-strncat-s-l-wcsncat-s-wcsncat-s-l-mbsncat-s-mbsncat-s-l?view=msvc-170) は終端込みの容量と入力の上限を分けて走査する。`_TRUNCATE` のときは切り詰めを許し、終端を置いて STRUNCATE を返す。ワイド版の単位は 16 ビット。旧 CRT の引数エラー処理は診断停止する範囲が残る。

[大文字小文字を区別しない比較](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/stricmp-wcsicmp-mbsicmp-stricmp-l-wcsicmp-l-mbsicmp-l?view=msvc-170)、[上限付き比較](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strnicmp-wcsnicmp-mbsnicmp-strnicmp-l-wcsnicmp-l-mbsnicmp-l?view=msvc-170) と [バイト比較](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memicmp-memicmp-l?view=msvc-170) は初期の C ロケールに限る。[_memccpy](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/memccpy?view=msvc-170) は指定バイトを含めてコピーする。[strtok と wcstok](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtok-strtok-l-wcstok-wcstok-l-mbstok-mbstok-l?view=msvc-170) の継続位置は関数・DLL・スレッドごとに分離。[strtok_s と wcstok_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtok-s-strtok-s-l-wcstok-s-wcstok-s-l-mbstok-s-mbstok-s-l?view=msvc-170) は指定されたゲストのポインター領域を更新する。

Win32 オンライン版の [WM_ERASEBKGND](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-erasebkgnd) と [GetClipBox](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getclipbox) を参照。背景消去は渡された描画先のクリップ範囲を用い、画面上は引き続き仲介側でも領域を検査する。[GetSysColor](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsyscolor) が 0 を返す場合もブラシの有無は別に判定する。

### CRT の比較関数、ヒープと終了時の通知（2026-12-30）

対象は Windows 11 26H2 日本語版。Microsoft Learn MSVC 17.0 版の [qsort](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/qsort?view=msvc-170)、[qsort_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/qsort-s?view=msvc-170)、[bsearch](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/bsearch?view=msvc-170)、[bsearch_s](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/bsearch-s?view=msvc-170) を参照。比較関数に実際のゲスト要素のアドレスを渡し、_s は先頭にコンテキストを渡す。コールバックごとに実行権限を確認し、その後の交換は各 256 バイト以内で再びゲストのメモリ検査を通す。先頭・中央・末尾の中央値を使うクイックソートと小区間の選択ソートを実装し、分割が深くなればヒープソートに移る。最大 131,072 件かつ 16 MiB。異なる比較順や同値要素の並びが外部から見える可能性があるため、順序の試験を分けた。

[_expand](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/expand?view=msvc-170) は同じ仮想アドレスでのみサイズを変更する。[_msize](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/msize?view=msvc-170) と [文字列複製](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strdup-wcsdup-mbsdup?view=msvc-170) は新旧 CRT の割当種別を分離した。[_get_doserrno](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/get-doserrno?view=msvc-170) と [_set_doserrno](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/set-doserrno?view=msvc-170) もスレッドと DLL ごとに異なる領域を使う。

[_set_app_type](https://learn.microsoft.com/ja-jp/cpp/c-runtime-library/set-app-type?view=msvc-170) の値を取得可能な状態として保持する。[CRT 内部関数一覧](https://learn.microsoft.com/en-us/cpp/c-runtime-library/internal-crt-globals-and-functions?view=msvc-170) と [終了関数](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/cexit-c-exit?view=msvc-170) を参照。実行ファイルの登録した終了時 TLS コールバックは PE の TLS ディレクトリと別に管理する。内部関数の一覧だけでは通知引数と再実行の順序が確定しないため [自作試験](../tests/ucrtdtor/client.c) で調べる。重複登録と再帰的な終了処理は診断停止。

[wcstok の形式](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strtok-strtok-l-wcstok-wcstok-l-mbstok-mbstok-l?view=msvc-170) は DLL ごとの実測で区別した。UCRT の wcstok は第 3 引数のポインターを更新し、旧 CRT はスレッド内の保存領域を使う。[ワイド文字の空白](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/isspace-iswspace-isspace-l-iswspace-l?view=msvc-170) と [数字](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/isdigit-iswdigit-isdigit-l-iswdigit-l?view=msvc-170) の範囲は関数によって異なり得る。wcstoul が消費した符号単位数と数値を直接検査し、他の関数の分類には流用しない。

### 複数行 EDIT の行と文字位置（2026-12-30）

対象は Windows 11 26H2 日本語版。Microsoft Learn Win32 の [EDIT](https://learn.microsoft.com/en-us/windows/win32/controls/about-edit-controls)、[スタイル](https://learn.microsoft.com/en-us/windows/win32/controls/edit-control-styles)、[テキスト操作](https://learn.microsoft.com/en-us/windows/win32/controls/edit-controls-text-operations) を参照した。UTF-16 の本文と取り消し履歴は単一行と共用する。明示改行と表示幅による折り返しを区別し、表示だけの改行が取得文字列に混入しないようにした。行ごとの先頭と末尾は 16 ビットのオフセットで表す。最大 32,767 符号単位の本文で、末尾が改行のときも含め 32,768 行を扱える。ワーカー内で最後に参照した欄の行表だけを保持し、文字の変更、幅の変更、別の欄で作り直す。同期コールバック後は再取得する。

[行数](https://learn.microsoft.com/en-us/windows/win32/controls/em-getlinecount)、[開始位置](https://learn.microsoft.com/en-us/windows/win32/controls/em-lineindex)、[文字から行への変換](https://learn.microsoft.com/en-us/windows/win32/controls/em-linefromchar)、[行の長さ](https://learn.microsoft.com/en-us/windows/win32/controls/em-linelength)、[行の取得](https://learn.microsoft.com/en-us/windows/win32/controls/em-getline) を同じ行表から求める。先頭位置の逆引きは二分探索する。上下移動は直前のキャレットの X 座標を使う。短い行の末尾で止まった場合、次の移動はその末尾の位置から行う。表示範囲は [EM_GETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-getrect)、[EM_SETRECTNP](https://learn.microsoft.com/en-us/windows/win32/controls/em-setrectnp)、[EM_GETFIRSTVISIBLELINE](https://learn.microsoft.com/en-us/windows/win32/controls/em-getfirstvisibleline)、[EM_LINESCROLL](https://learn.microsoft.com/en-us/windows/win32/controls/em-linescroll)、[EM_SCROLLCARET](https://learn.microsoft.com/en-us/windows/win32/controls/em-scrollcaret) と [EM_CHARFROMPOS](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos) で調べる。

[EN_CHANGE](https://learn.microsoft.com/en-us/windows/win32/controls/en-change) の例外を複数行の WM_SETTEXT に限定。自動縦スクロールを許さない欄では挿入後の改行と折り返しを先に数え、収まらないときは [EN_MAXTEXT](https://learn.microsoft.com/en-us/windows/win32/controls/en-maxtext) で通知する。表示は IB16 の高さで計算し、タブ間隔の既定値は 64 仮想画素。日本語の禁則処理、フォント別の幅、折り返し位置でのキャレットの前後の区別、外部のローカルメモリハンドル、スクロールバーの操作は残る。

### 同じデスクトップ上での複数行文書（2026-12-30）

Windows 11 26H2 日本語版を対象とする。編集プロセスを 2 個起動し、別の ISA の相手をアプリが意識せずに同じ文書を開けるようにした。単一行の [共有メモ](../tests/ownerfile/client.c) と複数行の [共有日記](../tests/journal/client.c) で文書操作の実装を共通化した。テキストと確認ダイアログの状態はゲストごとに独立する。同じセッション内の媒介されたファイル操作だけで保存内容を渡す。UTF-16LE の BOM とサイズを確認し、埋め込まれた NUL を拒否する。一時ファイルは窓ごとに独立した名前で新規作成し、フラッシュし、閉じてから置き換える。同時に同じ文書を編集したときの変更競合の検出は未対応。

最初の描画は 2 通りの前面順を許す。どちらも 2 つの窓がそろってからポインター操作またはタスク切替で前面を確定し、右欄のフォーカスが外れて左欄が入力可能になるまで待つ。RDP 切断中にはゲストと編集中の本文が残る。管理者が起動コマンドを終了したときはこの 2 プロセスに対して復元・Esc と切替・復元・Esc を送る。保存しない選択は代行しない。未保存の確認画面やモーダルウィンドウが残ると制限時間内に終了できず未保存の編集を失いうる。終了前に保存と確認を済ませる。

### NT ディレクトリ検索の失敗時の観測（2026-12-30）

[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block) によると、同期的に STATUS_PENDING 以外が返る場合は関数の戻り値を参照する。[NtQueryDirectoryFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntquerydirectoryfile) は成功してデータを返す場合のバイト数を指定する。失敗時に観測した各出力も比較対象に残す。同一 PE の同一要求で 2 種類の全記録を得たため、補助 Server 2025 x64 en-US 26100.34034 の NTFS 上に限って 2 組を区別して照合する。非同期の完了状態、別の API、対象の日本語版にこの観測を転用しない。

### 置換途中の通知と書式の取得（2026-12-30）

Windows 11 26H2 日本語版を対象とする。Microsoft Learn Win32 の [EN_UPDATE](https://learn.microsoft.com/en-us/windows/win32/controls/en-update)、[EN_CHANGE](https://learn.microsoft.com/en-us/windows/win32/controls/en-change) と [EM_SETSEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-setsel) を参照。補助 Windows での [通知中の読取](../tests/editwatch/client.c) では、選択範囲の置換は削除と挿入でそれぞれ通知が来る。高さを超えた挿入は、挿入前の本文が通知中に読み取れ、EN_MAXTEXT の後で元の範囲の文字が再び通知された。取り消しは 1 回にまとめる。

[再入試験](../tests/editcascade/client.c) で、削除通知の間に親が同じ欄で WM_SETTEXT や EM_SETSEL を呼んだ場合も、続く挿入が新しい位置で行われることを補助 x64 機で確認した。保留中の文字は本文・取り消し履歴から独立した領域に呼出し順に退避する。ワーカー内の保留分の合計で最大 32,767 符号単位。親のコールバック後にウィンドウと本文・選択を確認し、変更後の長さと上限で再検査する。ウィンドウが破棄されたときには続行しない。取り消しの中間通知に対する再入は別途検証する。

[EM_FMTLINES](https://learn.microsoft.com/en-us/windows/win32/controls/em-fmtlines) を有効にすると、WM_GETTEXT の出力にだけ折り返し位置で CR CR LF を加え、WM_GETTEXTLENGTH に反映する。内部の本文、選択、行描画はそのまま保持する。WM_GETTEXT の上限は終端文字の分も確保する。[EM_SETTABSTOPS](https://learn.microsoft.com/en-us/windows/win32/controls/em-settabstops) は既定の 32 ダイアログ単位、指定した等間隔、個別位置の 3 形式に対応。配置、描画、座標変換で同じ位置を参照する。自分のフォントの基準幅は 8 画素。個別指定の上限は 32 個、各 1〜16,383 単位で昇順に検証してコピーする。自動再描画はしない。補助 Windows で観測した上限 0 の取得値は複数行で 0xffffffff。公開資料の [EM_SETLIMITTEXT](https://learn.microsoft.com/en-us/windows/win32/controls/em-setlimittext) と違うため、対象版の確認用に [上限の試験](../tests/editrange/client.c) を分けた。

### CRT の比較順と戻り値（2026-12-30）

[比較順試験の C](../tests/ucrtpivot/order.h) では 16 要素で比較された 2 つの添字と値を直接記録し、8〜32 要素の複数の分布では順序の検査値と回数を保存する。先頭・中央・末尾を比較して整列し、両端から走査し、交換で中央値が移ったら参照位置を更新する。境界に集まった同値要素を次回の走査から外す。小さい部分配列から処理する。深さの制限は維持する。初回の観測では [_stricmp](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/stricmp-wcsicmp-mbsicmp-stricmp-l-wcsicmp-l-mbsicmp-l?view=msvc-170) の 0xfe と 0x7f の比較で補助 Windows 間の符号に差があったため、比較対象と関数を増やした。

### 書式変更とデータ照会の比較手順（2026-12-30）

[EM_SETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-setrect) を送ると表示は新しい幅で折り返す。補助機での [EM_FMTLINES](https://learn.microsoft.com/en-us/windows/win32/controls/em-fmtlines) と WM_GETTEXT の観測から、当初は書式を指定した時点の幅を保持した。後の文字位置の照合により、区切り文字を実際に保持する方式に更新した。フォントに依存する行数の固定値を避け、挿入した区切りの数、前後の本文と選択、通知を比較する。

Win32 公開仕様の [MsiGetFileVersionW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfileversionw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfileversiona) と [MsiVerifyPackageW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiverifypackagew)・[A の宣言](https://learn.microsoft.com/en-us/windows/win32/api/msi/) を参照。`msiverlang` は固定値、表示用文字列、製品版を区別できる自作 VERSIONINFO と複数の翻訳を持つ。`msiverify` は作成前、排他的に書き込み中、閉じた後、削除後を照会し、一般ファイルと 2 表だけの自作データベースを比較する。インストール、構成、修復は実行しない。

### 比較するバイトの符号と個数（2026-12-30）

[自作入力](../tests/ucrtfold/trace.h) の C ロケールでは、ARM64 の ucrtbase の `_stricmp` と `_strnicmp` は ASCII 小文字変換後の差が符号付き 8 ビットの順序と一致した。`_memicmp`、msvcrt の小文字化比較、x64 版は符号なしだった。ARM64 の `strncmp` は両 DLL とも最初に違う符号なしバイトの差を返した。x64 の `strncmp` と両 CPU の `strcmp`、`memcmp` は比較した範囲で -1、0、1 を返した。この観測を PE の Machine で切り替える。ホストの char 型の既定符号や処理系のライブラリに依存しない。長さや位置で差の大きさが変わるかを別の試験で記録する。

### 仮想ファイルの VERSIONINFO（2026-12-30）

[PE Format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format) の PE32、PE32+ と資源ディレクトリ、Win32 の [GetFileVersionInfoSizeW](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfosizew)、[GetFileVersionInfoExW](https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfoexw)、[VS_VERSIONINFO](https://learn.microsoft.com/en-us/windows/win32/menurc/vs-versioninfo)、[VS_FIXEDFILEINFO](https://learn.microsoft.com/en-us/windows/win32/api/verrsrc/ns-verrsrc-vs_fixedfileinfo)、[Var](https://learn.microsoft.com/en-us/windows/win32/menurc/var-str) を参照した。

承認済みイメージは従来どおり検証済みの読み取り専用資源から取得する。それ以外のファイルはワーカーが現在の仮想ボリュームで共有規則を適用して開き、位置指定で読む。リンク宣言検査とヘッダー・セクションの確認を共用する。セクションの範囲と重なりを検査し、RT_VERSION、ID 1、言語の 3 段をたどる。言語指定がなければ中立、日本語、日本語の主言語、米国英語、最初の ID の順。選択した表と値の位置を個別に検査し、メタデータに続く同じ資源領域内のデータだけを扱う。コードのマップ、DLL 初期化、インポート解決、ホストパスへのアクセスは行わない。

1 件につき既存の 4 KiB 読取り最大 12 回と 2 ページのキャッシュを使う。最大 64 KiB の出力用配列はワーカー内で逐次再利用する。名前による資源、複数ファイルの MUI 合成、別セクションに分かれた値、通常とは異なる表の配置や読取り上限を超えるものは未対応。データを読めた場合でもロード可能・実行可能とは判断しない。

### MSI の版とパッケージの検査（2026-12-30）

Windows 11 26H2 日本語版を対象とする。上記の照会 API と Microsoft Learn の [File 表](https://learn.microsoft.com/en-us/windows/win32/msi/file-table)、[Language](https://learn.microsoft.com/en-us/windows/win32/msi/language) を参照した。`MsiGetFileVersionA/W` は VS_FIXEDFILEINFO のファイル版を 4 個の十進数に変換する。翻訳表から言語 ID を集め、同じ言語の別コードページをまとめる。最初に現れた順を逆にして返す。上限は 32 言語。両出力の長さを個別に扱い、版の出力が短いときにも言語を返す。共有違反でファイルを読めないときの版情報 API のエラー 1812 と MSI の 1006 は補助 x64 機に基づく。

`MsiVerifyPackageA/W` は既存の複合ファイルと表の読取り器を使う。通常のファイルはその都度読み取り用に開き、書込みと削除の共有を許さない。使用中のビューを維持したまま、空きスロットで解析して解放する。正常に読めた最後のファイルの ID・内容の改訂番号・長さだけをプロセス内で覚え、開き直したハンドルで 3 つが一致するときに限り再読取りを省く。通常の書込みとサイズ変更のほか、切詰めや同じ長さのコピーでも改訂番号を進める。読取り専用検査モードではこの省略を行わない。承認済み媒体は既存の媒体検査を使う。成功が示す範囲は対応する表の読取りまで。署名、全表の制約、インストールの成功や実行許可は判定しない。

### 大きなサービスと作業領域の寿命（2026-12-30）

1 プロセス 32 MiB の上限で、仲介側はクローンの後に照合用ファイルの最終バイトを含む 64 KiB 境界までを保持し、展開用の余白を解放する。実行側の展開領域は維持する。ハンドル、ファイル位置、ディレクトリ監視と完了ポートの待ち行列は仲介側だけに割り当てる。ゲスト DLL がない場合はそのエクスポート表を省く。

文字変換、部分文字列検索、挿入直後の高さの仮計算と版情報読取りは、コールバックやスレッド切替を挟まない区間に限って同じ 256 KiB を再利用する。行索引は画面用の領域に移した。本文、取り消し履歴と行索引の参照が残る場合も作業領域との重なりはない。

### レコードを再利用する場合の参照と列の診断（2026-12-30）

Windows Installer 5.0 の [レコード操作](https://learn.microsoft.com/en-us/windows/win32/msi/working-with-records)、[ビューの変更](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewmodify)、[検査表](https://learn.microsoft.com/en-us/windows/win32/msi/-validation-table) と [MsiViewGetErrorA](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgeterrora)・[W](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewgeterrorw) を参照。`MsiRecordClearData` はフィールド 0 を含めて値を取り除く。トークンとフィールド数を保ち、レコードが所有するストリームのバッファと文字列の領域を再利用できるようにする。取得元の行との関係は参照結果が得られるまで既存の処理に合わせて残した。

同じビューでエラーを順番に取り出す。A は CP932 のバイト数、W は UTF-16 の符号単位数で列名の長さを報告する。列名が収まらない場合にも次のエラーに進む。列挙が終わると、空の結果を返して先頭に戻る。自作の `Metric` 表に対し、重複、数値の上下限、必須列、複数のエラーを比較する。外部参照や特殊な分類を伴う規則は未対応。

### インストール済みの機能とコンポーネント（2026-12-30）

Windows 11 26H2 日本語版を対象とする。Windows Installer 5.0 の [Feature 表](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[機能列挙](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumfeaturesw)、[コンポーネント列挙](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentsw)、[クライアント列挙](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumclientsw) と [製品コード](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductcodew) を参照した。

仲介側から現在のボリュームに登録された 1 製品とキーの有無をまとめて取得する。機能名は大文字と小文字を区別し、コンポーネント ID は GUID を正規化する。親が子の後に現れても参照できるように、機能種別の上位 5 ビットに 1 から始まる親の番号を保持する。保存領域の大きさは同じ。読込み時に全経路で循環と範囲を調べる。旧形式では親の情報を保持していなかったため、保存済みの旧レコードはすべて最上位の機能として扱う。

[製品の属性](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfoexw)、[機能の登録状態](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestateexw)、[コンポーネントの登録状態](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiquerycomponentstatew)、[キーの位置](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msilocatecomponentw) と [コンテキストを指定したパス](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathexw) は端末単位のローカル導入を扱う。登録後にキーのディレクトリが消えても、製品とコンポーネントの対応は残る。パス照会時には現在の有無を調べる。ユーザー別登録、別ユーザーの SID による検索、複数製品が共有するコンポーネント、ソースからの実行と広告状態は未対応。

### ファイルの比較値と列の状態（2026-12-30）

Windows 11 26H2 日本語版向けに Windows Installer 5.0 の [MsiGetFileHashW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfilehashw)、[A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfilehasha)、[MSIFILEHASHINFO](https://learn.microsoft.com/en-us/windows/win32/api/msi/ns-msi-msifilehashinfo) と [MsiFileHash 表](https://learn.microsoft.com/en-us/windows/win32/msi/msifilehash-table) を照合した。公開仕様はアルゴリズムを保証していない。自作の空でないファイルで得た 4 個の DWORD は [RFC 1321 第 3 節](https://www.rfc-editor.org/rfc/rfc1321#section-3) の MD5 をリトルエンディアンで読むと一致した。空の場合は 4 個ともゼロだった。

ゲストの通常ファイルを仲介側の共有規則に従って開き、サイズ確認後に 4 KiB ずつ読み、閉じた後に結果を出す。転送ごとに別のファイルは開かない。1 回 48 KiB 以下とし、先に行った書込み等も既存のプロセスの IPC 上限に算入する。版のないファイルの比較用 API に限り、パッケージの許可、サービスの照合、配布物の確認には使わない。既存の宛先を上書きする更新・修復は未対応。

[MsiRecordReadStream](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordreadstream) の空欄は 13 と転送数ゼロを返す。[MsiViewModify](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiviewmodify) の新規行で主キー欠落と短整数範囲外は列診断なしの失敗とした。列診断はビュー単位で A と W の位置を共有する。登録のない [MsiGetComponentPathExA](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathexa) では長さをゼロにし、W では元の値を保つ。いずれも補助 Windows 機で観測した範囲。

### 複数行の書式と取り消し（2026-12-30）

[EM_FMTLINES](https://learn.microsoft.com/en-us/windows/win32/controls/em-fmtlines)、[EM_LINEINDEX](https://learn.microsoft.com/en-us/windows/win32/controls/em-lineindex)、[EM_LINEFROMCHAR](https://learn.microsoft.com/en-us/windows/win32/controls/em-linefromchar) を照合した。書式を有効にした直後、折り返しに挿入した CR CR LF の分だけ次の行の開始位置が 3 増えた。選択の数値は保たれた。以後の編集で区切りを分割できるよう、入力欄のバッファに区切りを持たせる。解除時に完全な並びだけを除き、CR LF は残す。作業用の領域で長さを検査し、容量不足なら編集前の本文と取り消し状態を残す。通知中の [EM_REPLACESEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-replacesel) で、親の置換が終わった位置に続けて挿入する場合は一度の [EM_UNDO](https://learn.microsoft.com/en-us/windows/win32/controls/em-undo) で元に戻す。文字幅と余白の違いは [EM_SETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-setrect) と [EM_SETMARGINS](https://learn.microsoft.com/en-us/windows/win32/controls/em-setmargins) の測定を分ける。

[Visual C++ 17 系の strncmp と wcsncmp](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strncmp-wcsncmp-mbsncmp-mbsncmp-l?view=msvc-170) は順序を規定する。両参照機で `wcsncmp` は先に異なる符号なし 16 ビット値の差を返した。ARM64 の `strncmp` には順序が同じでも絶対値が違う例がある。比較長とバッファ位置を変える自作 PE で差を追跡する。

### 通常ファイルのバイト範囲ロック（2026-12-30）

Windows 11 26H2 日本語版を対象とし、Win32 の [LockFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfile)、[LockFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex)、[UnlockFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-unlockfile)、[UnlockFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-unlockfileex) と WDK の [ZwLockFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwlockfile)、[ZwUnlockFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwunlockfile) を参照した。ユーザーモード用の NT 名を公開する。ファイルの共有指定はオープン時に、バイト範囲は既に開いているファイルの操作時に検査する。

仲介プロセスがセッション内のファイル ID、オープンごとのカーソル、要求元のプロセス、開始位置と終端で管理する。ゲストからホストのファイル記述子、プロセス ID やポインターは受け取らない。同じプロセスで複製したハンドルは同じカーソルを指す。同じファイルを開き直したハンドルと別プロセスが継承したハンドルは所有者として扱わない。対象のプロセスが最後のハンドルを閉じるとロックを解放する。保存ボリュームにロックは書き出さない。

排他範囲への読み書きは所有者に限る。共有範囲は全員の書込みを拒否する。排他の上に同一のオープンで共有を重ねた場合、同じ範囲の解除は排他から行う。解除は境界が両方一致する必要がある。オフセット確定後、内容、時刻、サイズ、現在位置、完了通知を更新する前に競合を調べる。メモリマップ経由のアクセスは別の規則に従う。終端を 2 の 63 乗まで表せる半開区間で扱い、ファイル末尾を超える予約も格納する。格納数は 1 セッション 64 件まで。

初版は同期ハンドル、キー 0、長さが正で直ちに処理できる要求を対象とする。待機を要する競合、非同期ハンドル、イベント、APC、完了ポートは未対応と明示する。マップやコピー中の動作、長さ 0、同じオープンを異なるプロセスで共有した時の解放順も比較を続ける。

### 複数行 EDIT の書式矩形と余白（2026-12-30）

対象は日本語版 Windows 11 26H2。Win32 の [EM_GETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-getrect)、[EM_SETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-setrect)、[EM_SETRECTNP](https://learn.microsoft.com/en-us/windows/win32/controls/em-setrectnp)、[EM_SETMARGINS](https://learn.microsoft.com/en-us/windows/win32/controls/em-setmargins) を参照した。矩形の取得値には丸めがある。既定の枠幅と余白、余白変更直後に行が移動するかは公開仕様だけで決めず、自作 PE `editmetrics` を補助機と比較した。

現行の DPI と IB16 では枠の内側を 2 画素ずつ取り、複数行の左右余白は 0 で初期化する。完全な行が 1 行以上入る時は下端を 16 画素単位で揃える。明示した矩形には、その後の余白の増減だけを反映する。NULL で既定矩形に戻すと現在の余白を再適用する。余白の変更だけなら直前の折り返し幅を保持し、本文やタブの変更、幅の変更、矩形の再指定で再計算する。1 コントロールごとに行表を複製する必要はない。別の DPI、フォント、極端に小さい表示領域での互換性は未確認。

### 競合中の範囲ロックと完了通知（2026-12-30）

上記の初版に、同じ Windows 11 26H2 向けの待機経路を追加した。公開仕様は [LockFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex)、[OVERLAPPED](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-overlapped)、[GetOverlappedResult](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getoverlappedresult)、[CancelIoEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex)、[CreateIoCompletionPort](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport) を参照。

- `LOCKFILE_FAIL_IMMEDIATELY` のない競合では、仲介側がオープンと要求元を保持する。同期ハンドルではゲストの発行スレッドだけを待たせる。非同期なら `ERROR_IO_PENDING`、NT なら `STATUS_PENDING` を返す。保留中の要求にはまだ読み書きを排除する効力はない。
- 既存の I/O 待ち行列で、発行順に取得可能な要求を処理する。他スレッドが行う解除、名前変更やファイルのクローズが進められる。処理が進まなければ走査を終える。ハンドル番号が再利用されても、同じプロセスに残った同一オープンのハンドルからしか再開しない。
- 保留、取消し、完了ポートへの予約と取出しは同じ上限の中で扱う。対象のイベントは仲介側が参照を持ち、コールバック、完了ブロックへの書込み、待機の解除は発行元のワーカーが行う。完了ポートで使う識別値を仲介側でポインターとして参照しない。最後のローカルハンドルの解放とスレッド終了でも保留分を破棄して取消しを通知する。
- ゲストの `OVERLAPPED` と NT の `IO_STATUS_BLOCK` は別の幅で状態を書き込む。取得競合と読取り競合はともに Win32 エラー 33 だが、NT 側では `0xc0000055` と `0xc0000054` を区別する。同期書込みが競合で拒否されたときの NT の出力欄は補助機の観測に従って保持した。

キー 0、セッション内の通常ファイルが対象。長さ 0 の意味、複数待機者の公平性、割込み可能な同期 I/O、同じ同期オープンへの全 I/O の直列化は引き続き比較が必要。コールバック内での同期ロック待機は診断停止する。

### EDIT の改行と折り返し（2026-12-30）

Windows 11 26H2 で比較する [EM_LINEINDEX](https://learn.microsoft.com/en-us/windows/win32/controls/em-lineindex)、[EM_LINELENGTH](https://learn.microsoft.com/en-us/windows/win32/controls/em-linelength)、[EM_FMTLINES](https://learn.microsoft.com/en-us/windows/win32/controls/em-fmtlines)、[EM_POSFROMCHAR](https://learn.microsoft.com/en-us/windows/win32/controls/em-posfromchar)。Win32 の文書だけで決まらない点は補助機で観測した。

余白のフォント既定値を指定した辺だけ初期値に戻す。CR LF LF は返却する行の末尾に残る。折り返し位置の直前に既に LF があれば CR CR LF を追加しない。連続ハイフンの前後を折り返し候補にし、タブで右端を越えたときもそのタブを前行に含める。直後に明示改行があるときは重ねて空行を作らない。手元では IB16 の実際の文字幅で描画と座標計算を行っている。Windows の文字幅や改行位置を画像やフォントとして取り込まない。

### MSI の登録範囲を指定した列挙（2026-12-30）

日本語版 Windows 11 26H2 向けに Windows Installer 5.0 の [MsiEnumProductsExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsexw)、[同 A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsexa)、[MsiEnumComponentsExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentsexw)、[同 A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumcomponentsexa)、[MsiEnumClientsExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumclientsexw)、[同 A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumclientsexa) を追加した。全ての版で番号が一定という仮定は置かず、既存の `msiidentity` で補助機の名前と番号を照合した。

セッションの保存先が持つマシン単位の製品 1 件とその部品、利用製品を列挙する。既存の `QueryProduct` で 1 回の操作ごとに登録情報を取得する。機能の親子やキーとなるファイルの有無で登録済みの部品番号を変えない。個別ユーザーの製品登録と複数製品が共有する部品は未実装。

取得対象がマシンだけなら利用者指定は NULL に限る。マシンを含む複合指定には [Everyone と Local System](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ne-winnt-well_known_sid_type) を既存の SID パーサーで識別する。Everyone を指定しても検索はゲストの同じ保存先に限る。個別ユーザーの SID への対応は保留し 50 を返す。成功したマシン登録の利用者 SID は空文字列で、必要文字数は終端を除いて 0。GUID は 38 文字と終端を A と W の各幅で書く。

### 端点と完了通知の再検証（2026-12-30）

[LockFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex) と [UnlockFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-unlockfileex) の上記実装で、長さ 0 と通知先の扱いを更新した。公開仕様で確定できない点は [Server 2025 x64 での自作 PE の記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52709637923/job/163128413159) に基づく。Windows 11 日本語版での確認は残る。

- 長さ 0 のロックも 1 件として保持する。別のオープンの排他範囲がその位置をまたぐと競合し、始端・終端で接するときは通る。取得の競合判定と解除の完全一致判定を分け、他の所有者、別の位置、二重解除は 158 とする。
- 即時の取得成功と競合は指定イベントとファイルの両方に通知する。解除はファイルに通知し、OVERLAPPED のイベントを変更しない。無効なイベントや権限不足で受理しない場合は要求を登録しない。
- 同じ点への重複と、[ファイルの通知方式](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes)を変えたときの完了パケット、イベント、ハンドル状態は別々の自作 PE で調べる。

### 複数行 EDIT の文字幅と折り返し（2026-12-30）

対象は日本語版 Windows 11 26H2 の標準 EDIT。公開仕様は [EM_POSFROMCHAR](https://learn.microsoft.com/en-us/windows/win32/controls/em-posfromchar)、[EM_CHARFROMPOS](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos)、[EM_FMTLINES](https://learn.microsoft.com/en-us/windows/win32/controls/em-fmtlines)。既定の配置は [補助 Server 2025 x64 上での自作 PE の測定](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52710784867/job/163132201046) で検証。DPI、選択したフォント、日本語版の既定値が異なる構成は追加の比較が必要。

- `editchars` で隣接する文字の左端を測定した。印字可能な ASCII の送りを幅で分類し、ワーカー側の改行、選択、入力位置と仲介側の描画で共有する。字形は既存の IBF を使用。幅が変わるときは字形を中央に置き、入りきらないときだけ列を合わせて細線を残す。全角の字形、代替グリフ、単一行、通常の GDI 描画は従来どおり。
- 内部の描画リストで多幅のテキストを識別し、従来の長さ・色・モード・画面境界検査と同じ制限を適用。長い行は UTF-16 のペアをまたがずに分割する。
- 括弧や連続するハイフンの前後、行末の CR と LF によって改行候補が変わる。行に含めて返す制御文字の直後には、書式設定時に余分な区切りを入れない。行記録は 4 バイトのまま。書式変更で未編集箇所の内容が動くときは、取り消し履歴でも同じ接頭部と接尾部を使う。変更位置や長さが収まらない履歴は破棄する。

### 製品がないときの列挙（2026-12-30）

[Windows Installer 5.0 の MsiEnumClientsExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumclientsexw) と [MsiEnumProductsExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsexw) は成功時にだけ次の索引へ進む。失敗時のメモリの変更も [Server 2025 x64 での観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52712507435/job/163137976795) と比較する。

- コンポーネントを利用する製品の列挙では、利用者 SID の出力先と正の容量があれば先頭を空にする。対象範囲 0 は該当なし。製品の列挙では同じ入力に対して SID を変更せず、対象範囲 0 は無効とする。
- 該当する登録がない製品コードを指定して最初から 1 を渡す場合と、0 で該当なしの応答を得る場合を区別する。利用元を調べる呼出しで全出力を省略したときは 87 を返す。個々の省略条件、空のバッファと複数回の呼出しの違いは追加の PE で調べる。
- 試験では自作の製品とコンポーネントの GUID を必ず指定する。参照機の別製品や利用者 ID を収集しない。

### ARM64 の strncmp の返却値（2026-12-30）

[Microsoft CRT、MSVC 17 系の strncmp と wcsncmp](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strncmp-wcsncmp-mbsncmp-mbsncmp-l?view=msvc-170) は比較の符号を規定する。外から観測できる整数そのものも比較する。`ucrtbytes` は先頭の違いと符号、`ucrtlimits` は比較数と先頭アドレスのずれ、`ucrtends` は境界と後続バイトを独立に変える。`msbytes`、`mslimits`、`msends` は同じ C ソースから MSVCRT のインポートを使う。両オペランドに常に終端を置き、配列外の読取りに依存しない。Linux での ISA 間の符号の照合と Windows での同一 ISA の全ビット比較を分ける。

### 完了ポートと排他範囲の即時競合（2026-12-30）

[GetQueuedCompletionStatus](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus)、[GetQueuedCompletionStatusEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatusex)、[SetFileCompletionNotificationModes](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes) と [自作 PE の補助 Server 2025 x64 での記録](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52713441470/job/163141072508) に基づく。

通常ファイルを完了ポートに関連付けた直後は、ファイルを待てる状態にする。関連付け自体のパケットは積まない。即時の範囲取得で競合した場合、ゲストが通知を選択していれば完了キー、発行時の識別値、状態 `0xc0000055`、バイト数 0 を既存の待ち行列へ積む。発行関数でも回収関数でも Win32 エラーは 33。イベントの下位ビットで通知を抑えた場合、または `FILE_SKIP_COMPLETION_PORT_ON_SUCCESS` を設定した場合の即時競合は別に扱う。予約済みと未回収を合算して受理前に上限を調べる。設定変更後や関連付け前のファイル状態は追加試験で区別する。

### 導入済み製品を開く（2026-12-30）

Windows Installer 5.0 の [MsiOpenProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenproductw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenproducta)、[MsiGetProductPropertyW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductpropertyw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductpropertya) を参照。製品の登録と照会に同じ列定義を使う。COM 初期化後、同一セッションの製品コードと登録済みのキャッシュだけを使い、要約のパッケージコードと Property 表を含む 7 項目を照合する。元の媒体がなくても読み出せる。

製品ハンドルは読み取り専用とし、導入操作やプロパティ書き換えには使えない。名前の大文字小文字を区別し、短いバッファには終端を付け、必要文字数を別に返す。取り出したデータベースやビューは製品を閉じても参照を保持する。現段階の対象はマシン登録 1 件、同時に保持するデータベース 2 件、セッション内に読み込める 32 KiB 以下のキャッシュ。大容量の製品の再読込、更新パッチ、利用者単位の登録、正規の日本語版 Windows 11 に同じ自作製品を導入した比較は残る。

### 行を折り返す位置とクリックの境界（2026-12-30）

Windows 11 26H2 の標準 EDIT を対象に [EM_CHARFROMPOS](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos)、[EM_LINEINDEX](https://learn.microsoft.com/en-us/windows/win32/controls/em-lineindex)、[EM_FMTLINES](https://learn.microsoft.com/en-us/windows/win32/controls/em-fmtlines) を前節と同じ条件で調べた。奇数幅の文字では真ん中の画素までを左側に含める。異なる開き括弧の連続と `-.` の途中で区切らず、英字と数字で `+`、`%`、逆斜線の直前に折り返せる位置を分けた。この区別は補助機の観測に基づく。日本語の禁則処理、他のフォントや DPI の違いは引き続き個別に確認する。

### ファイルを開いた直後の待機（2026-12-30）

前節の [SetFileCompletionNotificationModes](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes) と [LockFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex) の資料に加え、同じ Server 2025 x64 上で `iostate`（新規作成）と `rangeattach`（既存ファイルを開く）の最初の待機を比較した。既存の通常ファイルを開くと待機でき、ファイル通知を抑止するとポート関連付け後でも直ちにその状態が変わった。新規作成直後は両方の結果を観測したことがあるため、当実装は最初の要求まで非シグナルを選んだ。複製したハンドルは同じオープンの状態を使う。ディレクトリと名前付きパイプは従来の規則を維持する。異なる作成方式、ファイルシステムや対象の Windows 11 で同じ初期値になるかは未確定。

### 大きな登録済み MSI の再読込（2026-12-30）

Windows Installer 5.0 の [MsiOpenProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenproductw)、[MsiGetActiveDatabase](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetactivedatabase)、[MS-CFB v3/v4](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/05060311-bfce-4b12-874d-71fd4ce63aea) と同じセクター検査を使用。前節の一括読込上限を超える場合、製品照会だけは登録時に固定した読み取り専用ファイルに対して範囲読み取りを使う。通常のパスを指定して開くデータベースの上限は変えない。照会時はまず 38 文字と両端の波括弧を確認し、違えば 87 を返す。内側の数字やハイフンの位置が不正なら製品に一致しないため 1605 を返す。登録、保存済み製品の復元、他の API での GUID 検証は維持する。

媒体とキャッシュで要約とルートストレージの検証を共有する。後者は製品、データベース、ビューの最後の参照が閉じるまでブローカーのファイルハンドルを保持する。1 ファイル 256 MiB まで、1 要求 4,096 バイトまで。データベースごとに読み取り回数とバイト数を制限し、要約、表の定義、製品情報と SQL が要求した表を検証する。元の媒体の再接続やホストファイルの直接参照はしない。大きなキャッシュの _Streams、Binary、Icon は未実装のため 50。個々の表の上限や複合文書の読取予算は残り、媒体の全データの健全性を証明する処理ではない。

### 通知抑止が失敗した直後の状態（2026-12-30）

[Server 2025 x64 の `rangeinitial`](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52722016092/job/163169880016) で同期の新規作成と非同期の新規作成を分けて確認した。新しい通常ファイルでも同期ならシグナル状態で開始する。同期ファイルに `FILE_SKIP_SET_EVENT_ON_HANDLE` を設定すると設定は拒否されるが、直後の待機はタイムアウトした。モード自体の更新と現在の待機状態を分離した。イベント、ポートを指定しない即時取得と即時解除で余分な通知を行わず、実際に待ち行列に入った要求の起床と区別する。

Windows 11 向けに WDK の [ZwReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwreadfile)、[ZwWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwwritefile)、[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block) を確認した。処理保留以外の NTSTATUS が直接返る場合、判定に使うのは呼び出しの戻り値。元の出力欄が変更されるかは別に記録する。異なる比較機で結果が異なるため、CPU のみで書込失敗時の状態更新を切り替える根拠にはしていない。

### UD2 と UDF の例外（2026-12-30）

日本語版 Windows 11 26H2 向けに、[MSVC 17 系の __ud2](https://learn.microsoft.com/en-us/cpp/intrinsics/ud2?view=msvc-170)、[Arm DDI0602 2021-12 の UDF](https://support.arm.com/documentation/ddi0602/2021-12/Base-Instructions/UDF--Permanently-Undefined-)、[Windows の例外一覧](https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/specific-exceptions)、[EXCEPTION_RECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-exception_record)、[x64 CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context)、[ARM64_NT_CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-arm64_nt_context)、[ベクター例外処理の順序](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredexceptionhandler) を確認した。

x64 の `0F 0B` と AArch64 の上位 16 ビットがゼロの UDF を定義どおりに扱う。命令のフェッチを終えてから例外を予約し、既存のディスパッチャーへ `STATUS_ILLEGAL_INSTRUCTION` と元の命令位置を渡す。フラグやレジスターを演算で変更しない。再開はゲストの例外ハンドラーが CONTEXT に書いた PC とスタックの検証後に限る。未対応の命令全般や Linux からのシグナルをここに変換しない。x64 の任意のプレフィックス列、他の未定義命令、特権命令は対象外。

### UTF-16 の正規化と長さの単位（2026-12-30）

Windows 11 の Win32 [NORM_FORM](https://learn.microsoft.com/en-us/windows/win32/api/winnls/ne-winnls-norm_form)、[NormalizeString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-normalizestring)、[IsNormalizedString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isnormalizedstring) を確認。長さは UTF-16 の符号単位数。-1 は末尾の NUL も含め、明示長では途中の NUL も処理する。容量 0 の見積もりと変換時の実長を分け、負の戻り値も DWORD のビット列で比較する。

`tools/abi-probe normforms normlimits normerrors normexports` は他の自作 PE と同じ LLVM 18.1.3 と手書きの宣言だけで再生成できる。初回は参照機の `tests/record-reference.ps1` でレコード長と SHA-256 を確認する。`normforms` は 8 例ごとに元の正規化判定、変換、出力の先頭 5 単位、再判定を採取する。`normlimits` は 11 長さと 4 形式の見積もり、`normerrors` は変換前後の最終エラー、短い領域と不正なサロゲートでの先頭 4 単位を記録する。`normexports` は 3 モジュールの名前解決と、内容を変えた見積もりを確認する。UCD などの外部データはこの 4 本に含めない。

正規化は [Unicode 17.0.0](https://www.unicode.org/versions/Unicode17.0.0/) の [UAX #15 改訂 57](https://www.unicode.org/reports/tr15/tr15-57.html) と [UAX #44 改訂 36](https://www.unicode.org/reports/tr44/tr44-36.html) を固定した。対象ビルドの NLS 表と同一とは仮定しない。`tools/unicode-source` で分解規則 5,914 件と結合クラス 968 件、合成除外を反映した 961 組を得た。ハングルは個々の音節の表を持たず、先頭・母音・末尾の算術で処理する。

`src/uninorm.h` では互換分解の可否を区別して再帰展開し、非スターターが連続する区間だけを安定に並べる。既に整列している区間では補助配列への転記を省く。合成時には直前に残った結合クラスが次の結合を妨げるか判定する。途中の作業配列はワーカー内の既存 256 KiB を共用し、専用の常駐領域は増やさない。入力は最大 65,536 UTF-16 単位、分解後は最大 32,768 スカラーで上限超過を診断する。処理は同期 API の内部に限定し、ファイルやオブジェクトの名前照合、顧客の識別子、権限の判定を変えない。

[Server 2025 x64 の 1 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52726945719/job/163186513601) と [2 回目](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52727425274/job/163188120193) に基づき、両関数を Normaliz、Kernel32、KernelBase から名前解決する。正しい入力に対する判定は偽でも直前の最終エラーを保存し、変換の成功は 0 を設定する。容量 0 では不正 UTF-16 を含む明示長でも見積もりだけを返す。短列の倍率は正準 3、互換 18 とし、最大値を 64 と入力長の 9/8 の大きい方に制限した。容量不足の負の見積もり、末尾が不正な場合の部分書き込み、合成で出力が縮む場合の中間状態は観測範囲を超えると暫定。`normspace`、`normprefix`、`normorder`、`normretry`、`normscale` の追加試験を分けて照合する。

### ARM64 の文字比較と 8 バイト境界（2026-12-30）

[MSVC 17 系の strncmp](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/strncmp-wcsncmp-mbsncmp-mbsncmp-l?view=msvc-170) の大小関係に加え、[Windows 11 ARM64 25H2 の観測値](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52716089416/job/163149958356) に合わせた。両ポインターの 8 バイト整列が異なる場合は長さ 16 未満、または左の先頭から整列までの比較で単純な差を使う。左の最初の相違バイトが NUL の場合も単純な差になる。それ以外は最初の異なるビットを最上位に置く 8 ビットずつの差を取る。後続バイトも整数の大きさに影響する例がある。これは参照機の挙動から得た規則で、CRT の公開仕様が値の大きさまで固定しているという意味ではない。

後続を参照するのは、最初の違いを確定した後、左の 8 バイト区間の末尾に達する前だけ。各オペランドでゲストのページ境界を越えず、読み取り許可のある範囲で既存の `OptionalRead` を使う。ガードページ消費、共有ビューの追加取得、ゲスト例外の発生を許さない。読めない場合は下位の補充ビットを 0 とし、符号を保つ。この場合や参照機と異なる整列での値の絶対値は未検証。x64 の `strncmp`、`strcmp`、`wcsncmp`、`memcmp` の経路は変えない。

### 同期ファイルの位置とロック競合（2026-12-30）

[WDK の ZwReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwreadfile)、[ZwWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwwritefile)、[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block)、[完了通知の設定](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setfilecompletionnotificationmodes) と [Server 2025 x64 の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52724978936/job/163179899154) を照合した。同期ファイルに明示位置を指定すると競合時にも位置は指定先になり、転送バイト数による加算はない。読み取りの競合はファイルと呼出元イベントをシグナル状態にする。書き込みの拒否は両方を非シグナル状態にする。これらを同じ仲介要求の中で処理し、通常の転送やキュー処理は重複させない。

通常の同期ファイルの完了モードは 0 の指定で既存状態を保つ。1、2、3 の指定は 87 を返し、現在のシグナルだけを解除する。重複ハンドル間では同じファイル状態を参照する。スロットを閉じて開き直した場合やオーバーラップ I/O は別のケースとして検査する。

### クリップボードの形式と所有権を比較する試験（2026-12-30）

Windows 11 向けに [Clipboard Formats](https://learn.microsoft.com/en-us/windows/win32/dataxchg/clipboard-formats)、[定義済み形式](https://learn.microsoft.com/en-us/windows/win32/dataxchg/standard-clipboard-formats)、[RegisterClipboardFormatW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclipboardformatw)、[GetClipboardFormatNameW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclipboardformatnamew)、[GetClipboardOwner](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclipboardowner)、[GetOpenClipboardWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getopenclipboardwindow)、[GetUpdatedClipboardFormats](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getupdatedclipboardformats) を確認した。

`tools/abi-probe clipdict clipmeta cliptext clipblob clipupdate` は手書きの宣言と自作 C だけを既存の LLVM 18.1.3 で生成する。`clipdict` は自分で登録した英字名・日本語名の再取得を検査する。残る 4 種はテスト用ウィンドウで開いて空にし、試験データを置いてから、形式の順序、文字変換、複数のバイナリ形式、更新一覧の容量を記録する。ウィンドウは自分のものか、登録形式は同じかを比較し、ハンドルの絶対値は記録しない。

Windows では `tests/record-reference.ps1` の `-DisposableClipboard` を明示した使い捨ての参照環境だけを対象にする。既存の内容は破棄される。個人のデスクトップでは実行しない。開き直した後は自分が所有していることを検査してからデータを読み取る。先に参照試験を追加し、互換層での実測と区別する。

### セッション内のクリップボード共有（2026-12-30）

[OpenClipboard](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-openclipboard)、[EmptyClipboard](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-emptyclipboard)、[SetClipboardData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setclipboarddata)、[GetClipboardData](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclipboarddata)、[EnumClipboardFormats](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumclipboardformats)、[優先順](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getpriorityclipboardformat)、[更新番号](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getclipboardsequencenumber) の Win32 オンライン仕様を参照した。自作の名前表を登録形式にも使い、GlobalAtom と区別した。登録名は 255 UTF-16 単位、セッション内に 64 件まで保持する。番号の持ち出しや再起動後の再利用は前提にしない。

- 仲介側が送信元の経路と自分で発行した HWND から開いている窓と所有者を記録する。明示データは 8 件まで、1 件最大 4 KiB。登録形式は途中の NUL も保持し、標準の文字形式は終端までを保存する。読取要求にはまず 64 バイトを確保し、足りない時だけ同じ占有期間内に必要長を再要求する。
- 閉じる際に元データにない CF_LOCALE、CF_TEXT、CF_OEMTEXT、CF_UNICODETEXT をこの順で補う。形式別に追加した分も更新番号に含む。実体の生成には受信側の日本語 CP932、UTF-16、LCID 0x0411 を使う。変換テキストは呼び出す度に独立の領域を割り当てる。受け取ったハンドルは開いている間に 44 個まで保持し、閉じるか空にした時に解放する。読取専用の領域を送信元と共有する操作はない。
- [更新監視の登録](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-addclipboardformatlistener) と [解除](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-removeclipboardformatlistener) は各プロセスのトップレベル窓に限定する。変更を閉じた後に WM_CLIPBOARDUPDATE を通常の投稿キューへ渡す。満杯の間の追加通知は 1 件にまとめ、受信で空いた枠を使う。既存の WM_DESTROYCLIPBOARD は前の所有者への同期通知として別に扱う。
- 編集中の画面や遠隔接続から Linux 側データを取得する経路はない。画像・ファイル一覧、遅延描画、任意の言語設定、多数の同時ウィンドウ、別スレッドの占有と実機での通知順は未検証または未実装。

### 正規化の部分出力と再試行（2026-12-30）

[NormalizeString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-normalizestring) は戻り値の符号、容量の単位、失敗時の扱いを規定する。容量不足時の負の値が必要な長さと同じとは限らないため、試験で残りの見積もりを比較した。Server 2025 x64 で観測した範囲では、未処理の長さに対する容量照会値と、書き込み済みの長さから比例計算した残りの大きい方に 1/8 の余裕を加え、書き込み済みの長さを足すと一致した。規定外の細部を調べるため、実行側で出力バッファの番兵とエラーも記録する。

元の UTF-16 単位位置と並べ替え順を各 16 ビットで保つ。結合クラス順に安定に並べた順列を巡回ごとに適用し、合成可能な文字を畳む。容量に収まらなかった位置を求めた後、その作業領域を UTF-16 の出力に再使用する。入力長の上限 65,536、分解時の上限 32,768 スカラー、作業領域 256 KiB は据え置き。単体試験では上限まで逆順の結合クラスを交互に置き、同クラス内の入力位置の順序も検査した。

補助文字の上位サロゲートで途切れる場合と、U+FFFE・U+FFFF を含む入力のエラー位置を検査する。先頭側で正規形でないと判定できる場合、後続の不正な UTF-16 で [IsNormalizedString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isnormalizedstring) の最終エラーを上書きしない例がある。非文字の全範囲、出力が途中で並び替わる場合、長い互換分解については追加の自作試験 `normreserved`、`normshort`、`normtail`、`normmixed` でさらに照合する。

### 同期ファイルに渡す OVERLAPPED と競合（2026-12-30）

[ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile)、[OVERLAPPED](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-overlapped) の Win32 オンライン仕様を参照した。構造体を渡すかどうかとファイルを非同期で開いたかどうかを区別する。システムが使う状態欄の値は公開仕様だけでは決められないため、構造体の副作用も観測する。

同期ファイルの読み取りが範囲ロックで失敗した時は、仲介側からその条件を示す応答を返す。ReadFile 側は NTSTATUS 0xc0000054 と完了バイト数 0 をそれぞれ 64 ビットの Internal と InternalHigh に書き、Win32 エラーは 33 を保つ。書き込みを拒否した場合や非同期ハンドルでの拒否、無効なハンドルは別に扱う。ハンドルの状態は仲介側で確定する。呼び出し元が渡した構造体のアドレスを仲介側で参照しない。

`ntcursor`、`ntwarm`、`ntblocks` は同じ 10 バイトの自作ファイルを使い、明示位置、同じ範囲の繰り返し、ロックを順に変える。`ntresult` と `nteofwin` は Win32 でも待ち時間なしで結果を照会する。観測用の状態欄の上位 32 ビットをアプリの利用条件にはしない。

### サービスのキー名・表示名と ANSI API（2026-12-30）

Windows 11 向けに [OpenSCManagerA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openscmanagera)、[OpenServiceA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-openservicea)、[GetServiceDisplayNameW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-getservicedisplaynamew)、[GetServiceKeyNameA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-getservicekeynamea)、[QueryServiceConfigA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfiga)、[追加構成](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfig2a) と [アクセス権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights) の Win32 オンライン仕様を参照した。

- `src/scnames.h` は接続権、発行先、ハンドルの種類と世代を検査し、保存済み、実行中、共用プロセスの各登録からキー名と表示名を相互に引く。既存の照会範囲を維持するため、アクセス制御を設定したレコードでは状態照会権も検査する。サービスやインストーラー用のプロセスにこの新規の照会経路は開けない。
- `src/scstrings.h` は名前を 63 UTF-16 単位までに制限する。A 版の入力は CP932。照合時は ASCII の大文字と小文字を区別せず元の表記を返す。名前の必要長に終端を含めず、容量不足時は出力先に部分文字列を書き込まない。
- 構成のサイズはポインターを含むヘッダーと終端を含む文字列の合計バイト数。仲介側はオフセットだけを返す。ゲスト側は 64 ビットの配置を使い、依存名の複数の終端を保ったまま CP932 に変換し、各オフセットから出力先アドレスを計算する。サービスの実行ファイルは起動側が指定した 1 本との照合を維持する。
- クリップボードに追加した要求番号を末尾へ移し、追加前の診断に出る既存の通信番号を維持した。今回追加したサービス名照会も末尾に置く。
- 汎用の Windows サービス登録・実行は未対応。別マシンへの接続、任意の実行パス、アカウント・引数の指定、任意の照合規則、63 単位を超える長い名前や表示名の重複は未実装または未検証。

### 文字変換の部分出力とクリップボードの再オープン（2026-12-30）

Windows 11 向けの [NormalizeString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-normalizestring)、[IsNormalizedString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-isnormalizedstring)、[OpenClipboard](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-openclipboard)、[EnumClipboardFormats](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumclipboardformats) の Win32 仕様と、自作の参照試験に基づく。

- Unicode 17 の変換表は維持する。Win32 入口では U+FDD0～U+FDEF と各面末尾 2 個の非文字を拒否し、補助面でのエラー位置には下位サロゲートの位置を用いる。
- 容量が不足した場合、後続の結合文字が書き込み済みの内容を変えないようにする。D と KD では分解列の書き込める部分を並べ替える。C と KC では並べ替えを含む容量超過時に限り、検査済みの UTF-16 の文字境界を二分して合成し直す。既存の固定長作業領域を再利用する。途中のサロゲートや展開が収まらない場合の全パターンは未検証。
- 同じセッションの同じ実行スロット・スレッド・ウィンドウに限って再オープンを認める。1 回閉じれば解放する。形式列挙では終端の正常な 0 と失敗を最終エラーで区別する。ホストのクリップボードは開かない。

### 同期転送と再オープン（2026-12-30）

WDK の [ZwReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwreadfile)、[ZwWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwwritefile)、[IO_STATUS_BLOCK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ns-wdm-_io_status_block)、Win32 の [SetFilePointerEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfilepointerex) と [ファイルキャッシュ](https://learn.microsoft.com/en-us/windows/win32/fileio/file-caching) を参照した。以下は Server 2025 x64 26100.34034 での外部観測から得た近似であり、カーネルの内部方式は仮定しない。

- `FileCursor` で、通常ファイルの同期転送で 1 バイト以上移動したかを記録する。複製先とは共有し、開き直したハンドルには引き継がない。元データの複製やディスクへの永続化は行わない。
- その後の 0 バイト以外の読み取りと既存長内の書き込みでは、ファイルのシグナル状態を保持する。明示イベントは別に通知する。読み取りで EOF までに 1 バイトも得られなかった場合は位置を維持し、転送できた場合は実際のバイト数を反映する。
- `IO_STATUS_BLOCK` は先頭の共用体全体を置き換える場合と 32 ビットの状態だけを更新する場合を区別する。上位 32 ビットへの依存は推奨しない。判定は権限・範囲ロック検査の後で行い、仲介側から応答で通知する。要求に応答専用のビットを付けると拒否する。
- 非同期、アーカイブ、パイプの経路は分離している。対象の日本語版 Windows 11 では未検証。Windows 11 ARM64 25H2 の書き込み競合時の通知には別の観測値があり、ISA だけで振り分ける根拠はない。

### セッション内のサービス一覧（2026-12-30）

Windows 11 向け [EnumServicesStatusW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-enumservicesstatusw)、[EnumServicesStatusA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-enumservicesstatusa)、[EnumServicesStatusExW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-enumservicesstatusexw)、[EnumServicesStatusExA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-enumservicesstatusexa) と [通常の構造体](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-enum_service_statusw)、[プロセス付きの構造体](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-enum_service_status_processw) の Win32 公開仕様を参照した。

- `SC_MANAGER_ENUMERATE_SERVICE` を独立して検査する。管理ハンドルの所有元・世代を確認し、状態照会権がない登録は必要バイト数にも含めない。サービスやインストーラーを実行するワーカーには列挙要求を許さない。ホストのサービス、PID、ファイルを問い合わせない。
- 保存済み、単独起動、共用プロセスの登録を表示名検索と共通の処理で取り出す。1 回の要求で最大 6 件。再開値は次の対象の位置を示す。仮想 PID は個別の状態照会と同じ規則で決める。
- 通信には整数と終端付き UTF-16 を用いる。両端で長さを検査し、ゲスト側の 48 または 56 バイトの構造体配列の後に名前を格納する。A 版は CP932 変換後の長さを使う。途中の 1 件を分割せず、残りの必要量と再開位置を返す。
- 対象はローカルの仮想 SCM のみ。指定可能な種類はドライバーと Win32 単独・共用サービスのマスク。ロード順グループへの登録を扱っていないので、非空のグループを指定した結果は空。列挙中の同時変更と版固有のエラー優先順位は未検証。

### サービスの起動テーブルとハンドラー（2026-12-30）

Windows 11 向け Win32 の [StartServiceCtrlDispatcherA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatchera)、[ServiceMainA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lpservice_main_functiona)、[RegisterServiceCtrlHandlerA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlera)、[W](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerw)、[ExA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexa)、[Handler](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lphandler_function)、[HandlerEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lphandler_function_ex) を参照した。

- ディスパッチャーの文字種で `ServiceMain` の引数を選ぶ。共用プロセスでは起動テーブルの名前を先に検証し、起動順が異なる場合にも登録に対応する関数とスレッドを選ぶ。制御ハンドラーの文字種は登録 API で別に決まる。
- 従来型は 1 引数で戻り値のない関数であり、呼び出しから復帰したことを確認して応答する。拡張型は 4 引数で、登録時のコンテキストを受け取り、戻り値を制御側へ渡す。どちらもゲスト関数をディスパッチャーのスレッドで実行し、状態は `SetServiceStatus` の報告で遷移する。ゲストの関数とコンテキストは実行プロセスだけに保持する。
- 単独・共用ともに起動と停止はセッション内のみ。従来の登録名検査と起動対象の制限は維持した。未対応の制御コードはエラーとする。

### StartService の起動引数（2026-12-30）

[StartServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew)、[StartServiceA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicea)、[ServiceMain の例](https://learn.microsoft.com/en-us/windows/win32/services/writing-a-servicemain-function) と [MS-SCMR の RStartServiceW](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-scmr/d9be95a2-cf01-4bdc-b30f-6fe4b37ada16) を参照した。

- 制御側が渡した文字列は、その順序と空の引数を保ちながら終端付き UTF-16 でコピーする。仲介側で個数と終端を再検査する。起動可能な対象に限って引数を保持し、該当サービスへの引き渡しや起動の終了で一時領域を消去する。保存済み構成、実行イメージの選択、環境変数に使わない。ドライバーには送らない。
- `ServiceMain` の先頭に登録名を置き、それ以降に渡された引数を置く。制御側で登録名を引数の先頭に明示した場合の扱いは資料の記述に解釈の余地があるため、同じ名前も削除しない。実 Windows の同条件での比較は未実施。
- この実装の上限は登録名のほかに 16 個、終端を含む 2,048 バイト。ゲストのスレッドごとに 64 ビットのポインター列、最後の NULL、実体を TLS ベクトルより下に配置する。文字種は起動側の A/W と受信側の A/W を独立して扱う。A 版は CP932。制御要求に使えるコマンドはこれまでと同じ。

### ロック競合後の状態と新規ファイルの初回待機（2026-12-30）

Windows 11 の [WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile)、[GetOverlappedResult](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getoverlappedresult)、[ZwWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwwritefile) を参照した。初回の信号と競合時に更新される欄は公開仕様だけで決定できないため、Windows 11 ARM64 25H2 26200.10251 en-US で観測した結果を両 ISA の暫定基準にした。Server 2025 x64 26100.34034 en-US との違いを CPU だけに帰属させない。

- 通常ファイルの作成直後は非同期用のハンドルでも待機できる。後続の非同期操作にイベントを指定した場合、イベントとファイルの信号を個別に変える。
- 同期用ハンドルでロックと競合した転送は、指定位置までの移動を反映する。内容と更新回数を保ち、失敗と転送量 0 を返す。仲介側は明示イベントとファイルを通知し、ゲスト側は該当する `IO_STATUS_BLOCK` や `OVERLAPPED` を更新する。未完了の非同期書き込みには適用しない。
- 同期転送済みのオープンで長さ 0 を要求したときは、既存の信号を維持する。長さ 0 だけでは転送履歴を作らない。これは Server 2025 の追加観測で、対象ビルドでの再測定が必要。

### 正規化の出力途中とクリップボード更新（2026-12-30）

Windows 11 の [NormalizeString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-normalizestring)、[WM_CLIPBOARDUPDATE](https://learn.microsoft.com/en-us/windows/win32/dataxchg/wm-clipboardupdate)、[CountClipboardFormats](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-countclipboardformats) を確認した。短いバッファーの途中内容と通知の予約引数は、自作 PE からの観測を別に記録する。

- 容量を超えた入力が補助面の場合、再試行時の長さの見積もりは下位サロゲート位置を使う。先行する文字で出力先が埋まっている場合も同じ。C と KC の結合順が変わる場合は、収まらなかった最初の結合記号が既出のアクセントより前に入ると、基底文字を再合成できることがある。既存の末尾を保ち、その 1 文字だけを同じ幅で置き換える。通常の変換と UCD の表は変更していない。
- 公開仕様では更新通知の両引数を 0 としている。参照機で観測した `wParam` は形式の自動追加を終えた時点の個数で、`lParam` は 0 だった。この差を再現するが、アプリが引数を使えるという保証はない。自作セッションのウィンドウだけを対象とする。キューが満杯の場合は、最後の通知の形式数を保持する。次に開いた書き手の確定前の値は使わない。満杯時の扱いは独自上限のための処理で、Windows での再現性は未確認。

### 一時停止と再開（2026-12-30）

Windows 11 の [制御要求](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlservice)、[サービスのアクセス権](https://learn.microsoft.com/en-us/windows/win32/services/service-security-and-access-rights)、[状態報告](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-setservicestatus)、[状態遷移](https://learn.microsoft.com/en-us/windows/win32/services/service-status-transitions)、[プロセス ID の有効期間](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) に基づく。

- 自作の単独・共用サービスで、制御側ハンドルの `SERVICE_PAUSE_CONTINUE` とサービスが報告した `SERVICE_ACCEPT_PAUSE_CONTINUE` を別々に検査する。権限を持たない呼び出しで状態を返さない。制御要求を送った時点では、対象サービスの状態を変えない。ハンドラーや `ServiceMain` が `SetServiceStatus` で報告した状態が照会と列挙に反映される。
- 実行中、一時停止への移行中、一時停止中、再開への移行中にはゲストの PID を返す。停止への移行後に実行中に戻る報告や、起動途中から一時停止への直接の報告はこの実装では拒否する。通知のタイムアウト、全状態遷移の許否、起動中の停止要求については実 Windows との比較が残る。
- `ControlService` の結果が 1052、1061、1062 のときも、許可された操作で状態が提供された場合は 28 バイトを返す。制御側ハンドルの権限不足では出力を保つ。読み取り専用のシステムサービス、ドライバー、起動専用経路の権限は変更しない。

### 設定変更の通知と独自制御コード（2026-12-30）

Windows 11 の [ControlService](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlservice)、[SERVICE_STATUS](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status)、[HandlerEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lphandler_function_ex) を参照した。

- `SERVICE_CONTROL_PARAMCHANGE`（6）は制御側の `SERVICE_PAUSE_CONTINUE` とサービス側の `SERVICE_ACCEPT_PARAMCHANGE` の両方を必要とする。セッション内のレジストリを読み直すかどうかはハンドラーが決める。設定値やサービスごとの動作を仲介側に埋め込まない。
- 独自コードは 128～255 を `SERVICE_USER_DEFINED_CONTROL` で許可した場合に限る。上位ビットを捨ててから判断すると共用先や起動操作を取り違えるため、制御側の DWORD 全体を検査した後に配送先の情報を付ける。専用のネットワーク・ドライバー経路の許可操作は変えていない。

### セッション内のイベントログ（2026-12-30）

Windows 11 の Win32 [RegisterEventSourceW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registereventsourcew)、[ReportEventW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-reporteventw)、[OpenEventLogW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-openeventlogw)、[ReadEventLogW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readeventlogw)、[ReadEventLogA](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readeventloga)、[EVENTLOGRECORD](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-eventlogrecord)、[SID](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-sid) を確認した。読み取り順序には [MS-EVEN 第 26.0 版](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-even/) の [ElfrReadELW](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-even/1898e85b-10a1-43b9-a27e-92fc833cebea) を参照した。

- 各セッションの仲介プロセスに Application と System の領域を確保する。アプリのイベントソースは Application にだけ書ける。未登録名の読み取りは Application に対応させる。Security は拒否し、外部サーバー名は未対応とする。ソース用ハンドルと読み取り用ハンドルは所有プロセス、用途、再利用番号で照合する。ワーカー終了時に残るハンドルを解放する。
- 公開仕様の 56 バイトの固定部に続けて、ソース名、仮想コンピューター名、任意の SID、挿入文字列、添付バイト、整列用の 0、末尾の長さを構成する。SID はイベントのデータとしてのみ保持する。要求の文字列数、UTF-16 の境界、終端、SID の長さ、添付バイト数を再検査してから番号を進める。
- 読み手ごとに直前のレコード番号を保持する。前進、後退、番号指定、文字コードの切り替えに対応する。収まらないレコードを途中までコピーせず、先頭すら入らない場合は必要なバイト数を返す。A 版は CP932 変換後に各領域の位置と長さを計算し直す。
- 独自の上限は各ログ 16 件、1 件 4,096 バイト、挿入文字列 16 個、ソース名は基本多言語面の 63 文字まで。満杯時に最古の記録を置き換える。停止後の永続化、購読、Windows Event Log の新しい API、メッセージリソースの展開は未実装。実 Windows のイベントログへは書き込まず、公開仕様に沿った自己試験で評価する。

### サービスの停止理由と System ログ

Windows 11 の [ControlServiceExW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlserviceexw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-controlserviceexa)、[理由の構造体](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_control_status_reason_paramsw)、[状態と PID](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status_process) に基づき、両 64 ビット ABI で情報レベル 1 のオフセット 16 に状態 36 バイトを返す。制御の成功時と 1052、1061、1062 の状態が得られた時だけ書く。停止以外の制御はコメントのアドレスを参照しない。

`MINOR_NONE` と `MINOR_SOFTWARE_UPDATE_UNINSTALL` は上記の Win32 表の値が他の項目と重なる。[MS-SCMR 第 35.0 版、2025-08-11](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-scmr/) の [2.2.31](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-scmr/1ac2684a-ea98-420c-ac33-7441af91282e) に従い、それぞれ `0x17` と `0x14` とした。標準の計画済み・計画外、または独自区分のいずれか一つと、大分類・小分類を検査する。コメントは終端込みで 128 未満。A 版も CP932 から変換後の UTF-16 単位で数える。複合フラグと A 版の境界を含め日本語版の実測が必要。

セッションの仲介側で権限、区分、文字列と長さを再検査する。選択したサービスの停止要求にハンドラーが成功を返した時に System へ 1 件記録する。停止完了は別に状態照会で確かめる。独自ソース名 `InchikiBox SCM`、情報イベント `0x60000001`、挿入文字列にサービス名とコメント、添付データに理由 4 バイトを置いた。Windows のイベント番号・メッセージとの一致、永続化、他マシンの制御は対象外。

### イベントログの通知と待機済みのスレッド

Windows 11 の [NotifyChangeEventLog](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-notifychangeeventlog)、[PulseEvent](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-pulseevent)、[WaitForMultipleObjects](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects) に基づく。記録が確定した時点で待機中のスレッドだけを対象にする。通知を待つ場合は待機の開始と発行の順序が重要で、発行後のポーリングでは取りこぼす。カーネル APC による待ちの一時中断は再現していない。

仲介側は読み手と同じプロセスが変更権限を持つイベントへの参照を保持する。対象ごとの重複登録は一つにまとめ、1 セッションにつき最大 64 組。ログを閉じるかプロセスが切断されると参照を解放する。記録の検査に失敗した時や他のログへの追加では通知しない。手動リセットでは即時に進める全員を、自動リセットでは一人を解放する。待機パケットがあれば先に処理する。待機者の選択順は Windows と未比較。

一つのスレッドが動作中でも、他スレッドが先に登録した待機を仲介側で完了できる。全条件待ちは他の条件も成立した場合だけオブジェクトを消費する。完了済みの結果を各待機に残し、次の照会で返す。後続の APC やメッセージが先に配達されても、確定した結果を捨てたりセマフォを二度消費したりしない。

### 正規化の途中で必要になる領域

Windows 11 向け [NormalizeString](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-normalizestring) と [Unicode 17.0.0 UAX #15 改訂 57](https://www.unicode.org/reports/tr15/tr15-57.html) を参照。成功時の正規化結果、書き込みの途中で尽きる UTF-16 領域、戻り値で示される再試行の目安を別々に検査する。短い出力の途中経過は下記の参照試験で観測した範囲に限る。

例えば `ê` の後ろに U+0323 が来ると、クラスの並べ替えで先に `ẹ` ができ、元の山形記号を合成し直して `ệ` になる。この途中で 1 単位余分に使うため、容量 1 の場合に見える文字は `ẹ`。容量 2 で成功すると返す長さは 1 で、2 単位目には U+0302 が残る。合成時に元の入力位置が逆転した箇所を保持し、元の順序なら作業領域を追加しない。再試行時はサロゲート対の途中で入力を分割しない。全ての複合列や互換分解で同じ領域を使用するかは未確認。

### 自作サービスの表示名と起動方法の変更

Windows 11 の [ChangeServiceConfigW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-changeserviceconfigw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-changeserviceconfiga)、[CreateServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew)、[構成の読み取り](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-query_service_configw)、[エラーの一覧](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--1000-1299-) を参照した。

`SERVICE_CHANGE_CONFIG` を持つセッション内の制御側から、登録済みの単独プロセスに対して自動、手動、無効、現在値の維持を選べる。表示名は既存の上限 63 UTF-16 単位で CP932 と W 版に対応する。空の名前、制御文字、サロゲート、間接リソース参照は扱わない。別の保存済みサービスのキーや表示名と衝突した場合は 1078。表示名と起動設定をどちらも検証してから保存する。ハンドルとキーは維持し、表示名の逆引きは即時更新する。実行中のプロセスは変更後も停止要求を処理できる。無効にしたサービスは停止後の開始に 1058 を返し、自動起動の対象からも外す。

起動イメージ、グループ、依存関係、アカウント、エラー制御の切り替えは未対応。渡された未対応のポインターは読まずに 50 を返す。種類は単独プロセス、エラー制御は通常の指定と現在値維持に限る。共有サービス、装置、読み取り専用の別サービスや自動起動クライアントには更新権限を追加していない。保存領域の承認済みイメージに結びつくサービスは自動のままに限定し、再起動時の内容照合を維持する。

### 依存元のサービスを列挙する

Windows 11 の [EnumDependentServicesW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-enumdependentservicesw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-enumdependentservicesa)、[ENUM_SERVICE_STATUSW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-enum_service_statusw) に従い、制御側で `SERVICE_ENUMERATE_DEPENDENTS` を求める。この権限だけでは状態を直接照会できない。保存済みサービスの MULTI_SZ は起動時の確認と同じ境界検査で走査し、サービスキーを照合する。制御側が状態を読めないサービスは結果から除く。

起動時に登録された共有サービスは互いに依存せず、これらに依存する単独プロセスのジョブは一つまで。実際の起動順を逆に並べる場合も結果は最大 1 件。一般の依存グラフ、グループ依存と多数のサービスの停止順序は未検証。両 64 ビット版で状態行は 48 バイト。文字列のアドレスは読み手のメモリ内で作る。容量不足の 234 では必要なバイト数を返し、成功時は必要量の出力先を維持する。

### 空白による折り返しの測定

Windows 11 の [DrawTextExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtextexw)、[GetTextExtentPoint32W](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentpoint32w) に基づき、空白の前後を 1 画素ずつ変える。各メモリ DC で同じ単語と空白を実測し、その幅を基準にする。フォント差が混ざりやすい既存の `txwrap` と `txwords` は別に保持する。

### 作業記録の表示と保存

Windows 11 Win32 の [ReadEventLogW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readeventlogw)、[NotifyChangeEventLog](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-notifychangeeventlog)、[MsgWaitForMultipleObjectsEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex) を使う。入力側は `ReportEventW` の成功後に同一セッションの自動リセットイベントにも信号を送る。履歴側が描画していて一時的な通知を取りこぼしても、その後で未処理の変更を確認できるようにした。待機対象は終了、更新、窓メッセージ。定期ポーリングは行わない。複数回の通知がまとまったときも、保持中の範囲を読み出し、レコード長、ソース、ID、種類、挿入文字列を検査して番号順に表示する。

保存は明示操作に限定する。ゲスト内で UTF-16LE の表を作り、一時ファイルへの書き込み長、フラッシュ、クローズを確認後に置換する。開くときは BOM、見出し、行長、番号の範囲と単調増加、種類、改行、末尾までを別の配列で確認してから表示を切り替える。保存中のファイルと今回のログは独立している。入力対象は単一行かつサロゲートを含まない短文。OS 全体の永続ログ、複数の保存世代、電源断時の耐久性は未実装。

### 行頭の空白と単語の境界

`DT_WORDBREAK` で区切りが 2 個続き、先の空白が幅を超えた場合はその 1 個を消費する。次の行の先頭が空白でも折り返し候補に含める。次の単語まで収まらなければ空白だけの行になる。`next` は少なくとも 1 文字分進む。参照根拠は前節の Windows 11 [DrawTextExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawtextexw) と同一 PE での幅の境界測定。`txmaxwrap` では使用中のフォントで各単語を測り、最大幅との差を調べる。

### ファイル末尾での完了通知

Windows 11 の [ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[ファイル終端の判定](https://learn.microsoft.com/en-us/windows/win32/fileio/testing-for-the-end-of-a-file)、[NtReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-ntreadfile)、[OVERLAPPED](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-overlapped) に沿って、開始時に既に終端と分かる場合と保留後に完了する場合を区別する。元の 3 本は完了後の記録を検査するため、保留を経たかどうかはその記録だけから決められない。

`ioeofstate` は毎回別の空ファイルを作り、非同期 NT、非同期 Win32、同期ハンドルと OVERLAPPED を用いた Win32 を各 2 回測る。ファイル終端とそれより後ろで、最初の戻り値、待機後の結果、書き換えた領域、イベント、呼び出しスレッドへの通知、位置、サイズを区別する。保留なら完了を待ってから領域に触れる。通知関数も自作 PE 内のものだけを使う。

### サービス状態の変更通知

Windows 11 Win32 の [NotifyServiceStatusChangeW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-notifyservicestatuschangew)、[同 A 版](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-notifyservicestatuschangea)、[SERVICE_NOTIFY_2W](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_notify_2w)、[SERVICE_STATUS_PROCESS](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status_process) が対象。通知バッファは Win64 の 80 バイト。版、関数、利用者の文脈、パディングを保持して、オフセット 24、28、64、72 に通知の結果を書き込む。呼び出し時の返り値は Win32 エラーコード。

制御側プロセスに限り `SERVICE_QUERY_STATUS` のあるサービスハンドルで状態の変化を 1 件ずつ購読する。仲介側はハンドルの所有者と有効世代を照合する。最初に条件を満たした時点の状態と順番を残し、同じ状態のまま続けて購読しても二度目は次の遷移を待つ。通常の状態 7 種、削除保留、共有プロセスの PID を扱う。購読中のハンドルを閉じるか登録スレッドが終了すると未配達分を解放する。

ゲスト側でコールバック先、構造体のアドレス、スレッドと APC の空き枠を管理する。待機中に対象の状態が発生したら仲介側が待機処理を一旦戻す。コールバックは登録スレッドが通知を受け取れる待機に入ったときに限り、既存の Windows x64 または ARM64 の呼出規約で実行する。待機と同時にオブジェクトの取得が確定した場合は、取得結果を保持する。通知のための常駐ポーリングは起動しない。

管理ハンドルでの購読には `SC_MANAGER_ENUMERATE_SERVICE` が必要。仲介側で登録を確定した時と、削除保留のサービスが停止して最後のハンドルも閉じた時に、そのサービスの状態を照会できるかを検査する。自作 MSI では登録とファイル群の確定まで名前を通知しない。予約時や待機のたびに照会すると、サービスのアクセス監査に余分な記録が生じるため、権限確認は条件に合う変更時に限る。

[通知構造体 A 版](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_notify_2a) と W 版に従い、作成時は名前の先頭に `/` を追加する。ゲスト側で CP932 または UTF-16LE の二重終端リストを作り、受信側が `LocalFree` で解放する。現状は管理側の購読 1 件につき最初の 1 名、最大 63 UTF-16 コード単位。複数名の一括配送、ドライバー、遠隔のサービスマネージャーは対象外。重複登録はこの実装では 1242 を返す。拒否時の細かなエラー値と配達直前の競合には実 Windows での比較が必要。

### プロセスの既定スレッドプール

2026-12-30 に Windows 11 向け Win32 の [スレッドプール](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-pools)、[旧方式の作業依頼](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-queueuserworkitem)、[単発依頼](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-trysubmitthreadpoolcallback)、[作成](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-createthreadpoolwork)、[投入](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-submitthreadpoolwork)、[待機と取消](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-waitforthreadpoolworkcallbacks)、[閉鎖](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-closethreadpoolwork) を確認。

`QueueUserWorkItem` の引数は利用者の値 1 個、`TrySubmitThreadpoolCallback` は実行中のインスタンスと利用者の値、`SubmitThreadpoolWork` はこれに作業オブジェクトを加えた 3 個。ゲストの x64 と ARM64 それぞれのレジスターに渡す。ゲストのポインターを Linux スレッドで呼び出す経路はない。既存のプロセス内上限の範囲で、最初の投入時にスタック、TEB、TLS を持つスレッドを用意する。後続の仕事で DLL のスレッド開始通知を重複させない。待機中は実行順の選択から外して CPU を使わず、最後の利用者スレッド終了を妨げない。

作業の待機者は [DisassociateCurrentThreadFromCallback](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-disassociatecurrentthreadfromcallback) で実行中の 1 件を待たずに済む。物理的な解放は終了まで繰り延べる。待機時の取消は未割当ての対象だけをキューから除き、ほかの仕事の順序を保つ。終了時の [クリティカルセクションの解放](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-leavecriticalsectionwhencallbackreturns)、[ミューテックスの解放](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-releasemutexwhencallbackreturns)、[セマフォの加算](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-releasesemaphorewhencallbackreturns)、[イベント設定](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-seteventwhencallbackreturns) は既存の所有権検査を通す。各種類につき 1 件で、種類間の厳密な順序は未照合。

現状は既定環境に限定する。作業スレッドは最大 2 本、待ち行列は 64 件、同時に保持できる作業オブジェクトは 16 個。無限の待機や実機の同時実行数を再現する保証はない。利用者によるスレッド数指定、偽装トークンの移譲、独自のコールバック環境は拒否する。戻り値のない操作の上限超過、無効な実行中インスタンスや自身の終了待ちは診断停止。

### スレッドプールのタイマー

Windows 11 Win32 の [CreateThreadpoolTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-createthreadpooltimer)、[SetThreadpoolTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpooltimer)、[SetThreadpoolTimerEx](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpooltimerex)、[設定状態](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-isthreadpooltimerset)、[完了待機](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-waitforthreadpooltimercallbacks)、[閉鎖](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-closethreadpooltimer) を 2026-12-30 に確認。

単発の発火後も最後の設定が有効なら設定照会は真になる。期限を指定するポインターが NULL の時は今後の投入を停止し、指す値が 0 の時は即時実行する。停止と未開始のコールバックの取消を別に扱う。相対時刻、設定時の UTC に基づく絶対時刻に対応し、遅延許容幅の範囲で追加の遅延を 0 とした。周期は前の期限から再計算する。スレッドに対応する APC の集約規則は適用しない。

プロセス内で最も近い期限だけを既存の時計待機に加える。アイドル時に繰り返しクロックを照会する処理やタイマー専用のスレッドは不要。前面の処理だけが動くときにも、命令の実行区切りで期限を確認する。オブジェクト枠と作業スレッドは既定のプールで共用する。期限は仲介側のチャネルに登録する。全 8 スレッドの待機中も配送可能だが、2 本の作業スレッドが共に処理中なら実行開始は遅れる。サスペンドや時計補正、競合時の Ex 版戻り値の厳密な一致は未検証。

### スレッドプールの待機登録と取消

Windows 11 Win32 の [作成](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-createthreadpoolwait)、[登録](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpoolwait)、[再登録時の結果](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpoolwaitex)、[完了待機](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-waitforthreadpoolwaitcallbacks)、[閉鎖](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-closethreadpoolwait) を 2026-12-30 に確認。

- イベント、セマフォ、待機可能タイマーへの 1 回の登録で、信号と期限のどちらか一方を確定する。自動リセットとセマフォは信号を 1 回分消費する。期限を過ぎた登録は次の信号を消費しない。再登録前の通知はその時点の結果を保つ。
- 仲介側が通信路ごとに待機権限と種別を確認し、オブジェクトへの参照を保持する。関数、引数、ゲスト内の待機オブジェクトは実行側だけが持つ。第 4 引数の結果は x64 の R9、ARM64 の W3 で渡す。通常の待機枠を消費せずに仲介側で期限を比較し、処理の投入後に通常の待機を再評価する。
- 取消を伴う完了待機では未開始の処理と将来の登録を解除する。タイマーの設定照会と Ex 版の戻り値は下記の比較結果を採用。イベント待機の登録解除も別の自作 PE で測る。ミューテックス、ファイル、プロセスやスレッドへの登録、例外を含む不正引数の厳密な挙動、同時刻の順序は未対応。未対応の種別を渡すと診断して停止する。

### 2 つの PE にまたがる日本語入力の計測

`tools/profile --worklog` では既存の測定用 Linux プログラムがローカルの表示接続を使用する。役割 1 は最初のセッションで x64、次のセッションで ARM64。役割 2 はそれぞれ反対の ISA。F2、本文 8 文字と Enter を 1 組とし、2 セッションでは両方に送信してから読み取り順を交互にする。送信側の「直前の記録」と受信側の最新行で「東」と「雨」の画素、種類の色を検査する。更新のたびに値を変えて、直前のフレームを受け取った時点で計測を終えないようにした。

セッションごとに逆の順で入力し、別の保存先とスコープを使用する。再接続時も 32 件目の表示を照合。再接続の時間を測った後で保存し、`build/dirunit` により 17～32 件目の連番、種別、本文、UTF-16LE の BOM、タブと CRLF を全バイト照合する。計測対象はローカルの表示経路。WAN や RDP クライアントでの応答、顧客ごとの隔離の証明、Kubernetes での上限は別の評価を要する。

### RegisterWaitForSingleObject の登録寿命

2026-12-30 に Win32 の [通常登録](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-registerwaitforsingleobject)、[ハンドルを返す Ex 版](https://learn.microsoft.com/en-us/windows/win32/sync/registerwaitforsingleobjectex)、[コールバックの引数](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/legacy/ms687066%28v%3Dvs.85%29)、[解除](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-unregisterwait)、[完了待機を伴う解除](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-unregisterwaitex) を確認。対象は Windows 11、引数の定義には旧 API の公開資料も参照。

既定の作業スレッドを再利用し、第 1 引数にコンテキスト、第 2 引数に時間切れを示す BOOLEAN を渡す。通常登録では通知を回収してから前回と同じ間隔で再登録する。回収中に信号状態が続くと同じ登録だけを繰り返し読むため、再登録はその回の通知をすべて読んだ後に行う。`WT_EXECUTEONLYONCE` は再登録を行わず、明示的な解除まで登録ハンドルを保持する。

同期解除は関連する処理がすべて戻った時点で呼び出し元に成功を返す。非同期解除時の実行中、投入済みの処理は残り、この場合は `ERROR_IO_PENDING` を返す。完了通知に指定されたイベントの種別と変更権限を先に仲介側で検査する。登録されたオブジェクトの残数がゼロになった時にだけ通知する。呼び出し元は通知までイベントを閉じない。待機専用スレッドでの実行とトークン継承は未対応。常に信号状態の対象や 0 ミリ秒での反復は有限キューを使い切る場合があり、上限到達時は診断して停止する。

### 導入前の機能とコンポーネントの選択

2026-12-30 に Windows 11 の Windows Installer 5.0 向け [MsiSetInstallLevel](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetinstalllevel)、[MsiSetFeatureStateW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeaturestatew)、[Feature](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[Condition](https://learn.microsoft.com/en-us/windows/win32/msi/condition-table)、[FeatureComponents](https://learn.microsoft.com/en-us/windows/win32/msi/featurecomponents-table)、[CostFinalize](https://learn.microsoft.com/en-us/windows/win32/msi/costfinalize-action)、[InstallValidate](https://learn.microsoft.com/en-us/windows/win32/msi/installvalidate-action) を確認。

- 新規導入の CostFinalize で条件適用後の各機能のレベル、自身から親への経路、有効な部品を保存。数値のしきい値は 1～32767。0 または負数を API に渡した時は同じしきい値で選び直す。レベル 0 の機能を選択で有効化しない。
- `MsiSetFeatureStateW/A` はローカルへの導入と除外を子孫にも反映し、すべての関連をたどって部品を選び直す。共有部品は他の選択が残れば維持。条件不成立の部品を含めず、入力検査の完了前に状態を書き換えない。データベースの元の行や別セッションの選択は変更しない。
- 制限付きのパッケージや照会用の媒体で計算しても導入権限は得られない。サービスでは InstallValidate 直前に選択を固定し、後続の即時処理や遅延処理で選択の整合性を崩さない。保守モード、アドバタイズ、ソースからの実行、任意の機能属性、エラー詳細の厳密な一致は対象外。

### 即時実行 DLL による選択と保存済み製品の読み戻し

2026-12-30 に Windows Installer 5.0 の [Type 1](https://learn.microsoft.com/en-us/windows/win32/msi/custom-action-type-1)、[Binary](https://learn.microsoft.com/en-us/windows/win32/msi/binary-table)、[MsiGetComponentStateW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetcomponentstatew)、[RemoveFile](https://learn.microsoft.com/en-us/windows/win32/msi/removefile-table)、[RemoveFolders](https://learn.microsoft.com/en-us/windows/win32/msi/removefolders-action)、[RemoveShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/removeshortcuts-action)、[RemoveEnvironmentStrings](https://learn.microsoft.com/en-us/windows/win32/msi/removeenvironmentstrings-action)、[MsiOpenProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenproductw) を確認。

- 自作 DLL は CostFinalize 後の借用ハンドルで機能を選び直す。未導入の機能を明示的に除外すると機能の要求は ABSENT、未導入のままの部品は UNKNOWN とする。後者は [Server 2025 x64 での観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52788613378/job/163395718072) に合わせた。
- 共有部品を差し引いた除外対象は内部で別に保持する。削除の指定や所有者を検査し、未対応の変更は公開前に拒否する。既存製品の削除、修復や更新は対象外。
- 新規導入した製品の 32 KiB 以下の保存媒体も、大きな媒体と同じ Binary と Icon の列型・名前・存在マーカーを確認する。小さい媒体は全表を検証し、大きな媒体は利用する表を順に検証する。製品を閉じた後も開いているデータベースとビューが参照を保つ。保存済み製品の Binary、Icon、_Streams を使うビューは 50 で拒否。これはこの実装の制約で、Windows との一致を主張しない。

### 機能名と説明の照会

2026-12-30。Windows Installer 5.0 の [MsiGetFeatureInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureinfow)、[ANSI 版](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureinfoa)、[Feature 表](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table) を確認。公開番号は自作照合用 PE の [測定記録](../tests/msiplanslots/observed.txt) に基づく。

`MsiOpenProduct` で開いた保存済み製品、またはパッケージのセッションで、同じハンドルが所有する検証済みの表を引く。外部媒体と大容量キャッシュの遅延読み出し先を分け、データベースや閉じたハンドルを拒否する。機能の有無は選択結果に依存しない。名前と説明は独立した長さを持ち、片方の領域が不足しても他方を確認する。長さは終端を除く UTF-16 の単位数、または CP932 のバイト数。バッファと長さの組を検査してから出力する。遅延実行する DLL には照会を許可しない。

属性値の変換、短い領域への書き込みと選択計算前の振る舞いは自作 PE で個別に観測する。日本語以外の ANSI コードページ、外部の翻訳ファイル、変換パッケージの適用は対象外。

### タイマーキューの寿命と削除完了

2026-12-30 に Windows 11 向けの Win32 [CreateTimerQueue](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-createtimerqueue)、[CreateTimerQueueTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-createtimerqueuetimer)、[ChangeTimerQueueTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-changetimerqueuetimer)、[DeleteTimerQueueTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-deletetimerqueuetimer)、[DeleteTimerQueue](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-deletetimerqueue)、[DeleteTimerQueueEx](https://learn.microsoft.com/en-us/windows/win32/api/threadpoollegacyapiset/nf-threadpoollegacyapiset-deletetimerqueueex) を確認。

- プロセスに既定のキュー 1 個、明示作成は最大 16 個。タイマーは作業・待機と共通の 16 枠を使う。最初の期限を仲介側に伝え、期限ごとにゲスト用スレッドを再利用して第 1 引数にコンテキスト、第 2 引数に TRUE を渡す。周期は相対ミリ秒で受け取り、前回の期限を基点に更新する。
- キューとタイマーを組で照合する。通知先を指定した削除要求は、そのプロセスのイベントと変更権限を仲介側で検査する。完了通知までイベントを開いておく。個別削除が既に進んでいるタイマーも、最後のコールバックが返るまでキューへの参照を保つ。
- 自身を待つ削除を拒否する。タイマースレッド上での APC、トークンの引継ぎ、独自のワーカー数指定は未対応。期限切れの単発タイマーを再設定する要求も 87 で拒否し、このエラー値の Windows との一致は未検証。

### 親子の起動順と比較用ファイルの後始末

- 仲介側が起動を拒否して先に終了する順序もある。子は親の生存確認とダンプ抑止を終えるまで診断を書かず、引き継いだ標準入出力を閉じてから専用の通信路で初期化する。親側の保存領域の照合は残す。
- 機能情報の比較用 PE は、作成時のファイル終了、MSI ハンドル終了、COM 終了後の試験ファイル削除を分ける。最後の二つのハンドル・ファイル操作は戻り値または最終エラーも残す。後始末に失敗した場合の出力は `failed-trace` とし、独立な比較を続けた後でジョブを失敗させる。

### アプリが作るアイコン

Windows 11 のデスクトップ API、x64 と ARM64 の 64 ビット構造体を対象にした。2026-12-30 に Microsoft Learn の以下の仕様を確認。

- [CreateIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createicon) と [CreateBitmap](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createbitmap) の入力は各行を 16 ビット境界にそろえる。1 ビット時の先頭画素は最上位ビット。AND と XOR の 4 通りを試験する。
- [ICONINFO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-iconinfo) はゲスト側で 32 バイト。白黒では上半分が AND、下半分が XOR。[CreateIconIndirect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createiconindirect) と [CopyIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-copyicon) は画素を複製する。[GetIconInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-geticoninfo) が返すビットマップの所有者はアプリ。`DeleteObject` と [DestroyIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroyicon) を区別し、割り当て途中で失敗した場合は出力を更新せずに枠を戻す。
- [DrawIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawicon) はこの仮想画面の標準寸法を使う。[DrawIconEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawiconex) はマスクのみ、画像のみ、両方を分ける。32 ビット画像に非零のアルファ値がある場合は合成時にマスクを無視する。描画には既存の DC の可視範囲と命令予算を適用する。
- 1 プロセス 16 個、各辺 64 画素以下の自作の静止画像。画素形式は 1、24、32 ビットの 1 プレーン。カーソル、共有ハンドル、パレット、反転レイアウト、アニメーションは対象外。各形式の実機との一致は個別に評価する。

### 読み取り専用 MSI の比較と後始末

[制限付き MsiOpenPackageExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiopenpackageexw) の `MSIOPENPACKAGEFLAGS_IGNOREMACHINESTATE` を使う。Windows 11 用 Win32 API 資料を 2026-12-30 に確認した。[DeleteFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-deletefilew) の失敗と [エラー 32](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-) だけでは、どのハンドルが残ったかまでは分からない。

比較用の 3 本は照会とハンドル終了までを担当し、Windows 側の親がプロセス終了後に専用の一時ディレクトリを検査する。残るものは埋め込んだ MSI 一つに限る。名前、通常ファイルであること、CPU 別の `PACKAGES.sha256` を照合し、削除と空の確認に失敗しても試験を落とす。Linux 側は実行ごとに破棄する専用ボリューム。パス解決とパッケージを開く処理を別々に記録する。`tools/author-msi --feature-table` は同じ機能名と属性を持つ小さな媒体を自作し、サービスとキャビネットを含む `--feature-labels` との切り分けに使う。

### プロセスごとに使わない作業領域の解放

2026-12-30 に [Clang 18.1.8 の section 指定](https://releases.llvm.org/18.1.8/tools/clang/docs/LanguageExtensions.html#specifying-section-names-for-global-objects-pragma-clang-section)、[LLD の区間記号](https://lld.llvm.org/ELF/start-stop-gc.html)、[Linux 6.8 の補助ベクトル](https://github.com/torvalds/linux/blob/v6.8/include/uapi/linux/auxvec.h)、[AT_PAGESZ](https://man7.org/linux/man-pages/man3/getauxval.3.html)、[munmap(2)](https://man7.org/linux/man-pages/man2/munmap.2.html) を確認。実際のビルドは Ubuntu Clang / LLD 18.1.3。

- 仲介側のウィンドウ、イベント記録などのゼロ初期化領域を `ib_station`、命令実行や Win32 の作業領域を `ib_guest` に集める。プロセスを分けた後に、それぞれ相手専用の区間を解放する。共用する通信バッファ、起動情報、障害時に参照する命令位置と ISA は両方に残す。新しく静的領域を追加するときは初期化時と終了時を含め、参照する側を確認する。
- 実行時のページサイズは環境変数の消去前に Linux から取得する。4、16、64 KiB に限り、開始位置を切り上げ、終端を切り下げる。区間の端にほかのデータを含むページがあれば残す。解放に失敗した場合は起動を止める。ゲストのページ幅、システムコールの許可範囲、アドレス空間と CPU の上限は変えない。
- `HICON` の画像とマスクは生成時に既存のプロセス内の画素領域から確保する。使用中の DIB、アイコン、転送領域を重ねない。アイコン自体の画素へのゲストアドレスは発行しない。空きが足りなければ割り当てを拒否し、破棄した範囲は再利用する。

### MSI の機能名を二つの経路で照合する

Windows Installer 5.0 の [Feature 表](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table) と [MsiGetFeatureInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureinfow) を 2026-12-30 に再確認した。ローカルを優先する設定は表では 0、API の戻り値では 1。ほかの指定があっても既定の優先先がローカルなら、このビットを立てる。表の 8 に対して 17 が返ることを Windows Server 2025 x64 で観測した。未観測のフラグの組み合わせは別途比較する。

- 読み取り専用の [MsiOpenDatabaseW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiopendatabasew) と [MsiDatabaseOpenViewW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msidatabaseopenvieww) で親機能のタイトルと属性を調べ、全ハンドルを閉じてからパッケージを開く。先頭 9 項目はデータベースの戻り値 5 件、タイトルの長さと UTF-16 の 2 語、属性の生値。後続 86 項目が従来の機能情報の照会。失敗時にも途中までの記録と失敗箇所を残す。
- 比較用の 2 媒体では親を子より先に定義する。生成した表の各列を、整数と文字列 ID で表現した主キー順に並べる。複合キーの全列を比較し、重複は生成時に拒否する。比較条件をそろえるための処置で、以前の失敗の原因は未確定。媒体の改訂に伴って PackageCode を変更し、以前の割り当てのままでは導入できないことも試験する。

### 半透明アイコンと画素の観測

2026-12-30 に Windows 11 向け [CreateIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createicon)、[CreateIconIndirect](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createiconindirect)、[GetIconInfo](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-geticoninfo)、[DrawIconEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawiconex) を確認。元の BGRA 入力をそのまま保持し、アルファ付きの合成時だけ色ごとに不透明度を掛けてから背景と合成する。`DI_IMAGE` とアイコン情報の取得では合成前の画像を使う。

`iconplanes` は 24 ビットと全画素のアルファが 0 の 32 ビットで、直接生成、ビットマップ経由、情報取得後の再生成の差を記録。`iconcoverage` は 0、1、64、127、128、160、254、255 の 8 段階を上下方向も異なる 2 種類の DIB に描く。32 ビットの場合は出力の上位 8 ビットも比較する。

### ゼロ初期化領域の計測

`tools/nls-bss` は既存の LLVM 18.1.3 の `llvm-readelf -W -S` 出力から `.bss`、`ib_station`、`ib_guest` の NOBITS 領域だけを足す。セクション番号の桁数に依存しない。重複、欠落、サイズや属性の異常はエラー。リンカーの `.relro_padding` はこの計測に含めないため、`llvm-size` の集計とは区別する。`tools/nls-usage` の比較では制御用の追加バッファが `ib_guest` に配置される。表示用の静的サイズと、実際に触ったページによるピーク常駐量は別に記録する。

### 通知領域を所有する窓とシェルの境界

2026-12-30 に Windows 11 デスクトップ向け [Shell_NotifyIconW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw)、[NOTIFYICONDATAW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw)、[ANSI 版](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataa)、[Shell_NotifyIconGetRect](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyicongetrect)、[NOTIFYICONIDENTIFIER](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyiconidentifier) を確認した。

- x64 と ARM64 のゲスト内で 976 バイトの W、528 バイトの A、40 バイトの識別構造体を個別に読む。対象は HWND と数値 ID の組。登録、変更、削除、バージョン指定、表示矩形の問い合わせを実装。UTF-16 と CP932 のラベルは最大 127 符号単位。旧サイズの構造と GUID はエラーにする。通知と `NIM_SETFOCUS` の範囲は後述する。
- 画像の縮小・合成はワーカーが行う。仲介側に渡すのは通常時とホバー時の各 16 × 16 RGB、ラベル、通知の文字列と制御値のみ。画像ハンドルを他プロセスで解決しない。仲介側は接続元の窓と ID を照合し、要求長、メッセージ番号、状態ビットを検証する。所有者ごとに 2 枠まで。非表示中も枠は保持し、窓破棄またはプロセス終了時に解放する。転送量と再合成は既存の予算に算入する。
- マウスの通知は所有者のメッセージキューへ送る。既定形式では ID とメッセージを別々に、版 4 では座標と ID・イベントの組を渡す。連続移動をまとめ、ドラッグ先の別アイコンを押したことにはしない。切断は押下を取り消す。欠落した通知の再送、ダブルクリック、表示倍率別の寸法や Windows とのイベント順序の照合は未対応。

### アイコンの色変換と MSI の列の長さ

- 上記の描画 API と同じ版を対象とする。Windows の 32 ビット表示で 24 ビットの直接生成、デバイス依存ビットマップ、DIB からの間接生成を区別する。生の 24 ビット入力では AND マスクの効果だけが残る。半透明の画素では元色とアルファの積を 255 で割った余りを捨てた後、背景との合成に進む。`icontransfer` でコピーした HICON の取得画像も別の DC に転送して比較する。表示形式の異なるデバイスには未検証。
- 2026-12-30 に Windows 11 の Windows Installer 向け [Feature 表](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[MsiGetFeatureInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureinfow)、[MsiRecordGetStringW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecordgetstringw)、[MsiRecordDataSize](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msirecorddatasize) を確認した。表の `UIDisallowAbsent` は照会用の属性ビットから外し、`NoUnsupportedAdvertise` は値 32 に対応させる。選択処理用の表は変更しない。
- `msipooltext` は CP932 の媒体で「メモ」と「日本語メモ」を読み、列のサイズ、戻り値、出力の長さ、最初の NUL と書き換え位置を測る。その後、同じレコードへ直接 UTF-16 で代入し、同じ値を照会する。両者の長さが等しいかを試験するため、媒体側の長さを一律にバイト数へ置き換えない。データベースは読み取り専用で開き、アクションは実行しない。

### 通知アイコンの選択とフォーカスの返却

Windows 11 向けに 2026-12-30 に [タスクバーの操作](https://support.microsoft.com/en-us/accessibility/windows/navigate-and-explore-the-windows-taskbar)、[Shell_NotifyIconW の通知](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw)、[NOTIFYICONDATAW の引数](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw) を再確認。前節で未対応だったキーボード選択と `NIM_SETFOCUS` の一部を実装した。

- RDP の Win＋B またはブラウザーの「通知領域」で、表示中かつコールバックを持つアイコンを選ぶ。アイコンの収納メニューはまだないので、右端から開始する。左右キーで循環し、Home と End は左右の端へ移動する。選択中に入力された文字や修飾キーを他の窓へ配送しない。入力先の窓そのものは切り替えない。
- 版 3 と 4 は Enter と Space で `NIN_KEYSELECT`、Shift＋F10 で `WM_CONTEXTMENU` を送る。版 4 の選択座標はアイコンの左上。コンテキストメニューの座標は仕様で未定義のため同じ位置を使う。旧形式は右ボタンの押下、解放の 2 件分を確保できる場合だけ配送する。実際の Windows での合成順や座標は未照合。
- フォーカスの返却は直前に操作された窓と番号の組に 1 回だけ許可する。選択の取り消し、別操作、切断、非表示、削除、窓破棄で取り消す。この条件は互換環境の入力制約。表示の変更を伴わないときにフレームを追加送信しない。

### インストーラーの文字列プールと画面の色形式

2026-12-30、前記の Windows Installer の 3 API を同じ PE で追加照合した。CP932 データベースの文字列を取り出すと、終端を除く元のバイト数が W 版にも残る。`MsiRecordSetStringW` で値を入れ直すと、この値は UTF-16 の長さに戻る。`Feature` 表の属性 4 は照会時に既定のローカル指定と同時に出ることも確認した。

- `MsiData` に文字列プールのコードページを記録する。デコード後に元のバイト数を復元できることを、現在の対応表の全 2 バイト入力で検査する。ASCII や半角カナを一律に 2 倍しない。実際の配列要素数を参照と複製の上限に使い、呼び出し元への長さ報告とバッファー不足判定は独立させる。余る領域は次の文字列を取り込まずゼロで埋める。末尾の各値まで Windows と一致するかは未確認。
- 製品キャッシュ、部分読み込み、通常のデータベースの経路を含む。UTF-8 の媒体、言語別の A 版、他のプロパティ API に同じ長さ規則が適用されるかは別に比較する。
- 同日確認した Windows 11 向け [CreateBitmap](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createbitmap)、[CreateCompatibleDC](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createcompatibledc)、[SelectObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-selectobject) に従い、単色を除く DDB は既定表示の 32 ビットに合わせる。形式が合わないときは選択を変更しない。DIB の色深度は独立に扱う。

### 仮想デバイスの同期 I/O と明示イベント

Windows 11 26H2 の x64 と ARM64 を対象に 2026-12-30 に [NtDeviceIoControlFile](https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntdeviceiocontrolfile)、WDK の [ZwReadFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwreadfile)、[ZwWriteFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwwritefile)、[DeviceIoControl](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-deviceiocontrol) を確認した。

- 同期で開いた自作装置の `NtReadFile`、`NtWriteFile`、`NtDeviceIoControlFile` にイベントを指定できる。オフセット上位 32 ビットとは別に要求時のイベント番号を送り、返信では同じ欄を通常の完了通知で上書きする。仲介側は通常のファイル転送と同じ検査で、要求元のイベント種別と変更権限を確認する。
- キューに入る前の拒否ではイベント、`IO_STATUS_BLOCK` とファイル位置を維持する。受理時にイベントをリセットし、ドライバーの完了結果と長さを検査してから、エラー完了も含めてイベントを通知する。完了まで発行元の 1 チャネルは次の要求に進めず、SYS 側へイベントやホストのポインターは渡らない。
- 閉鎖済み、種別違いはこの実装では `STATUS_INVALID_HANDLE`、変更権限不足は `STATUS_ACCESS_DENIED` とした。Windows のエラー時の通知順、ハンドル種別ごとの厳密な NTSTATUS は未照合。保留するドライバー、装置の非同期オープン、APC、実機割り込み、DMA は対象外。

### 24 ビット画像を複製した後の描画

2026-12-30 に Windows 11 用の [CopyIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-copyicon) と上記の GetIconInfo、DrawIconEx を対象に試験。24 ビット指定で直接作ったアイコンの画像がマスクだけになった場合、複製には GetIconInfo が返すのと同じ 32 ビットの色面を持たせる。元の構造体のフラグを引き継ぐと、複製側でも半透明や反転を判別できない。通常の色面と単色の複製手順は変えない。

### DLL の公開関数を記録する領域

公開関数の序数表、名前表、アドレス表の位置は [PE 形式の Export Directory](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-edata-section-image-only) に従う従来の PE32+ 表現を維持する。2026-12-30 の変更はホスト側の索引だけに限る。従来は DLL ごとに上限まで番号を予約し、関数の少ない DLL で空きが多かった。今は DLL を使う順に連続領域へ登録し、同じ DLL の再読込時には登録済みの範囲を使う。

サービスの所有 DLL と公開先の別名を合わせて最大 3 個として予約した。例えば `NormalizeString` は Normaliz、Kernel32、KernelBase の 3 か所で見える。単体試験は初回の登録順を逆にして全公開先と個々の番号を照合する。今後の別名追加で上限を超える場合はこの試験を失敗させる。実行時も DLL ごとの上限と合計の上限を別々に検査し、超過時は DLL 番号を示して停止する。

### アプリからの日本語通知

2026-12-30 に Windows 11 デスクトップ用の [NOTIFYICONDATAW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw)、[ANSI 版](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataa)、[Shell_NotifyIconW のイベント](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyiconw) を確認した。

- `NIF_INFO` は本文 256、件名 64 の固定長配列を終端込みで検査する。W は UTF-16 の基本多言語面、A は CP932 に限定する。本文では CR、LF、CRLF を改行とする。空の本文は取消。表示用のグリフ幅から折り返し、本文は 6 行、最後に読めない文字が残る場合は末尾を 3 点で省略する。件名が空なら種別の印も描かない。
- 枠を無制限に占有できないよう、1 アイコンにつき最大 1 件、同じデスクトップ全体で最大 8 件とした。先頭を 1 件だけ表示し、待機中の更新は順番を維持する。表示中の更新は末尾に並び直す。`NIF_REALTIME` はすぐに表示できなければ破棄する。通知を消したときに次を表示し、同じ窓の終了時にはその窓の分をすべて取り除いてから次を選ぶ。
- `NIN_BALLOONSHOW` は表示開始、`NIN_BALLOONHIDE` は表示中の取消、`NIN_BALLOONTIMEOUT` は時間切れ、`NIN_BALLOONUSERCLICK` は通知内で押して同じ通知内で離した場合に送る。クリックと期限切れの後に HIDE は重ねない。押したまま取消、失効、切断を挟んだ場合は、後続の通知や下の窓を操作しない。所有者とメッセージ番号はアイコン登録時と同じ経路で照合する。
- 表示時間は仲介側が単調時計と既存の `ppoll` で管理し、待機専用スレッドを増やさない。旧版用の `uTimeout` は使わない。この試作では 10 秒固定で切断中も進む。Windows のアクセシビリティ設定、無操作時間の扱い、呼び出し間の厳密な順序は未照合。通知音と履歴は未実装。独自のバルーン画像、大きなアイコン、静穏時間を指定した通知にはエラーを返す。

### インストーラー処理中のホストスタック

`cb7f2fbd` で Linux CI の両ホストとも自作 MSI を拒否する途中でインストーラーのワーカーがシグナル 11 で終了した。`RLIMIT_AS` に達するとスタックを自動拡張できないことは [Linux man-pages の getrlimit(2)](https://man7.org/linux/man-pages/man2/getrlimit.2.html) に記載がある。今回のシグナルの直接原因をこの記録だけで断定はできない。手元ではコンパイル時の測定で、選択されなかった処理の作業領域が複数の呼び出し階層で重複することを確認した。

- `INSTALL` とアクション単体の実行は同時に選ばれない。個別アクション、原価照会、元ファイルの準備、`AppSearch` を [Clang の noinline](https://releases.llvm.org/18.1.8/tools/clang/docs/AttributeReference.html#noinline) で独立させる。局所変数の寿命を保ち、再入時に計画や編集途中のセッションを共有しない。ワーカーのアドレス空間と CPU 時間の上限は変えていない。
- ビルドは既存の Ubuntu LLVM 18.1.3。2026-12-30 確認の [Clang 18.1 系コマンドラインリファレンス](https://releases.llvm.org/18.1.8/tools/clang/docs/ClangCommandLineReference.html#cmdoption-clang-fstack-usage) に従って `-fstack-usage` の一時ファイルを検査する。`tools/msi-stack.awk` の 7 関数に合計 64 KiB の回帰判定を設定した。初期スタックの消費を抑え、各アクション固有の領域を別に使えるようにするための本実装の値。全呼び出し経路、再帰、ゲストのスタック、動的な最大使用量を示すものではない。記録の欠落、重複、動的サイズ、非数値も失敗にする。

### SIMD の整数変換とメモリ幅

Windows 11 26H2 の x64 と ARM64 を対象に、2026-12-30 に [Intel SDM Vol. 2A, 253666-093 の例外分類](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf)、[Vol. 2B, 253667-093 の各命令](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf)、[Arm Neon Intrinsics Reference ad4d77f の Narrow](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) を参照した。

- x64 は 66 0F 38 の PMOVSX/ZX 12 形式で、要素数と入力幅から 2、4、8 バイトのいずれかを読んで XMM を作る。メモリ境界での読み過ぎを防ぎ、同じレジスターの場合は上位要素から広げる。PACKUSDW、PMULDQ、PMULLD、PCMPEQQ、整数の最小・最大、PHMINPOSUW、PTEST も追加した。PTEST のみ算術フラグを更新する。この部分実装で CPUID の SSE4.1 ビットを有効にはしない。
- ARM64 は SQXTN、UQXTN、SQXTUN について 16→8、32→16、64→32 ビットのベクトル、上位半分、スカラーを扱う。符号なしの 64 ビット値は符号変換前に判定し、実際に使った要素で飽和した場合に FPSR.QC を立てる。上位半分への書き込みでは元の下位半分を残す。
- [自作の両 ISA のルーチン](../tests/lanewidth) が同じ 32 バイト入力から 23 組の 16 バイトを出力する。[外部検査](../tests/lanewidth/expected.awk) は整数積を 256 進の筆算で求める。ホスト awk の倍精度数で 64 ビットの積を丸めないためである。結果列に現れないフラグ、別名、ページ境界、予約された符号化は [命令単位の試験](../tests/lanewidth/unit.h) で扱う。

### ベクトルからの取り出しと挿入

2026-12-30 に Windows 11 26H2 の命令実行に使う [Intel SDM 2A 253666-093](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf) の EXTRACTPS・INSERTPS、[2B 253667-093](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf) の PEXTRB/D/Q、PEXTRW、PINSRB/D/Q、PINSRW、[Arm ACLE ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の要素操作を確認した。[Arm DDI0602 2025-12 の SMOV](https://support.arm.com/documentation/ddi0602/2025-12/SIMD-FP-Instructions/SMOV--Signed-move-vector-element-to-general-purpose-register-) は本文を取得できず、[命令の公開表示](https://arm.jonpalmisc.com/latest_aarch64/smov_advsimd) と Ubuntu LLVM 18.1.3 のアセンブル結果を突き合わせた。

- PEXTRW は `66 0F C5` と `66 0F 3A 15` でレジスターの向きが逆になる。前者にメモリは指定できない。整数レジスターへの抽出では上位を消し、メモリは指定幅だけ更新する。RIP 相対の基準には末尾の即値も含める。
- INSERTPS はレジスター入力なら選んだ 32 ビット、メモリなら読み取った 4 バイトをそのまま挿入した後、指定された要素をゼロにする。全要素を消す場合にも入力のアクセス検査は行う。
- ARM64 の SMOV は W 向けには 8、16 ビット、X 向けには 8、16、32 ビットの要素を符号拡張する。W 書き込み時の X 上位 32 ビットはゼロ。書き込み先が番号 31 の場合にはスタックポインターを変更しない。

### MSI のサービス起動引数

Windows 11 26H2 の Windows Installer 5.0 を対象に 2026-12-30 に Microsoft の [ServiceControl テーブル](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table)、[StartServices](https://learn.microsoft.com/en-us/windows/win32/msi/startservices-action)、[Formatted](https://learn.microsoft.com/en-us/windows/win32/msi/formatted)、[StartServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew)、[ServiceMain](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lpservice_main_functionw) を参照した。

- 明示的に起動を指定したインストールで `ServiceControl.Arguments` を扱う。元の書式にある `[~]` で分け、各要素を 1 回だけ展開する。日本語や空白はそのまま渡し、展開された文字列をコマンドとして解釈しない。実行ファイルは既存の承認と媒体内の全バイト比較で決まる。`ServiceInstall.Arguments` が指定する永続的なコマンドラインは未対応。
- 個数、UTF-16 のバイト数、終端を仲介側で再検査する。上限は既存のサービス API と同じく登録名を除いて 16 個、終端込みで合計 2,048 バイト。登録名が最初の要素になる。引数の渡し方は [単独起動](#startservice-の起動引数2026-12-30) と共通で、引数を供給する領域を分けた。
- 仲介側が承認済みの起動を開始するときだけ、照合した非公開のインストール要求の中を参照する。通常のサービス名照会、別のサービス、引数を受け取る領域が小さい場合には消費しない。対象のディスパッチャーへの受け渡し、要求の破棄、公開時に参照を消す。登録データには `ServiceControl` の引数を保存しない。
- 空要素や未対応の書式がある MSI はこの試作では拒否する。通常の `StartService` に渡す空文字列の処理は維持する。起動時の引数だけを変えて別の実行ファイルを選ぶ機能、既存サービスの上書き、待機しない制御、削除処理には広げていない。

### MSI のサービス設定を展開する範囲

Windows 11 26H2 の Windows Installer 5.0 を対象に 2026-12-30 に [ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table)、[InstallServices](https://learn.microsoft.com/en-us/windows/win32/msi/installservices-action)、[ServiceControl](https://learn.microsoft.com/en-us/windows/win32/msi/servicecontrol-table)、[CreateServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew) を確認した。読み戻しは [GetServiceDisplayNameA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-getservicedisplaynamea)、[GetServiceKeyNameW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-getservicekeynamew)、[QueryServiceConfigA](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfiga)、[QueryServiceConfig2A](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceconfig2a) を参照した。

- `ServiceInstall` の Name、DisplayName、Description と `ServiceControl` の Name をインストールセッションで展開する。登録名は元のつづりを保存し、起動先の照合には既存のサービス管理と同じく ASCII の英字に限って大文字と小文字を同一視する。表示名の列が空なら登録名を使う。
- Dependencies は元の書式だけを `[~]` で分けてから展開する。末尾には 2 個の終端を必要とする。途中の空要素、長さ超過、未対応の書式を拒否する。仲介側は重複、循環する自己参照、実際の起動条件を別に検査する。
- 元の制限を維持し、各名前と説明は UTF-16 コード単位で 63 文字分まで、依存先は 4 件、全体で終端込み 64 単位まで。角かっこ・波かっこを結果に含む名前、グループを指定する依存関係、サービスの置換、既存の説明の削除、別アカウントは未対応。Windows の文字数上限全体や全言語の大文字・小文字比較には達していない。

### コンソール実測の履歴を検査する方法

`tools/verify-records --console <40桁のコミット> <LinuxのTSV> <WindowsのTSV>` は、各行の入力から合計と 251 での剰余を再計算する。Windows の入力と対にならない乱数も対象にする。ローカル分は TSV を 1 個だけ渡す。PE は [8 本の固定ハッシュ](../tests/pe/SHA256SUMS) を両ホストで共用し、実行方式、固定入力の順と乱数の長さ、重複、測定列、組み合わせごとの件数を検査する。`tools/compare` も現行形式についてはこの検査を先に通す。

[履歴](../tests/console-history) は浅いチェックアウトでも検査できるよう完全なコミット ID と比較の種類を固定する。CI では [再検査](../tests/console-records) によって未登録の履歴や欠けた行を検出する。TSV の内部整合性を調べるものであり、実行機の物理的な証明や測定値の真正性の保証には使えない。Linux の最大 RSS は KiB、Windows のピークワーキングセットはバイトであり、別の列で示す。

### 自動開始サービスの実行ファイルと引数

Windows 11 26H2 日本語版、Windows Installer 5.0 を対象に 2026-12-30 に Microsoft の [ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table)（2021-01-07 版）、[CreateServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew) と [QUERY_SERVICE_CONFIGW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-query_service_configw)（2022-07-27 版）、[StartServiceW](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicew)（2023-02-09 版）、[GetCommandLineW](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinew)（2024-02-22 版）と [GetCommandLineA](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getcommandlinea)（2024-10-23 版）を確認した。

- `ServiceInstall.Arguments` はプロセスの起動時に使う。専用の自動開始サービスに限り、MSI のプロパティを一度展開して保存する。制御文字、サロゲート、かっこ `[]{}`、空への展開、UTF-16 で 63 単位を超える値は対象外。`ServiceControl.Arguments` の区切り規則は適用しない。
- 実行ファイルを選ぶのは起動側だけとする。引数がある場合、起動側は毎回 `--approve-service-args '--label "日本 Offline"'` のように UTF-8 の文字列を一つ指定する。承認の有無と各 UTF-16 単位を照合し、空白や大文字・小文字も区別する。設定や MSI の文字列から実行ファイルを探さず、サービス用の承認を別のプロセスに適用しない。実行ファイル本体の承認も独立に必要。
- 引数付きの `QueryServiceConfigA/W` では、ゲストのパスを二重引用符で囲み、空白を一つ挟んで引数を続ける。`GetCommandLineA/W` との一致と CP932 変換を検査する。Windows 上の個々のインストーラーによる引用符の付け方との比較は未実施。
- 保存するのは展開した引数だけ。サービス記録の第 5 版は第 4 版の長さ欄に 2 バイト追加し、権限設定の後ろに終端を含む UTF-16LE を置く。引数がない場合は従来の第 1～4 版のまま。ボリュームの容量は変更せず、ファイル 1 件の最大メタデータ長を 4 バイトの固定欄、24 バイトの時刻、最大 8 バイトの追加欄、終端を含まない 126 バイトのパスから算出する。

### シェルのメモリストリーム

2026-12-30 に Windows 11 26H2 向けの Microsoft 公開資料 [SHCreateMemStream](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-shcreatememstream)（2021-10-13 版）、[Read](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-isequentialstream-read)、[Write](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-isequentialstream-write)、[Seek](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-istream-seek)、[SetSize](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-istream-setsize)、[CopyTo](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-istream-copyto)、[Clone](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-istream-clone)、[Stat](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-istream-stat)、[Commit](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-istream-commit) を確認した。

- 初期値はプロセス内に複製し、同じストリームから作った複製はデータを共有する。各 COM オブジェクトは独立した現在位置と参照数を持つ。別のゲストスレッドからも、同じプロセス内のこの種類のストリームだけを直接扱える。実行中のメソッドはゲストのコールバックを呼ばず、スレッドの切替えを挟まない。外部 COM サーバーやホストの COM は使わない。
- ストリームのために全プロセスのメモリ上限を増やさず、描画にも使う既存の非実行領域からページ単位で確保する。ゲストからアドレスで読める範囲は従来どおり DIB のみ。1 件 64 KiB、同時に 16 件まで。末尾を超える書き込みや再拡張で新たに読める範囲をゼロで埋める。位置は 32 ビットの範囲内とする。
- `CopyTo` は本ランタイムの別のメモリストリームまたは複製に限る。書き込みは共有先に即時反映し、トランザクションを使わない。外部オブジェクトへの転送、自身への転送、領域のロックと取り消しなど未対応の操作はエラーを返す。

### シェルリンクの COM オブジェクト

2026-12-30 に Windows 11 26H2 向けに [MS-SHLLINK 10.0、2025-11-21](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/16cb4ca1-9339-4d0c-a68d-bf1d6cc0f943) の 2.1、2.3、2.4、2.5.4 と、[IShellLinkW](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ishelllinkw)、[GetPath](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishelllinkw-getpath)、[SetPath](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishelllinkw-setpath)、[QueryInterface](https://learn.microsoft.com/en-us/windows/win32/api/unknwn/nf-unknwn-iunknown-queryinterface%28refiid_void%29)、IPersistStream の [Load](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersiststream-load)、[Save](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersiststream-save)、[IsDirty](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersiststream-isdirty)、[GetSizeMax](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersiststream-getsizemax) を確認した。

- 単一の COM オブジェクトにインターフェイスごとのゲストアドレスを割り当て、同じ IUnknown と参照数を共有する。最後の解放まで 1 件ごとに私有ページ 1 枚を使用し、16 件まで同時に扱う。作成スレッドに限定し、外部 COM サーバーや別プロセスを呼び出さない。
- ローカルの固定ディスク、CP932 で往復可能な対象パス、UTF-16 の説明・作業先・引数・アイコン、表示方法、ホットキーに限定する。リンク内の各文字列は 259 単位まで。オフセット、長さ、終端、複数のパス表現が一致することを確認してから読み取る。通常のパスと `SLGP_RAWPATH` の違いは [比較用 PE](../tests/linkcheck) の観測範囲に限る。
- 保存には MSI と同じ書き出し処理を使う。対象パスの表現を両方含む形式で最大 3,784 バイト。現在位置からの読み書きに成功した場合のみその長さだけ進める。容量不足、壊れたデータ、未対応のストリームではメソッドを失敗させる。ID リスト、UNC、環境変数の展開、対象の探索や実行は含めない。

### 保存済みリンクの読み取りと ANSI 表示

Windows 11 26H2 日本語版を対象に 2026-12-30 に [IPersistFile::Load](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersistfile-load)（2024-02-22 版）、[GetCurFile](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersistfile-getcurfile)（2021-10-13 版）、[STGM](https://learn.microsoft.com/en-us/windows/win32/stg/stgm-constants)、[IShellLinkA](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ishelllinka)、[GetPath](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishelllinka-getpath)、[CoTaskMemAlloc](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-cotaskmemalloc) を確認した。

- 受け付けるファイルはセッション内の絶対 DOS パス。通常のファイルを開く仲介処理にアクセス権と共有条件を渡し、読み取り、長さの照合、終端を含む解析、ハンドルの解放まで通ったときに現在のリンクを差し替える。`STGM_READ`、`STGM_READWRITE` と 4 種類の共有指定に限る。ファイルは読込後に閉じる。
- 現在名は呼び出しごとにゲストのタスクメモリに複製し、未設定時は `*.lnk` と `S_FALSE` を返す。ANSI と Unicode の両インターフェイスから同じ値を編集する。CP932 出力は 2 バイト文字を途中で切らない。
- COM の呼出番号は維持し、用意するメソッドの数に応じてゲスト用の表とコードの配置を決める。従来の読み取り専用ページと実行用ページに収まらない場合は初期化を停止する。

### メモリストリームの部分転送

[SHCreateMemStream](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-shcreatememstream) と一般的な [ISequentialStream::Read](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-isequentialstream-read) だけでは、一部を転送して末尾に達した場合の挙動を確定できない。[この PE の Windows Server 2025 x64 での観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52842659215/job/163579969884) を基に、シェルのメモリストリームで 1 バイト以上の部分転送をした `Read` と `CopyTo` は `S_OK` と転送数を返す。末尾からの正の長さの読取は `S_FALSE`。`Seek` では無効な原点の `STG_E_INVALIDPARAMETER` と、先頭より前を指定した `STG_E_INVALIDFUNCTION` を分けた。日本語版 Windows 11 では未確認。

### 私有ボリュームへのショートカットの保存

2026-12-30 に Microsoft Learn の [IPersistFile::Save](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersistfile-save) と [SaveCompleted](https://learn.microsoft.com/en-us/windows/win32/api/objidl/nf-objidl-ipersistfile-savecompleted)（2024-02-22 版）を確認した。現在のファイルへの保存と名前を付けて保存では変更済みフラグを下ろし、完了通知まで次の保存を拒否する。コピーでは編集中の名前とフラグを保つ。通知先の名前が指定された場合はその照合も行う。別の名前を指定する契約外の呼び出しには E_INVALIDARG を返すため、常に S_OK とする公開仕様よりも狭い。IAdviseSink は未実装。

先に切り詰めると、空き容量不足のときに旧版を失う。そこで MS-SHLLINK 10.0 のうち既存の書き出し範囲を使い、名前長、UTF-16 のローカル名、全データを合わせて 4 KiB 以下の 1 回の要求にした。仲介側が通常のファイル権限、共有、使用中の画像、マッピング、予約済み容量を確認してから作成または置換する。初期内容付きの要求は同期、非継承、共有なし、CREATE_ALWAYS、書込と属性読取に限る。UNC、相対ハンドル、デバイスは受け付けない。セッション内のファイル内容の更新に限った保証で、障害時の永続化は未検証。

### シェルの既定の「開く」でリンク先を起動

[Shell Links（2021-01-07）](https://learn.microsoft.com/en-us/windows/win32/shell/links)、[ShellExecuteExW（2023-02-09）](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shellexecuteexw)、[SHELLEXECUTEINFOW（2025-07-08）](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-shellexecuteinfow) のうち起動時の引数、作業場所、表示方法、終了待ちを扱う。Windows 11 26H2 日本語を目標とし、2026-12-30 に確認した。

- ShellExecute / ShellExecuteEx の A・W でローカルの .lnk に既定動作を指定すると、IPersistFile と同じ読み取りと MS-SHLLINK 10.0 の検査を使う。保管済みの文字列から ANSI と UTF-16 の一致する絶対パスを得て、同じセッション内に事前指定した子 PE の完全な名前と照合する。ファイルだけでは起動権限は生じない。
- 引数はシェル解釈せず、引用した実行ファイル名に続く UTF-16 の文字列のまま渡す。保存済みの作業先と表示指定を優先する。作業先は既存の仮想ドライブ内で解決し、仲介側でもディレクトリの存在を確認する。実行ファイルの選択とハンドル発行も通常の Launch 要求で再検査する。
- 追加の引数、別リンクの追跡、移動先探索、ネットワーク、環境変数展開、シェル拡張は対象外。FindExecutable の .lnk 解決は未実装。パス探索順、表示指定の優先順位、エラー値には Windows の参照試験が必要。

### 一覧のショートカットと大きな永続ボリューム

- 2026-12-30。[表示名](https://learn.microsoft.com/en-us/windows/win32/shell/links) は各ショートカットの説明に保存する。一覧のプロセスが開始時に 3 件を読み、不在の項目だけ作成する。対象の絶対パス、引数なし、作業先指定なし、通常表示の組を各道具と照合する。保存と再読込が終わるまで編集を確定しない。既存のメモは引き続き `机のメモ.txt` に置く。説明から実行ファイルを選ぶ機能はない。
- 1 MiB のボリュームと 1024 × 720 の 4 プロセスを同時に使うと、従来はデータ用と保存用で重複した領域があり、仲介プロセスの仮想メモリが上限に達した。64 KiB を超える永続ボリュームは起動時に 1 スロットだけ確保する。全体の検査後、ヘッダーと未読部分を保持して、読み取ったファイルを順に前方に詰める。可変長のファイルが重なる場合は memmove を使う。ワーカーはこの領域を共有しない。
- 保存時には実データの末尾からメタデータを書き、空きに収まらないデータは現在の位置のまま、ファイル順の断片を組み立てる。連続したバイト列と同じ順序で CRC と長さを確定し、非現用スロットを無効化して同期、内容を書いて同期、世代番号を公開して同期する。他の要求を途中で処理しない。最大数のファイルとキーを格納できることはコンパイル時にも確認する。32 MiB のプロセス上限と永続化形式は維持した。

### 日本語の実行ファイルをリンク先にする場合

Windows 11 日本語向けに [MS-SHLLINK 10.0（2025-11-21）の LinkInfo](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/6813269d-0cc8-4be2-933f-e96e8e3412dc) と [EnvironmentVariableDataBlock](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-shllink/2224d03c-f417-44a0-81e3-df169938ba72)、[Windows のコードページ一覧](https://learn.microsoft.com/en-us/windows/win32/intl/code-page-identifiers) を 2026-12-30 に確認した。

- LocalBasePath は既定 ANSI コードページの CP932。LocalBasePathUnicode と同じパスを表す。2 種類の文字列のバイト数から各オフセットを決め、UTF-16 のコード単位数と ANSI バイト数を別々に検証する。パスの区切りを判定するのは復号後。例えば「表」の 2 バイト目は 0x5c になる。
- この書き手は常に固定長の TargetAnsi と TargetUnicode にも同じパスを記す。各々の終端込み 260 バイトと 260 コード単位の両方に収まり、往復で変化しないものに限定する。CP932 にない文字や変数を含むパスを SetPath で受けると E_NOTIMPL を返し、前のパスを保持する。日本語版 Windows 本体での代替文字、長いパスの扱いは未比較。
- 既存の日本語変換処理を [sjis.h](../src/sjis.h) で共有する。COM、MSI の書き手とシェルの読み手が同じ表と境界を使う。ローカルで事前に選択した実行先と照合する規則は維持する。

### サービスを持たないアプリの導入と起動

2026-12-30 確認。対象は Windows 11 日本語、Windows Installer 5.0 系の [File テーブル](https://learn.microsoft.com/en-us/windows/win32/msi/file-table)、[Filename](https://learn.microsoft.com/en-us/windows/win32/msi/filename)、[Formatted](https://learn.microsoft.com/en-us/windows/win32/msi/formatted)、[Shortcut テーブル](https://learn.microsoft.com/en-us/windows/win32/msi/shortcut-table)、[CreateShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/createshortcuts-action)、[InstallServices](https://learn.microsoft.com/en-us/windows/win32/msi/installservices-action)。自作の媒体では `APP.EXE|表 ソ.exe` の長い名前を選び、ファイルキーから展開したパスをプロパティとショートカットで共有する。3,584 バイトの PE が入った小さなキャビネットは [MS-CFB 13.0](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/53989ce4-7b05-4f8d-829b-d08d6148375b) の [v3 ヘッダー](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/05060311-bfce-4b12-874d-71fd4ce63aea) と [Mini FAT](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/c5d235f7-b73c-4ec5-bf8d-5c08306cd023) に従い 64 バイトの単位で格納する。4,096 バイト以上のキャビネットは従来の通常セクターを使う。

- `--install-application` はスコープ、永続状態、読み取り専用の MSI、保管容量、PackageCode の明示指定を必要とする。新規のマシン単位の製品登録に限定し、ServiceInstall / ServiceControl テーブル、外部指定のカスタム DLL やプログラムを受け付けない。サービスを持つ従来の経路は引き続きサービスの定義を必要とする。
- 仲介側では 8 バイトのアプリ用ヘッダー、製品情報、キャッシュ末尾、ファイルの参照先を照合する。サービス専用欄の形式と区別し、指定された PackageCode を製品レコードでも検査する。検証と確定で同じ検査を行う。SCM への登録と作成通知はサービス用の経路に限る。PackageCode は版の識別に使う。実行を許す根拠は別に必要となる。
- `--application-child` は専用の保存領域に登録済みのファイルを 1 本だけ子として指定できる。製品のコンポーネントのキーパスに該当すること、アーカイブ内のファイルであること、起動側が選んだ同名の PE と全バイトが一致することを条件とする。手元の参照ファイルは照合用。ゲストには仲介側が保管領域から再読込・再照合したバイトを渡す。`--volume-child` は従来どおり、このアーカイブから起動できない。インストールが完了してもリンクを自動起動しない。

### インストール済みメモ帳の起動

2026-12-30 に Windows Installer 5.0 系の [MsiEnumProductsW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msienumproductsw)、[MsiGetProductInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfow)、[MsiQueryProductStateW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryproductstatew)、[ShellExecuteExW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shellexecuteexw)、[PE/COFF の Machine](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#machine-types) を確認。Windows 11 日本語向けの試験。

[製品を表示する自作 PE](../tests/msipaper/client.c) は登録済み製品 1 件の名前・版と、非広告ショートカットに保存した説明・実行先を読み取る。CPU の表示には配置先のファイルの先頭 512 バイト、長さには GetFileSizeEx を使う。起動時にはランタイム本体が PE を検証する。ボタンまたは Enter で初回起動し、ウィンドウを閉じた後は既存のメモ帳プロセスにイベントで再表示を依頼する。

`--application-child --workspace` のペアは通常の `--defer-child` と同じ起動制御に従う。画面の中継プロセスは管理側の指定した容量とスコープを転送し、起動対象のファイルや容量をゲストから受け取らない。アプリ用の起動では子の DLL は渡せない。接続中の実行と保存の試験は同一ユーザーのローカル環境に限定した。

### インストールした EXE と DLL の同時検査

2026-12-30 に Windows Installer 5.0 系の [Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table)、[FeatureComponents](https://learn.microsoft.com/en-us/windows/win32/msi/featurecomponents-table)、[File](https://learn.microsoft.com/en-us/windows/win32/msi/file-table)、[Media](https://learn.microsoft.com/en-us/windows/win32/msi/media-table) を確認。自作の加算プログラムは 1 機能、独立した 2 コンポーネント、1 媒体にした。EXE と DLL はそれぞれのコンポーネントの KeyPath とし、File.Sequence 順で 1 個のキャビネットに収録する。

- Windows 11 のパッケージ化されていないアプリ向け [DLL の検索順](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order) のうちアプリ自身と同じディレクトリにあるファイルを扱う。`--peer-image-dir GuestApp` と各 `--peer-dll` は管理側が指定する。参照用のディレクトリ名はゲストの検索先にしない。任意の検索先や同一プロセスでの異種 DLL は未対応。
- MSI からの起動では `--application-child` の子だけに製品アーカイブを許可する。サービスなしの製品登録、キャッシュ、各 KeyPath と管理側の参照ファイルを照合する。通常のファイル、未登録ファイル、別プロセスの参照は許可しない。既存のサービス実行方式は引き続き単一のアーカイブ内 EXE が対象。
- [予約](../src/disk.h) は EXE と明示された DLL（既存上限 4 本）の全てで権限、共有、名前の重複、内容を検査した後で行う。実行プロセスへの転送時にも各スロットの参照と照合する。`--dynamic` を加えた場合でもこの検査は同じ。DLL の内容を親のメモリ空間で実行しない。
- [起動元](../tests/msimath/client.c) はシェルリンクを開き、プロセス終了を待って [GetExitCodeProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess) の実測値を十進表示する。起動 API が失敗した場合は `!` に続いて GetLastError の値を出す。

### 仮想ドライブ内のファイル検索

2026-12-30 に Windows 11 向け Win32 の [GetLongPathNameW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getlongpathnamew)・[A](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getlongpathnamea)、[SearchPathW](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-searchpathw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-searchpatha)、[SetSearchPathMode](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setsearchpathmode)、[NeedCurrentDirectoryForExePathW](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-needcurrentdirectoryforexepathw) を確認。

- [検索処理](../src/searchpath.h) はファイル名と候補をワーカーで UTF-16 にそろえ、最後の要素に拡張子がなければ指定の拡張子を加える。完全パスと明示した相対パスは直接解決する。検索リストを受け取った場合は左から試す。仲介側で候補の存在を確認し、[GetFullPathName と共通の処理](../src/location.h) で結果の長さと末尾要素のアドレスを返す。A 版では CP932 に変換した後のバイト位置を使う。
- リスト省略時はアプリのディレクトリ、作業ディレクトリ、ゲストの `Path` の順。安全検索モードでは作業ディレクトリを最後に回す。設定はプロセス単位で、永続化した場合は変更を拒否する。`NeedCurrentDirectoryForExePath` はプロセス環境で変数の有無を照会する。この判定を明示的な `SearchPath` のリストに適用しない。Linux の環境やディレクトリに探索を広げず、子 PE と DLL の実行許可も変更しない。
- `GetLongPathName` は 8.3 別名を作らない既存ボリューム上で、参照先を確認したときだけ入力の表記を返せる。入力と出力の同一バッファに対応。名前 260 UTF-16 単位、検索リスト 1,024 単位、仮想ルート以下 63 単位が上限。Windows のシステムフォルダー全体、レジストリからの既定モード読込、長いパスの有効化、別名からの復元は対象外。

### MSI が追加した場所からアプリを起動する

2026-12-30 に Windows Installer 5.0 の [Environment 表](https://learn.microsoft.com/en-us/windows/win32/msi/environment-table) と [WriteEnvironmentStrings](https://learn.microsoft.com/en-us/windows/win32/msi/writeenvironmentstrings-action) を確認。`tools/author-msi --application-path` は [加算 EXE と DLL](../tests/dll) を別コンポーネントとして格納し、アプリのディレクトリを `[~];[APPDIR]` でセッション内の機械環境に追記する。元のインストーラーの環境は書き換えない。

[新しい起動元](../tests/msimathpath/client.c) は `SearchPathW` で未指定の拡張子を補った完全パスを得て、[GetBinaryTypeW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getbinarytypew) で 64 ビット PE であることを照会する。自分の `Path` からは名前を引けなくした上で、取得済みの絶対パスを [CreateProcessW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw) の第 1 引数に渡す。[終了待ち](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject) の後に [終了コード](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess) を取得する。検索結果、PE の分類、仲介側の実行許可は別々に試す。ショートカット、サービス、起動時の MSI 媒体は不要。`lpApplicationName` を省略した一般のコマンドライン解釈や任意のパスからの DLL 探索は検証していない。

### SHLWAPI のパス表記を測る

2026-12-31 に Windows 11 向け [SHLWAPI](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/)、[LoadLibraryExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw)、[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) を確認。[pathslots](../tests/pathslots/client.c) は同一モジュール内で[公開名 32 組](../tests/pathslots/names.h)ごとに A、W 順で名前と番号による検索結果の一致だけを記録する。関数アドレスは呼び出さず出力しない。0 は対応未確認。仕様上、序数の欠番が必ず NULL になるとは限らないため、既知の名前との一致がない番号は使わない。

[shlparts](../tests/shlparts/client.c) は 18 種の文字列で [PathFindExtensionW](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathfindextensionw)、[PathFindFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathfindfilenamew)、[PathSkipRootW](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathskiprootw)、[PathRemoveFileSpecW](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathremovefilespecw) 等の入力内の位置、長さ、成否を記録する。NULL は 99、変更関数の真は長さに 40 を足して表す。UNC 表記も文字列だけで扱い、ファイルやネットワークには渡さない。Windows 補助環境での観測と対象の日本語版の判定を分ける。

### SHLWAPI の名前、拡張子、ディレクトリ

2026-12-31 確認。Windows 11 の従来のシェル API（MAX_PATH、A/W 両入口）を扱う。参照した Microsoft の関数別仕様を処理ごとに示す。

| 処理 | 一次資料 |
|---|---|
| ファイル照会 | [PathFileExists](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathfileexistsw)、[PathIsDirectory](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisdirectoryw)、[PathIsDirectoryEmpty](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisdirectoryemptyw) |
| 要素の位置 | [PathFindExtension](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathfindextensionw)、[PathFindFileName](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathfindfilenamew)、[PathGetDriveNumber](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathgetdrivenumberw)、[PathSkipRoot](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathskiprootw)、[PathFindNextComponent](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathfindnextcomponentw) |
| 拡張子 | [PathRemoveExtension](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathremoveextensionw)、[PathRenameExtension](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathrenameextensionw)、[PathAddExtension](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathaddextensionw) |
| ルートと種類 | [PathIsRelative](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisrelativew)、[PathIsFileSpec](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisfilespecw)、[PathIsRoot](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisrootw)、[PathIsUNC](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisuncw)、[PathIsSameRoot](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathissamerootw)、[PathStripToRoot](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathstriptorootw) |
| 区切りと末尾 | [PathStripPath](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathstrippathw)、[PathRemoveFileSpec](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathremovefilespecw)、[PathAddBackslash](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathaddbackslashw)、[PathRemoveBackslash](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathremovebackslashw) |
| 連結と比較 | [PathCombine](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathcombinew)、[PathAppend](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathappendw)、[PathCanonicalize](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathcanonicalizew)、[PathMatchSpec](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathmatchspecw)、[PathIsPrefix](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathisprefixw)、[PathCommonPrefix](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathcommonprefixw) |
| 引数と引用符 | [PathQuoteSpaces](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathquotespacesw)、[PathUnquoteSpaces](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathunquotespacesw)、[PathGetArgs](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathgetargsw)、[PathRemoveArgs](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-pathremoveargsw)、[PathRemoveBlanks](https://learn.microsoft.com/fr-fr/windows/win32/api/shlwapi/nf-shlwapi-pathremoveblanksw) |

- [文字列の位置](../src/shlparts.h) と [連結](../src/shlcombine.h) はゲストの作業ディレクトリを補わず、パスとして整形する。UNC 表記を認識してもネットワークを開かない。比較は ASCII の大文字と小文字を区別しない。Windows のすべての地域設定に合わせた比較は未実装。
- [呼び出し](../src/shellpath.h) では、書き換え前に文字列を退避し、A 版は CP932 のバイト位置、W 版は UTF-16 の位置から元のゲストアドレスを求める。`PathFileExists`、`PathIsDirectory`、`PathIsDirectoryEmpty` のみ既存のボリュームに照会する。空の判定では権限確認付きの列挙結果で `.` と `..` を除外する。
- [公開名ごとの番号](../src/shlpath.def) は Server 2025 26100.34034 x64 の補助試験を根拠とする。アドレス表の欠番を予約したまま、既存のモジュールの名前と番号の両方から同じ関数に到達させる。番号の値は Windows の全版に共通と仮定しない。`PathIsRootW(L"C:")` は偽、`PathStripToRootW` は `C:` を残して真という結果を区別する。

### 長さ指定のある PathCch

2026-12-31 確認。Windows 11 向け [API セットの一覧](https://learn.microsoft.com/en-us/uwp/win32-and-com/win32-apis) に記載された `api-ms-win-core-path-l1-1-0.dll`（10.0.16299）に対し、この実装では KernelBase を解決先とする。自作の試験 PE もこの契約名を直接インポートする。実機上の実装 DLL の特定は行っていない。

| 対象 | 参照した Microsoft 仕様 |
|---|---|
| 区切り、終端、残量 | [PathCchAddBackslash](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchaddbackslash)、[PathCchAddBackslashEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchaddbackslashex)、[PathCchRemoveBackslash](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchremovebackslash)、[PathCchRemoveBackslashEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchremovebackslashex) |
| 拡張子 | [PathCchFindExtension](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchfindextension)、[PathCchAddExtension](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchaddextension)、[PathCchRemoveExtension](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchremoveextension)、[PathCchRenameExtension](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchrenameextension) |
| ルートと接頭辞 | [PathCchIsRoot](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchisroot)、[PathCchSkipRoot](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchskiproot)、[PathCchStripPrefix](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchstripprefix)、[PathCchStripToRoot](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchstriptoroot)、[PathCchRemoveFileSpec](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchremovefilespec)、[PathIsUNCEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathisuncex) |

[PathCch](../src/pathcch.h) は UTF-16 のみで、容量を両 ABI の 64 ビット `size_t` として検査する。上限は終端込み 32,768 単位。終端までの読出しと必要な領域だけの書込みを分け、入力の長さに比例するワーカーのスタックを使わない。末尾区切りの追加・削除では既存状態と変更時で HRESULT を分け、Ex では終端位置と終端を含む残量を返す。文字列としての拡張パスや共有名を扱える。ゲストの仮想ボリュームの名前長、到達可能な範囲は変わらない。

#### 正規化、連結、返した文字列の寿命

2026-12-31 に Microsoft の Win32 文書を確認。Windows 11 向け。Windows 10 バージョン 1703 で追加されたオプションを含む。

| 処理 | 使用する契約 |
|---|---|
| 正規化 | [PathCchCanonicalize](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcanonicalize)、[PathCchCanonicalizeEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcanonicalizeex)、[PathAllocCanonicalize](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathalloccanonicalize) |
| 連結 | [PathCchCombine](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcombine)、[PathCchCombineEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcombineex)、[PathAllocCombine](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathalloccombine) |
| 追記と解放 | [PathCchAppend](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchappend)、[PathCchAppendEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchappendex)、[LocalFree](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localfree) |

[連結処理](../src/cchcompose.h) は 2 入力とも読み終えてから結果を出力する。出力がどちらかの入力を兼ねてもよい。先頭に区切りが 1 個あるとき、Combine は基準パスの根を使い、Append はその区切りを読み飛ばす。文字列を左から走査し、`..` では直前の成分を取り除く。ドライブの根を保持する。UNC では先頭の区切り 2 個を保ち、共有名も親をたどる対象とする。`/` は変換しない。相対表記の整理結果はアクセス許可の根拠に使わない。

一時領域はワーカーごとの [TextWork](../src/textwork.h) の既存サイズに収めており、ゲスト側の可変長配列をホストスタックに置かない。PathAlloc 系は別途ゲストの固定ローカルメモリに終端を含めて複製する。フラグの矛盾、容量不足、上限超過、ヒープ不足を区別する。連結時点で終端込み 32,768 単位を超える場合、短縮できる文字列でも上限超過で止める。OS の長いパス設定やマニフェストの反映、名前の末尾や区切りが重なる全組み合わせは未確認。

#### パス長の境界を追加で測る理由

2026-12-31。拡張子を検索する場合と変更する場合で、長いパスに対する応答が異なった。[Windows のパス長](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation) と上記の関数仕様に加え、[cchrange](../tests/cchrange/client.c) で結果を切り分ける。接頭辞なし、ドライブ、拡張ドライブ、UNC、拡張 UNC の順で、各 32、257、258、259、260、261、262、266、321 単位を測る。ファイルは開かない。

各列は、拡張子追加の HRESULT、追加結果の一致、検索位置の一致、名前変更、拡張子削除、末尾区切り追加、同削除、正規化、長いパスを明示した正規化の順。HRESULT の 0 と 1 をそのまま、0x80070057、0x8007007A、0x800700CE をそれぞれ 2、3、4 で記録し、他は診断停止する。

### MSI の構成変更を識別する比較試験

2026-12-31 確認。Windows Installer 5.0 系、Microsoft の [msi.h](https://learn.microsoft.com/en-us/windows/win32/api/msi/)、[MsiConfigureProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproductw)、[MsiConfigureProductA](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproducta)、[MsiConfigureProductExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproductexw)、[MsiConfigureProductExA](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiconfigureproductexa)、[MsiReinstallProductW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msireinstallproductw)、[MsiReinstallFeatureW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msireinstallfeaturew)、[MsiUseFeatureW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeaturew)、[MsiUseFeatureExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeatureexw)、[MsiProvideComponentW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidecomponentw) を参照した。

[msimaint](../tests/msimaint/client.c) は公開名 8 組の ANSI と Unicode に対応する番号だけを測る。自プロセスに読み込まれたモジュール内の名前と番号の同一性を照合し、得た関数は呼ばない。Windows の製品を変更しない。未実装の名前はローカル試験で 0 とし、機能試験や導入成功には含めない。

### 導入したアプリの削除と再導入

2026-12-31 確認。対象は日本語版 Windows 11、Windows Installer 5.0 系。前節の構成変更関数 4 本と [MsiSetInternalUI](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetinternalui)、[REMOVE](https://learn.microsoft.com/en-us/windows/win32/msi/remove)、[RemoveShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/removeshortcuts-action)、[RemoveFiles](https://learn.microsoft.com/en-us/windows/win32/msi/removefiles-action)、[RemoveFolders](https://learn.microsoft.com/en-us/windows/win32/msi/removefolders-action)、[UnpublishFeatures](https://learn.microsoft.com/en-us/windows/win32/msi/unpublishfeatures-action)、[エラーの意味](https://learn.microsoft.com/en-us/windows/win32/msi/error-codes) を参照した。

- [構成変更](../src/msiconfigure.h) は `MsiConfigureProductA/W` と `MsiConfigureProductExA/W` の全体削除（`INSTALLSTATE_ABSENT`）を扱う。ゲストが内部 UI を `INSTALLUILEVEL_NONE` に設定し、外部 UI を使わない場合に限る。Ex では空の指定か `REMOVE=ALL` を受け取る。修復、他の状態、個別の機能の削除は 50。未登録の製品は 1605、既知の製品でも実行時の許可がなければ 1625 を返す。
- [初回導入](../src/msiservices.h) で条件なしの RemoveFiles とその後の RemoveFolders を確認する。ショートカットがあれば RemoveShortcuts も必要。対象は単一製品用のスコープ付きボリュームに登録したアプリで、サービス登録、レジストリや環境変数の変更、任意名の追加削除、保留中のプログラムやスクリプトを含めない。ゲストに製品削除先のパスを指定させない。
- [仲介プロセス](../src/deployfiles.h) が登録と同時に新規作成したオブジェクトだけを数える。既存フォルダーは数に含めない。読み取り専用の MSI キャッシュを最後に配置し、その固定 ID と個数から連続した ID 範囲を復元する。追加した [所有情報](../src/applicationowners.h) は個数 4 バイトとディレクトリのビット集合 4 バイト。製品レコード 3、4 で使用する。既存の 1、2 はそのまま読み込み、削除を許可しない。以前のランタイムは新形式を読み込めない。保存時のメタデータ上限は 64 KiB のまま。
- 操作者は `--state-scope`、`--package-mib`、`--state` に続いて `--remove-application PACKAGE_GUID client.exe` で 1 プロセスを明示する。PackageCode は媒体の署名やハッシュの代用にはならない。独立に検証した自作物専用。仲介は照会用の操作と削除要求だけを受け付ける。通常のファイル変更、参照用の `--inspect-state` との併用、複数プロセスでの実行は許可しない。
- [削除](../src/appremove.h) では製品コード、管理側の PackageCode、記録した ID、アーカイブの所属、ファイル種別、開いた参照の有無を最初に検査する。開かれたファイルがあれば、この試作では削除を中断して 1603 を返す。ゲスト側の再起動による後処理やロック解除は行わない。検査に通った後、アーカイブ内の静的なアプリ、リンク、キャッシュ、空になった所有ディレクトリと製品登録を一つの世代で保存する。利用者が作ったファイルは残す。ディスク上の旧世代やアーカイブの未参照バイトの消去は保証しない。
- この方式は汎用の MSI 保守シーケンスの再評価、共有コンポーネントの参照数管理、複数製品の競合、実機の UI、ロールバック用のカスタムアクションには未対応。Windows で比較するのは関数の公開番号のみ。製品の変更試験は仮想ボリューム内に限定した。

### PathCch の長さ判定を行う段階（2026-12-31）

[PathCchAddExtension](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchaddextension) と [PathCchCanonicalizeEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcanonicalizeex) の Win32 公開仕様に加え、cchrange で HRESULT の差を確認した。通常の 258、259 文字の入力に `.文` を加えると 0x800700CE、入力が既に 260 文字以上なら 0x80070057 となる。拡張子の検索は独立に扱う。正規化で拡張形式の出力を要求しない場合は作業領域でドライブと UNC の拡張接頭辞を通常表記にしてから長さを判定する。正規化された本文の違いも検出できるよう [cchforms](../tests/cchforms/client.c) は固定の 35 入力と連結 5 組を公開可能な文字だけに符号化する。

### 仮想装置の追加と取り外し

2026-12-31。対象は Windows 11 26H2 日本語 x64 / ARM64。Microsoft Learn の WDM と Win32 公開仕様を参照。64 ビットの公開フィールドだけをゲストのアドレスで表現し、未使用部分の互換性は仮定しない。

- `--pnp-device client.exe pad.sys` は管理側で指定した 2 ファイルを別の命令解釈プロセスで実行する。既存の `--device` と `--driver-service` は従来の名前付き装置用。新しいモードでは仮想バスが 1 個の物理デバイスオブジェクト（PDO）を表現し、[DriverEntry](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/driverentry-s-required-responsibilities) で登録した [AddDevice](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nc-wdm-driver_add_device) を呼ぶ。[IoCreateDevice](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iocreatedevice) と [IoAttachDeviceToDeviceStack](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ioattachdevicetodevicestack) で無名の機能デバイスオブジェクト（FDO）を接続する。[排他設定](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/specifying-exclusive-access-to-device-objects) は PDO に固定している。INF の解釈と導入は未実装。
- [起動通知](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/starting-a-device-in-a-function-driver) は [IoForwardIrpSynchronously](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ioforwardirpsynchronously) で下位の仮想バスへ渡す。割り当て資源は空。上位へ制御を戻した後に [IoRegisterDeviceInterface](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ioregisterdeviceinterface) で登録済みのインターフェイスを [有効化](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iosetdeviceinterfacestate) し、完了を確認する。実装は [pnpdriver.h](../src/pnpdriver.h)。
- [仲介側](../src/devbus.h) はドライバー専用パイプから装置種別と 16 バイトのクラス GUID を受け取った後にアプリの実行を許可する。ゲストのポインターや任意のリンク先は渡さない。アプリは [一覧の長さ](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_list_sizew) と [一覧](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_listw) を照会する。[ANSI 版](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_lista) も同じ ASCII 範囲の合成名を返す。開くときは Win32 形式、または `\??\`、`\DosDevices\` の配下の名前を仲介側で全長照合する。通常ファイル、UNC、既存の DOS リンクにこの形式を追加しない。
- アプリ終了時には最後のハンドルを閉じてから [取り外し通知](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/removing-a-device-in-a-function-driver) を送る。無効化、[スタック位置の引き渡し](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-ioskipcurrentirpstacklocation)、[下位への通知](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iocalldriver)、切り離し、[文字列の解放](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-rtlfreeunicodestring)、FDO の削除を確認してから Unload を呼ぶ。開始や終了の不一致は診断して停止する。
- この 2 層のモデルは同期バッファー I/O 専用。複数装置、再起動後の登録保持、フィルター、動的な着脱、電源、割り込み、DMA、実機、KMDF、UMDF は未検証または未実装。自作 SYS は Windows と Linux のカーネルにロードしない。第三者の署名付きドライバーや OS 本体に依存する機能については配布権と独自実装の可否を別途確認する。

### PE イメージごとのページ権限表（2026-12-31）

仮想装置向け DLL を追加したビルドでは、大型 PE 用の 26 MiB の領域を予約する起動試験で、子のマッピングに失敗した。1 プロセス 32 MiB の上限を維持し、[権限表](../src/imagepages.h) の持ち方を変更した。従来は 64 KiB のシステム DLL にも 8 MiB 分の表があった。各 Module には 4 KiB 単位で 16 ページ分を置き、EXE と自作 DLL 4 個には従来の各上限まで独立した残りを持たせる。ゼロ領域を除いた密なページ番号とゲストの仮想ページ番号を分け、書き戻しには前者を使う。全 14,848 ページに別のパターンを書いて読み戻し、上限と 64 ビット最大値の範囲外も確認する。

### 正規化した文字列の照合（2026-12-31）

[PathCchCanonicalizeEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcanonicalizeex) と [PathCchCombineEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcombineex) を対象とする。連続する区切りや末尾の空白を保持し、終端のピリオドは末尾区切りの指定時に残す。相対表記の `a\..\b` は最初の成分を打ち消して `\b` になる。先頭から親をたどる `..\..\b` とは結果が異なる。拡張形式を指定した場合にドライブ絶対表記または UNC 表記であれば接頭辞を付ける。根のない基準とルート相対の第 2 引数の組み合わせは拒否する。OS のファイル解決、共有先への接続、ボリュームの検査はこの文字列操作から独立させている。

### 装置情報セットとデバイスツリー

2026-12-31。Windows 11 26H2 日本語 x64 / ARM64 向けの公開 Win32 API を対象とした。仮想ルートと 1 個の装置を、プロセス内の [SetupAPI](../src/setupdi.h) と [構成マネージャー](../src/cfgmgr.h) の両方から参照できる。

- [SetupDiCreateDeviceInfoList](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdicreatedeviceinfolist) は空の一覧を作る。[SetupDiGetClassDevsW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetclassdevsw) はセットアップクラスとインターフェイスクラスを区別する。自作バスに設定したクラスとドライバーが指定するクラスは独立している。列挙子 ROOT と対象インスタンスを絞り込める。既定インターフェイスは指定していない。プロファイルは 1 個で、非接続装置は保持しない。
- [装置](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdienumdeviceinfo) と [インターフェイス](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdienumdeviceinterfaces) の列挙に [SP_DEVINFO_DATA](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/ns-setupapi-sp_devinfo_data) と [SP_DEVICE_INTERFACE_DATA](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/ns-setupapi-sp_device_interface_data) を使う。両者は 32 バイト。Reserved は一覧ごとに分けた整数で、同時に 16 個まで作成できる。一覧の破棄後に同じトークンを再発行しない。
- [詳細](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceinterfacedetailw) はバイト数、[インスタンス ID](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceinstanceidw) は終端を含む文字数を返す。領域が 0 バイトの詳細照会でも所有装置を返せる。[詳細構造体](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/ns-setupapi-sp_device_interface_detail_data_w) は 64 ビット ABI で cbSize 8、可変文字列の先頭はオフセット 4 とした。Windows 実機での仮想装置による照合は未実施。
- [CM_Locate_DevNodeW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_locate_devnodew) と [CM_Get_DevNode_Status](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_devnode_status)、[親](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_parent)、[子](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_child)、[兄弟](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_sibling) を提供する。[ID サイズ](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_id_size) は終端を数えず、[取得](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_idw) は短い領域を埋めて CR_BUFFER_SMALL を返す。ホストのハードウェア情報は参照しない。
- 実際に接続された Windows 装置や任意の INF、セットアップ用 UI、リモートコンピューター、ドライバーの選択と更新は対象外。CFGMGR32 は空一覧に終端 1 個を書き、残りの容量は変更しない。比較先で結果が変動した終端より後ろの値は照合に使わない。

### ドライブ相対パスの先頭要素

[Windows のパス表記](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file)（2024-08-28）と [PathCchCanonicalizeEx](https://learn.microsoft.com/en-us/windows/win32/api/pathcch/nf-pathcch-pathcchcanonicalizeex)（2022-11-22）を参照。`C:x` と `C:\x` は区別する。`PathCchSkipRoot` の返す位置をそのまま `..` が前の要素を消す際の下限に使うと、ドライブ相対表記を誤る。自作 PE で観測した `C:x\..\b` → `\b` と `C:..\b` → `C:..\b` に合わせ、相対表記では `C:` も先頭要素に含めた。拡張表記の選択には正規化した結果の先頭を使う。この操作は字句処理だけで、ファイルの解決、ドライブの実在、アクセス許可は検査しない。

### 仮想装置のプロパティ

対象は Windows 11 日本語 26H2、両 Win64 ABI。2026-12-31 に以下の公開仕様を参照した。

- [SetupDiGetDeviceRegistryPropertyW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceregistrypropertyw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceregistrypropertya)（2023-02-09）。装置情報セットの所有者と項目の有効性を検査する。未登録のサービス名などは `ERROR_INVALID_DATA` を返す。
- [CM_Get_DevNode_Registry_PropertyW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_devnode_registry_propertyw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_devnode_registry_propertya)（2024-02-22）。番号と戻り値は SDK 10.0.28000.3231 の公開宣言 [SetupAPI.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/SetupAPI.h#L6056) と [cfgmgr32.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/cfgmgr32.h#L904) で確認した。`CONFIGRET` と呼び出し元の `GetLastError` は別に扱う。
- [IoGetDeviceProperty](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iogetdeviceproperty)（2024-09-12）と [DEVICE_REGISTRY_PROPERTY](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ne-wdm-device_registry_property)（2025-05-23）。ドライバーの追加開始から取り外しまで、自分の PDO だけを対象とする。WDK の番号を個別に変換して 9 項目を返す。長さ不足は `STATUS_BUFFER_TOO_SMALL`、未対応の番号は `STATUS_INVALID_PARAMETER_2` とする。

[仮想バスの定義](../src/deviceprops.h) から説明、ハードウェア ID、互換 ID、クラス名と GUID、製造元、表示名、場所、列挙子を取得する。Win32 にはさらに PDO の種類、排他設定、特性を出す。全 API のサイズはバイト単位。文字列は終端と `REG_MULTI_SZ` の追加の終端を含む。ANSI の長さは CP932 に変換してから決める。短い出力先は変更しない。日本語名、設定値、識別子はこの仮想装置専用で、ホストのハードウェア識別子、INF、レジストリにはアクセスしない。実際の Windows でこの自作 SYS は起動しない。個々のエラーの優先順位や未使用領域の動作は対象版で未検証。

### インストーラーでの画像専用 PE の扱い

Windows 11 26H2 日本語の Win64 ABI を対象に、2026-12-31 に以下を確認した。

- Windows Installer 5.0 の [Icon](https://learn.microsoft.com/en-us/windows/win32/msi/icon-table) と [Shortcut](https://learn.microsoft.com/en-us/windows/win32/msi/shortcut-table) テーブルでは、ショートカットの対象とは別にアイコンを格納する。EXE へのリンク用に同じ拡張子を持つ画像専用 PE を扱う。既存試験の単独 ICO も引き続き扱う。
- [PE/COFF のリソースディレクトリ](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-rsrc-section)、[リソース種別](https://learn.microsoft.com/en-us/windows/win32/menurc/resource-types)、[アイコン群の格納形式](https://devblogs.microsoft.com/oldnewthing/20120720-00/?p=7083)（2012-07-20）、[BITMAPINFOHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfoheader) を参照した。試験画像は [リソース専用 DLL](https://learn.microsoft.com/en-us/cpp/build/creating-a-resource-only-dll?view=msvc-170)（MSVC 17 系向けの説明）の形式で、独自の 32×32 と 96×96 の DIB を 1 組格納する。名前は `Badge.exe`。このファイルをロード、起動しない。
- [検査処理](../src/peicons.h) は読み取り専用の初期化済みデータ 1 セクション、コードと開始アドレスなし、データディレクトリはリソースのみを受け付ける。番号による名前、言語 1 件、1 グループ最大 32 枚、非圧縮 32 ビット DIB が対象。表とデータの占有範囲、グループからの対応、サイズ、色とマスクの寸法を検査する。PNG、複数グループ、インデックス指定、コードを含む汎用 DLL、プログラム一覧の表示用 PE はこの範囲外。
- [MS-CFB 13.0](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/53989ce4-7b05-4f8d-829b-d08d6148375b) の v3 形式で自作した MSI を使用する。個別の表とヘッダーの検査後、添付データの保存にはキャビネットを読み終えた作業領域を再利用する。小さいストリームは検査済みのバイト列を使う。通常セクターでは同じ媒体、同じセクター所有権表、既存の読み取り上限と一括公開の制約を維持する。画像をゲストの実行許可リストには追加しない。

### ショートカットに指定された画像をハンドルとして取得する

- Win32 [ExtractIconExW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-extracticonexw) と [ExtractIconExA](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-extracticonexa)（2024-02-22 版）の個数照会、番号と負のリソース ID、大小の別配列、エラー時の `UINT_MAX` を実装した。対象は前節のデータ専用 PE と単一グループの ICO。画像に含まれる命令を実行する経路は設けない。
- [LookupIconIdFromDirectoryEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-lookupiconidfromdirectoryex) の寸法選択を参考に、希望寸法に収まる最も近い画像を優先する。収まる候補がなければ寸法差が最小の画像を使う。色と AND マスクを同じ座標から最近傍で読み取る。大小の両方を指定した場合の返り値は作成したハンドル数とした。Windows の全ての選択規則や補間結果との一致は未確認。
- [ファイル読み取り](../src/filelink.h) は通常の共有規則を適用する。画像では 2 KiB ずつ 2 枠で先読みする。個々の読み取り上限 12 回とセッション全体の上限を維持するため、範囲が離れすぎた画像は読めないことがある。[実装](../src/extracticon.h) は両出力を先に検査し、片方の作成やファイルのクローズで失敗した場合は予約を戻す。返却後は呼び出し元が [DestroyIcon](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroyicon) で解放する。

### 保存したショートカットの図柄でメモ帳を開く

- 2026-12-31、[Shortcut 表](https://learn.microsoft.com/en-us/windows/win32/msi/shortcut-table)、[Icon 表](https://learn.microsoft.com/en-us/windows/win32/msi/icon-table)（Windows Installer、各 2021-01-07 版）、[IShellLinkW::GetIconLocation](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ishelllinkw-geticonlocation)（2024-02-22 版）、[DrawIconEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-drawiconex)（2023-03-11 版）を参照。
- [起動元 PE](../tests/msiiconapp/client.c) が `IPersistFile::Load` でメモ帳のリンクを開き、登録済みの画像パスと番号を照会する。画像の取得に失敗した場合は「再読込」を表示する。画像ハンドルは F5 で更新する前と終了時に破棄する。取得はファイル仲介のあるシェル側から呼び、描画は既存の GDI と USER32 に任せる。画像に含まれるパスをホストのファイル名として使わない。
- 新しい MSI は既存のメモ帳と同じ ProductCode、別の PackageCode を持つ自作の試験用媒体。対象を新規導入、指定した媒体の完全削除、同じ媒体の再導入に限定する。既存のメモ帳の上書き更新は未実装。アプリの PE は [既存のもの](../tests/notedesk/SHA256SUMS) をそのまま使う。
- 画像を保持した削除要求は仲介側で拒否し、ボリューム全体のハッシュを比較する。削除後の検査には [読取専用の照会 PE](../tests/installstate) を使う。保守用 PE のディレクトリ属性照会は読取専用モードの許可範囲外のため、登録状態と個々のファイルを別々に照会する。

### 仮想装置の統合プロパティモデル

2026-12-31、Windows 11 の両 Win64 ABI。型付き属性の処理は [共通のキーと値](../src/devpropkey.h) に集めた。従来のレジストリ形式との相違を呼び出し側で個別に補正しなくて済む。参照した Microsoft の仕様は以下のとおり。

- [SetupDiGetDevicePropertyW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdevicepropertyw) と [SetupDiGetDevicePropertyKeys](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdevicepropertykeys)（2021-10-13）。情報集合に結び付いた装置データを検査する。キー一覧の単位は要素数、値はバイト数で、足りない場合は出力を途中までコピーしない。
- [CM_Get_DevNode_PropertyW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_devnode_propertyw)（2021-10-13）と [CM_Get_DevNode_Property_Keys](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_devnode_property_keys)（2024-02-22）。同じ値を CONFIGRET で扱い、Win32 最終エラーを保存する。仮想ルートの属性はインスタンス ID だけに限定した。
- [IoGetDevicePropertyData](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iogetdevicepropertydata)（2024-02-22）。自作ドライバーが AddDevice で受け取る PDO を確認し、NTSTATUS を返す。言語中立と日本語に限定し、他のロケールは未対応として停止理由を返す。
- [キーの宣言](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/shared/devpkey.h)、[型とサイズ](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/shared/devpropdef.h)、[CONFIGRET](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/cfgmgr32.h) は Microsoft win32metadata の同一コミットを参照。20 バイトの DEVPROPKEY を読み、同じ番号でも GUID の異なるキーを区別する。クラス GUID は 16 バイト、排他設定は 1 バイト、装置の種類と特性は各 4 バイト。文字列リストの末尾の二重 NUL も必要量に含む。
- 仮想装置 1 件の読み取り専用モデル。装置の作成、属性の書き換え、ホストのハードウェアへの照会、INF の適用、実機の割り込みと DMA の検証は含まない。

### PE からのアイコン一括取得

- 2026-12-31。[ExtractIconExW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-extracticonexw) と [ExtractIconExA](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-extracticonexa) の `nIcons` は出力配列の要素数。呼出元には各 [HICON の破棄](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroyicon) が必要になる。戻り値と実際の要素数の関係を一律に扱うと、比較機と合わなかった。
- グループが 1 個で先頭から 2 枠を指定する PE では、比較機で 2 枠目は大きい方の配列でも小アイコンの寸法になった。返り値は片方でも両方でも 2。これは [自作画像による実測](../tests/iconbatch/windows.txt) に基づく暫定規則。単独 ICO、複数のグループ、別の DPI に一般化しない。この時点で未対応だった PE の 3・4 枠と ID 指定の追加結果は後述。
- [処理](../src/extracticon.h) は実際に書く範囲と重複を先に確認する。画像を 1 度だけ復号し、同サイズが必要なら CopyIcon と同じ処理で複製し、ファイルを閉じた後で全枠を渡す。作成失敗時は途中の画像も解放する。再読込で 64 KiB の通信上限に達したため、呼出中だけ使う 8 KiB のキャッシュを 2 KiB × 4 に再配分した。通常の PE 診断は 4 KiB × 2 のまま。別ファイルや別の呼出しとキャッシュを共有せず、読取回数・容量・課金の上限も変更しない。

### 同じ製品の操作側とサービス側

- [起動規約、根拠と再現例](service-client.md)。既存のアプリ子プロセス用の起動経路にはサービスの自動開始や停止の取り決めがないため、`--boot-service-client` で明示する。2 つのプロセスの ISA はそれぞれの PE ヘッダーから決める。実行するのは保存済みのバイト列で、照合用の PE は各ワーカーへの転送時に置き換える。

### 画面を持たないサービスと WNDPROC の待機

- 2026-12-31 確認。Win32 の [対話型サービス](https://learn.microsoft.com/en-us/windows/win32/services/interactive-services) の説明を参考に、操作側とサービスは別プロセスとした。`--boot-service-client` に `--workspace` または `--workspace-rows` を明示するときだけ、サービス側の要求と待機先を [許可リスト](../src/broker.h) で制限する。Windows のセッション 0、アクセストークン、デスクトップ ACL の完全な再現は未実装。
- [CreateEventW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw) と [OpenEventW](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-openeventw) を使い、別々の名前で要求用と応答用の 2 つのイベントを開く。サービスは [WaitForMultipleObjects](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects) で停止要求か照会を待機し、[SetEvent](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setevent) で応答する。画面側は SCM の状態と実際の往復を独立に記録する。
- [SendMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendmessagew) と [DispatchMessageW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-dispatchmessagew) から呼ばれる外側のウィンドウプロシージャで、非警告可能な [オブジェクト待機](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject) または [Sleep](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleep) が実際にブロックした場合に限り通常のスレッド選択へ移る。ゲストのレジスターとスレッドごとの最終エラーを復元し、元のコールバックに戻す。待機中に UI メッセージを勝手に処理しない。入れ子、TLS 通知、異なるコールバック同士の並行した待機、警告可能な待機にはこの拡張を適用しない。

### 同一グループの追加比較

2026-12-31。[ExtractIconExW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-extracticonexw) のグループ番号と負のリソース ID の両方を [iconruns](../tests/iconruns/client.c) で調べた。Windows Server 2025 x64 で自作の単一グループ PE に 3・4 枠を指定すると、大小を同時に渡しても戻り値は 1 で、各配列の先頭だけを書いた。ID 指定の 2 枠も番号指定と同じ扱いとする。[配列の後続要素を含む実測値](../tests/iconruns/windows.txt) を両 ISA で照合する。5 枠以上の PE 要求は引き続きエラー 50。対象の日本語 Windows 11 での一致は未確認。

### RDP からのサービス起動

- 2026-12-31。`panel` と `panelarm` は CPU の選別に使わず、サービスと操作側の PE を切り替える。同じ操作入力を両方へ送り、同じ仲介プロセスの試験で得た画面と比較する。新規導入時に MSI を読み取り専用で渡して削除し、再開時は既存の登録と 2 本の内容を照合する。操作側の入力はサービスに転送しない。
- 再開時はプロファイル名を含む保存領域の識別子を照合する。試験側でサービス停止を確認する際、Node の標準入出力ではソケットが継承され拒否された。既存の読み取り専用検査に合わせて標準入力を空、出力を専用のファイルとする。ゲストのファイル記述子の制限は変えない。

### サービスを導入する Pod とメモ帳を導入する Pod

2026-12-31。Kubernetes v1.38 の [ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/) と [初期化コンテナ](https://kubernetes.io/docs/concepts/workloads/pods/init-containers/) を前提とした既存のオフライン設計を再利用した。ホストの配置と PE の選択を分離し、再開時はセットアップもインストール媒体もマウントしない。ホストで同じ構成を再現する回帰試験では生成した引数を配列のまま照合してから実行する。2 つのサービスでは同じゲスト内オブジェクト名を使い、応答回数を変えて再接続先も照合した。実際の Pod、保存デバイス、ネットワークに対する隔離の保証は含まない。

### 画面転送の比較処理

2026-12-31。配信前の [RGB24 エンコーダー](../src/updates.h) で、同一色と前フレームからのコピーを 16 画素ずつ比較する。同一色の探索では同じ列を 1 画素（3 バイト）ずらして照合する。差が出た場合は先頭の相違を含む画素の手前で打ち切る。リテラルは次の画素や前フレームと一致する成分がなければ 5 画素をまとめて進める。一成分でも一致すれば、そのグループを画素ごとに再判定する。いずれも先読みはレコードと画面の端までに制限した。

既存の Ubuntu Clang 18.1.3 で [Clang 18.1 系のベクトル型](https://releases.llvm.org/18.1.8/tools/clang/docs/LanguageExtensions.html#vectors-and-extended-vectors) と同系統の [整数ベクトルの縮約](https://releases.llvm.org/18.1.8/tools/clang/docs/LanguageExtensions.html#reduction-builtins) を使う。アラインメントを仮定せず固定長のバイトコピーで読む。両ホスト向けの命令選択は既定のターゲット設定で行い、CPU 固有の追加オプションは付けない。ゲスト側のコードや処理方式、更新形式、受信側は変更しない。短い繰り返しでは比較の準備に時間がかかるため、既知の 2 画素と直後の変化を先に扱う。

### デバイスインターフェイスの属性

2026-12-31。公開されている Windows Vista 以降の規約を両 Win64 ABI に適用する。自作のバスが有効なインターフェイスを公開してから取り外しが始まるまでを対象にする。

- [SetupDiGetDeviceInterfacePropertyKeys](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceinterfacepropertykeys) と [SetupDiGetDeviceInterfacePropertyW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceinterfacepropertyw) は、デバイス情報セットとそのセットが列挙したインターフェイスの対応を検査する。失敗時は Win32 エラーを設定する。
- [CM_Get_Device_Interface_Property_KeysW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_property_keysw) と [CM_Get_Device_Interface_PropertyW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_interface_propertyw) は、セッションの仮想バスが公開したパスと照合する。セット破棄後も装置が有効な間は照会できる。CONFIGRET とスレッドの最終エラーは別に扱う。キー一覧の単位は 20 バイトの構造体の個数、値の単位はバイト数。
- [有効状態](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-deviceinterface-enabled) は 1 バイト、[インターフェイスのクラス GUID](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-deviceinterface-classguid) は SYS が登録した 16 バイトで、装置本体のセットアップクラスとは異なる。[FriendlyName](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devpkey-deviceinterface-friendlyname) はこの装置に登録していない。未登録の名前、無効期間中の照会、複数のインターフェイスを持つ実機への一般化は未検証。
- キーと戻り値の数値は Microsoft win32metadata `0a23c13af1db90043d98f5824f42802332ff113e` の [devpkey.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/shared/devpkey.h) と [cfgmgr32.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/cfgmgr32.h) で確認した。ヘッダー自体の取り込みはない。

### 仮想 SYS からのインターフェイス列挙

2026-12-31。自作バス上の 1 個の登録とその有効状態を、同じ SYS の開始処理と取り外し処理から観測できるようにした。

- [IoGetDeviceInterfaces](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iogetdeviceinterfaces) のクラス、任意の PDO、非アクティブを含む指定で選ぶ。空なら UTF-16 の NUL 1 個、該当すれば名前の後に NUL 2 個を返す。結果は呼び出し単位のコピーで、後から有効状態が変わっても保持する。
- [IoGetDeviceInterfacePropertyData](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iogetdeviceinterfacepropertydata) は Windows 8 以降の 8 引数。登録済みの名前を照合し、有効状態とクラス GUID をアプリと同じ属性定義から返す。中立と日本語を扱う。既定ロケール、予約フラグ、未対応属性、短い領域を区別する。
- [ExFreePool](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-exfreepool) はドライバーの仮想アドレス空間内で割り当てた先頭だけを受け取る。解放時に内容を消し、マッピングの参照範囲を閉じる。既存の非実行領域に 256 バイトずつ 8 枠を設け、要求サイズをゲスト外で管理する。枠が埋まれば資源不足、アンロード後に残れば診断する。実機のプール管理、IRQL の遷移やバスの並行列挙は未検証。

### 仮想カーネルのタグ付きメモリ

2026-12-31。Windows 10 バージョン 2004 以降の [ExAllocatePool2](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-exallocatepool2) を Win64 の 64 ビットのフラグとサイズ、32 ビットのタグで受け取る。サイズは上限の判定を終えてから狭める。[POOL_FLAGS](https://learn.microsoft.com/en-us/windows-hardware/drivers/kernel/pool_flags) の `POOL_FLAG_NON_PAGED` と `POOL_FLAG_PAGED` を個別に扱う。同期呼び出しだけのためともに仮想領域内の 16 バイト境界以上に配置し、要求部分をゼロ初期化する。非ページ領域の物理固定、割り込み下の挙動、実行可能な領域、明示的な未初期化やクォータは提供しない。非対応の例外送出指定は診断して停止し、未対応の種別、無効なサイズ、タグ 0 と枠不足には NULL を返す。[ExFreePoolWithTag](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-exfreepoolwithtag) は確保元のタグを照合し、`ExFreePool` でも解放できる。

### ドライバーが更新するインターフェイス属性

2026-12-31。Windows 8 以降の [IoSetDeviceInterfacePropertyData](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iosetdeviceinterfacepropertydata) に、自作のキーで中立ロケールの一時的な値を設定する。最初は [DEVPROP_TYPE_UINT32](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devprop-type-uint32) と [DEVPROP_TYPE_STRING](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/devprop-type-string) を扱う。データをコピーし、NULL 指定では該当するキーだけを削除する。標準インターフェイス属性の名前空間を保護する。設定上限は 4 件、値は 128 バイトまで。永続化、ロケール別の設定、他の型はエラーにする。

`DeviceReady` で初回の値を渡し、以後は同じドライバー専用の通信路で入出力要求の処理中に更新する。アプリは情報セットを作り直さず、照会ごとに現在の値を取得する。仲介側が送信元と処理段階を識別し、個数、重複、長さ、型と終端を一括検査する。キーと値の有効バイトだけを送信し、受信失敗時は直前の集合を保持する。デバイスやホストの実レジストリへの反映は行わない。

### 仮想デバイスの操作画面

`--pnp-device --workspace アプリ.exe ドライバー.sys` ではウィンドウを持つアプリを先頭に、仮想 SYS を 2 番目に固定した。後者は既存のドライバー専用ワーカーとして実行し、仲介側は要求元の通信路で処理を分ける。`seat` は起動引数を直接組み立て、追加アプリ、子プロセスの遅延起動、サービス、SYS への DLL 指定と組み合わせない。保存時にはセッションを指定する。画面転送の接続が切れてもプロセスは存続する。再起動ではドライバーの初期値を採用し、アプリが明示的に保存値を復元するまで区別して表示する。

2026-12-31。既存の Win32 の [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)、[ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile) に加え、前節の WDM、SetupAPI、Configuration Manager を使う。操作用の自作プログラムはデバイスに書いた値を読み戻し、別々の API で得た属性と比較する。保存時は一時ファイルを閉じてから [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw) の置換を指定し、再読込で 8 バイトのレコードを照合する。電源断時の永続性は未検証。

### 仮想デバイスの RDP 接続

2026-12-31。既存の表示中継プロセスから `--pnp-device` を明示した専用ワークスペースを起動する。`meter` は ARM64 アプリと x64 SYS、`meterarm` は x64 アプリと ARM64 SYS に固定し、Linux の CPU が変わってもこの対応を維持する。作業領域にプロファイル名と識別子を持たせ、保存データの所有範囲を確認する。素材の同一性は既存の配布マニフェストで検査し、接続先から SYS やパスを指定する機能は設けない。

### 仮想装置の操作時間の検査

2026-12-31。2 ISA の操作画面について、保存先と現在値が入れ替わっても検出できるように `tests/devmeter/steps.sha256` を用意した。一つの画面の期待値は操作側の ISA とセッション番号から決定する。起動時に全体のハッシュを照合し、測定中は操作前に検証済みの期待画面を使って全バイトの一致を確認する。各セッションの終了後に `tests/dirunit.c` がアプリとは独立して保存ファイルの数、名前、形式、値を確認する。

`tests/rdp-records` は既存の 1・2 画面の測定と、装置を使う 1・2・4 画面の測定を区別する。入力件数、5 区間、CPU、プロセス数、受信バイト数、分位点、重複と欠落を検査する。共有ページを含む RSS の合計と PSS を区別し、ホストから取得できない指標を空欄にする。

### 仮想デバイスの配布と再開

2026-12-31。試験の再現性のため、アプリとドライバーの両 ISA 版を同じ不変 ConfigMap に入れ、Pod の `items` で 1 組だけを公開する。`tools/desktop-plan` は対象の組とゲスト内の表示名を固定し、顧客名から作るセッション識別子を初期化と本体の両方に設定する。`tools/tenant-plan` で命令列と識別子を再検査する。`meter` ではスコープのない設定を生成しない。Kubernetes v1.38 core/v1 の [ConfigMap の投影](https://kubernetes.io/docs/concepts/configuration/configmap/) と [Pod の隔離要件](deploy.md) を適用する。

プロセス終了で消えるデバイスの状態とアプリの保存値は別々に検査する。再開時に反対の ISA で保存値を読み、F3 の後にだけ現在値が戻ることを画面全体で確認する。RDP は専用ソケットを使う。Kubernetes のネットワークやボリュームの分離、Windows ドライバーの実機動作は別の評価が必要。

### RDP の部分描画で転送する矩形

2026-12-31。MS-RDPBCGR 63.0 の [TS_UPDATE_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/d681bb11-f3b5-4add-b092-19fe7075f9e3) と [TS_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/84a3d4d2-5523-4e49-9a48-33952c559485) に従い、終端を含む座標・幅・高さと下から上の画素列を矩形ごとに計算する。全画面は従来の 1024 × 4 のまま。差分時は 4 行ごとに左右を 128、32、8 画素の順で比較する。変更があるとき最後の 8 画素を残し、16・24 ビットのいずれでも各行のバイト数が 4 の倍数になる。

隣接して左右端がそろう領域を 4096 画素まで縦に連結する。変更のない行のまとまりや転送待ちの別フレームを含めない。これで更新時の矩形ヘッダー数と色変換量を抑え、既存の変換領域 12 KiB、パケット内の 14 KiB・96 矩形の上限を保つ。受信側で全画素を再構成して照合するため、座標やパケット数だけで合格にしない。

### デバイスインスタンスのプロパティと保存範囲

Windows 11 向けに [IoSetDevicePropertyData（2022-04-18）](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iosetdevicepropertydata) の Windows 8 以降の扱いを採用し、フラグ 0 と PLUGPLAY_PROPERTY_PERSISTENT の両方を保存対象にした。値 1 は [Microsoft WDF UMDF 2.15 の宣言](https://github.com/microsoft/Windows-Driver-Frameworks/blob/main/src/publicinc/wdf/umdf/2.15/wudfwdm.h)、取得は [IoGetDevicePropertyData（2024-02-22）](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iogetdevicepropertydata) を参照。[インターフェイス用の DDI（2022-04-21）](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-iosetdeviceinterfacepropertydata) と格納先を分け、後者の独自値はセッションで破棄する。

対象は `ROOT\INCHIKI\0000` の PDO、言語中立、独自キー 4 個まで。UINT32 と終端を含め 128 バイト以内の UTF-16 文字列を扱い、NULL と長さ 0 の指定で削除する。AddDevice の前にドライバーが仲介側の値を取得する。書き込み時は全項目の候補を仲介側で検査し、承認後にドライバー側の値を更新する。オンライン時の変更は IRP 完了前に限る。アプリは SetupDiGetDevicePropertyW / Keys と CM_Get_DevNode_PropertyW / Keys で再照会できる。Linux の装置やカーネルには接続しない。

永続化には `--state-scope TENANT/SESSION --state FILE --pnp-device EXE SYS` を使う。スコープなしの保存は認めず、ファイルなしの実行はメモリー内に限る。製品レコードと識別子レコードの間に IBPNP 版 1、長さ、値を格納する。値がないときは追加領域を書かず、従来形式を読み込める。値が残るボリュームの旧ランタイムでの読取は対象外。異常終了時の耐久性は未検証。

保存領域を増やさずに従来のレジストリ上限を維持するため、値の格納枠 37,120 バイトを直列化後のサイズで共有した。通常の書き込み、MSI 登録案、PDO 更新、ロードと保存の各経路で合計を検査する。装置値は通常のキー列挙に公開しない。空の照会を繰り返すと応答バッファ全長の課金で通信枠を使い切ったため、固定ヘッダーと実際の符号化長だけを数える。通信上限は維持した。

### SetupAPI の一覧への追加、選択、削除

Windows 11 向け。2026-12-31 に次の資料からローカルの情報セットで扱う範囲を決めた。

- [SetupDiCreateDeviceInfoListExW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdicreatedeviceinfolistexw)（2023-02-09）、[SetupDiGetDeviceInfoListDetailW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetdeviceinfolistdetailw)（2024-11-20）、[SP_DEVINFO_LIST_DETAIL_DATA_W](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/ns-setupapi-sp_devinfo_list_detail_data_w)（2024-02-22）。クラス未指定時は GUID_NULL。ローカルではリモート用ハンドルと機械名の先頭をゼロにする。A / W ともにポインターは位置 24、機械名は位置 32、全長は各 296 / 560 バイト。
- [SetupDiOpenDeviceInfoW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdiopendeviceinfow) と [SetupDiOpenDeviceInterfaceW](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdiopendeviceinterfacew)（2023-02-09）。明示的な NULL または空のインスタンス ID は仮想ルートを開く。独自デバイスとルートを追加順に列挙し、同じ要素を再び開いても重複させない。所有デバイスのない DIODI_NO_ADD を拒否。開いた後に任意出力のサイズが不正と分かっても要素は残す。
- [SetupDiSetSelectedDevice](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdisetselecteddevice) と [SetupDiGetSelectedDevice](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdigetselecteddevice)（2024-02-22）、[SetupDiDeleteDeviceInfo](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdideletedeviceinfo) と [SetupDiDeleteDeviceInterfaceData](https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdideletedeviceinterfacedata)（2021-10-13）。選択は一覧ごとに持つ。所有デバイスを一覧から削除すると同じ一覧内の対応するインターフェイスと選択を破棄する。削除後の再追加時は新しい通し番号を付ける。別の一覧と開いている入出力ハンドルには触れない。

定数と配置の参照は [Microsoft win32metadata 0a23c13 の SetupAPI.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/SetupAPI.h)。仮想ルートのプロパティはインスタンス ID だけ。別マシン、対話式セットアップ、ドライバー一覧の継承、取り外しの取消は扱わない。Windows 参照用 PE は空の一覧と試験専用名を使い、実機のデバイスを列挙しない。

### 構成マネージャーでデバイスを見つける

2026-12-31。Windows 11 日本語版 26H2（[一般提供 26300.10253、KB5143899](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information)）を対象とする。試験では私有バスの列挙子、セットアップクラス、インターフェイスクラスを区別した。

- [CM_Enumerate_Classes](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_enumerate_classes) と [CM_Enumerate_EnumeratorsW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_enumerate_enumeratorsw)（ともに 2024-02-22）。先頭は 0、末尾は CR_NO_SUCH_VALUE。仮想ツリーの HTREE と、装置があるときの ROOT を返す。長さには終端を含める想定で、列挙子名の返却長は対象機との比較が必要。
- [CM_Get_Device_ID_List_SizeW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_id_list_sizew)（2024-11-20）、[CM_Get_Device_ID_ListW](https://learn.microsoft.com/en-us/windows/win32/api/cfgmgr32/nf-cfgmgr32-cm_get_device_id_listw)（2023-02-09）。A/W でサイズと取得に同じ選択条件を使う。各 ID の終端に加えて一覧の終端 1 文字を数える。サイズは文字数、W の書込先はその 2 倍のバイト数。足りなければ部分的な ID を書かない。現在の仮想ツリーはルートと子 1 台で、常に現在の構成だけを表示する。
- [Microsoft win32metadata 0a23c13 の cfgmgr32.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/cfgmgr32.h) のフラグ値と CONFIGRET を確認。列挙子、列挙子と機種 ID、バス上の親子、セットアップクラス、現在接続中の条件に対応する。GUID は COM と共通のパーサーで検査する。サービス名による生成や電源、取り外し、トランスポートの関係は CR_CALL_NOT_IMPLEMENTED を返す。ホストでのデバイス探索やサービス登録は行わない。

### デバイスの管理画面と再起動

アプリは仮想ルートの ID を取得し、CM_GETIDLIST_FILTER_BUSRELATIONS と PRESENT で子を選び、インターフェイスから開いたハンドルを保持する。一覧で選択したデバイスを SetupDiGetSelectedDevice で確認してから入力を受ける。ルートは読取専用。管理番号の下書きはアプリのメモリーに置き、保存時だけ自作 SYS に 4 バイトを書き込む。WriteFile の後、ReadFile、SetupAPI、構成マネージャーの照会結果を突き合わせる。再読込でハンドルと一覧を作り直す。削除の確認中は F5 で取り消せる。番号とタイトルの更新は個別の DDI であり、途中の障害に対する 2 項目の原子性は未検証。

RDP で既存の再起動試験に削除を加えた際、保存ファイル不変という検査条件に反した。再起動を「取り消し」「確定」「削除後の照会」の 3 回に分け、不変であるべき段階の SHA-256 を照合する。確定時はハッシュ変化に加え、独立した読取処理がレコードの消失を検査する。接続先の許可リスト、証明書、旧コード拒否、所有者とセッションの照合は両プロファイルでも維持する。

### 顧客ごとの管理番号

`tools/tenant-plan` の Namespace とセッションを保存データのスコープに用いる。スコープを省略した inventory の生成は拒否する。初回と再開時で共通の 4 ファイルを固定し、Pod に渡す 2 ファイルだけを選び直す。管理番号が実行 CPU や一時的な画面に依存しないことを確認できる。画面の全画素とプロセス終了後の保存データは独立に検査する。既存の仮想装置のアプリと区別し、管理画面用の日本語のタイトル、値、保存してはならない別の項目の有無まで照合する。

### 浮動小数点数を整数値へ丸める命令

2026-12-31。Windows 11 26H2 の AMD64 PE 向けに [Intel SDM 2B 253667-093 の ROUND 系 4 命令](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=591) と [2A 253666-093 表 2-19 と表 2-20](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=57) を確認した。既存の ARM64 FRINT 系は [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の丸め方向に合わせて対照試験に使う。

`66 0F 3A 08..0B` に限り、スカラーは 4 または 8 バイトを読み、上位レーンを保持する。パック形式は 16 バイト境界を検査する。即値と RIP 相対変位をすべて読んでからアドレスを確定する。即値ビット 2 が立てば MXCSR.RC を選び、ビット 3 は精度例外だけを抑える。DAZ に従うが入力の非正規化数フラグを立てず、既存フラグは消さない。ARM64 の FZ に伴う FPSR の動作は別に扱う。丸め本体は共通の整数演算で実行する。

`tests/laneround` の自作 PE は 32 バイトずつ単精度 4 個と倍精度 2 個を処理する。各組の 23 ベクトルには 4 方向のスカラーとパック、制御レジスター選択、微小数の扱い、例外状態を含めた。検査側はビット列を符号・指数・仮数に分離し、整数で比較する。VEX とマスク解除時のトラップは未対応。SSE4.1 全体の対応を CPUID に追加していない。

### レーン選択と絶対差の和

Windows 11 26H2 の AMD64 PE 向けに 2026-12-31 に参照した [Intel SDM 2A 253666-093 BLEND 系](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=197)、[2B 253667-093 PBLEND 系](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=239)、[MPSADBW](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=140)、[MOVNTDQA](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=98) のレガシー形式を実装。ARM64 PE では [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の BSL、UABDL、UABAL などを使い、両 PE と独立したバイト単位の照合を行う。

選択対象を即値または XMM0 の各レーンの符号ビットで決める。宛先が XMM0 でも変更前の値を使い、ビット列のまま転記する。差の合計は元のバイト列の重なりを保って 8 個を作ってから宛先へ書く。MOVNTDQA の通常のゲスト RAM 読み取りには既存の 16 バイト境界検査を使う。書き込み結合メモリ、実機キャッシュや機器のタイミングを再現するものではない。

### 横方向の加減算と内積

2026-12-31。Windows 11 26H2 の AMD64 PE を対象に Intel SDM 253666-093 の [ADDSUB](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=147)、[HADD・HSUB](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=554)、[DPPD・DPPS](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=395)、[LDDQU](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=655)、253667-093 の [MOVDDUP](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=55) と [MOVSHDUP・MOVSLDUP](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=119) を確認した。ARM64 は [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) の FMUL と FADDP などで比較する。

内積では選択された入力だけを乗算し、選択されなかった積を正のゼロとする。積ごとにゲストの規則で丸め、左右の組ごとに加算した後で合算する。出力のマスクは最後に適用する。水平方向の加減算も両方のレジスターを読み終えてから結果を書き戻す。複数の NaN が競合する場合の伝播順は仕様上実装依存のため、演算順に既存の二項演算の規則を使う。比較用の PE は厳密に表現できる符号付きバイトを使用し、例外や丸め順による差は命令単体で検査する。MOVDDUP のメモリ入力では 8 バイト、LDDQU では指定された 16 バイトのみを検査する。

### CRC32 系命令と機能照会

2026-12-31 に [Intel SDM 2A 253666-093 の CRC32](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=323)、[Arm ACLE ad4d77f の CRC32](https://arm-software.github.io/acle/main/acle.html#crc32-intrinsics) と [Arm Compiler armasm 6.9 の CRC32C](https://support.arm.com/documentation/100069/0609/A64-General-Instructions/CRC32CB--CRC32CH--CRC32CW--CRC32CX?lang=en)、[IsProcessorFeaturePresent の機能番号](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-isprocessorfeaturepresent) を確認した。対象は Windows 11 26H2。PC の機能照会は実行ホストに依存させない。

AMD64 の CRC32 命令は CRC32C を計算する。ARM64 は CRC32 と CRC32C を区別し、各 4 幅を実装したため機能番号 31 を有効にした。AMD64 の SSE4.2 全体のビットは維持した。初期値と最後の反転はゲストの処理に従い、1 命令ごとに 32 ビットの結果だけを返す。AMD64 のデータ取得は既存のビット走査と共有し、REX の有無による上位バイトと下位バイトの区別を 1 バイト入力に適用する。ARM64 の幅指定と sf が矛盾する組は拒否する。

### 文字列の SIMD 比較

Windows 11 26H2 向けに 2026-12-31 に確認した [Intel SDM 2B 253667-093 の第 4.1 節](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=3)、[明示長](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=262)・[暗黙長と PCMPGTQ](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf#page=272) を使用する。AMD64 でレガシーの PCMP(E/I)STR(I/M) と PCMPGTQ を実装。明示長は 32 ビット、REX.W なら 64 ビットで符号付きの絶対値を飽和させる。暗黙長は 1 バイトまたは 2 バイトの要素がゼロになる位置を使う。

任意一致、範囲、各位置の一致、順序一致を分ける。末尾を越えた順序一致ではベクトルに存在する位置だけを比較する。一方、ベクトル内に存在しても有効長の外にある位置には表 4-7 を適用する。マスク付きの否定では第 2 入力の有効長までを反転する。XMM0 や RCX に出力する前に両入力を確定する。CPUID で拡張命令群を一括で広告する変更は含めていない。

### ローカルのセッション識別

Windows 11 26H2 日本語版を対象とし、2026-12-31 に Microsoft Learn の [64 ビット PEB](https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-peb)、[ProcessIdToSessionId](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-processidtosessionid)、[WTSQuerySessionInformationW](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsquerysessioninformationw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsquerysessioninformationa)、[情報クラス](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ne-wtsapi32-wts_info_class)、[解放手順](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsfreememory)、[システムエラー一覧](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--6000-8199-) を確認した。[SDK 公開ヘッダー 0a23c13](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/WtsApi32.h) は数値の照合に使った。

ブローカーごとにセッション番号を割り当てる。対話用を 1、専用サービスとデバイス用のワーカーを 0 とするのは現在の仮想環境の方針。64 ビット PEB の 0x2c0 には開始時の値を記載し、アプリが後から書ける欄を判定には使わない。PID 照会は OpenProcess の照会権限判定を共有する。自身と起動した生存中の子が対象で、列挙の可否と照会権限を区別する。

WTS はローカルの現在のセッションに限定する。番号は ULONG、利用者名とドメイン名は既存の仮想アカウントと端末名を使う。対話用の両名は ASCII 範囲、セッション 0 では空文字列とした。A と W の返却長は終端込みのバイト数。各バッファーを独立して確保し、通常のヒープと解放経路を分ける。リモートのサーバーハンドルや未実装の情報クラスは 50、範囲外のセッションは 7022。エラーの優先順序・セッション 0 の名前は対象版での照合が残る。

### 接続と切断をウィンドウに通知する

2026-12-31、Windows 11 26H2 向けに [登録](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsregistersessionnotification)、[解除](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsunregistersessionnotification)、[WM_WTSSESSION_CHANGE](https://learn.microsoft.com/en-us/windows/win32/termserv/wm-wtssession-change)、[接続状態の照会](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ne-wtsapi32-wts_info_class) を確認した。値の照合は SDK 0a23c13 の [WtsApi32.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/WtsApi32.h) と [WinUser.h](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/WinUser.h)。

`seat --interactive serve` で受理した画面接続をリモート端末とみなす。最初は WTSDisconnected。画面への接続で WTSActive、切断で WTSDisconnected に戻す。RDP のログイン画面を開いただけの段階では接続扱いにしない。管理側から直接起動した通常のローカル対話セッションは WTSActive とする。接続プロトコルの種別、サービスの接続状態、ロック・ログオン・ログオフ、別の端末サーバーの管理は対象外。

中継側が子を起動するときだけ `--seat-events` で非公開パイプの通知を有効にする。既存の入力と同じパイプにする理由は、操作の取り消し、切断、次の接続を順に渡すため。外部入力の検証では通知用バイト 0xf0 を許可しない。ブローカーは通常の入力を 1 件まで先読みでき、消費を要求されるまでフォーカスや実行予算を変えない。通知でも入力予算を与えない。セッション状態はブローカーが保持する。先行する通常入力や満杯の宛先キューがある場合は順序を守るため通知が遅れる。

登録は生存中の自プロセスのトップレベル HWND に限定する。登録済みの再登録はフラグを無視して参照数を増やし、解除ごとに減らす。登録済みの各窓に 0x02b1 と接続 3 または切断 4、対話セッション番号を渡す。モーダル表示中は元の窓のキューを保存する。受信側すべての空きを先に確認し、満杯なら配信を保留する。全セッション指定でも対象はこのブローカーの対話セッションだけ。制限到達時の互換性と解除時のエラー値は対象版で要照合。

### サービスのセッション通知

Windows 11 26H2 を対象に 2026-12-31 に確認した [SERVICE_STATUS](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status)、[登録](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-registerservicectrlhandlerexw)、[状態の報告](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-setservicestatus)、[HandlerEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lphandler_function_ex)、[WTSSESSION_NOTIFICATION](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-wtssession_notification) と [SDK 0a23c13](https://github.com/microsoft/win32metadata/blob/0a23c13af1db90043d98f5824f42802332ff113e/generation/WinSDK/RecompiledIdlHeaders/um/WinUser.h) を根拠にした。

自動起動する専用サービスを含む既存のインストール済みデスクトップで、拡張ハンドラーが SERVICE_ACCEPT_SESSIONCHANGE を設定したときだけ通知する。ブローカーは制御番号 14 と接続または切断の理由を内部の通知にまとめる。制御要求を発行できる一般のクライアントにも 14 や内部用の値を渡す権限はない。ホストのポインターやデスクトップ操作の権限はサービスに渡さない。ゲストのディスパッチャースレッドは自分のスタックに構造体を作り、サイズ 8 と対象の対話セッション番号を各 4 バイトで設定してコールバックを呼ぶ。登録時のコンテキストは同じゲスト内だけで保持する。

未応答の通知は 1 件に制限する。次の状態遷移はパイプで待ち、同一セッション内のウィンドウとの配信順を守る。受理済みの通知が残る場合はその返答を待ってから停止要求を出す。起動前の通知の再送、共有プロセスサービス、ユーザー切替、サービスの応答異常からの復旧は未対応。通知に対する非ゼロの応答と 10 秒の制限超過は診断を出して試験を停止する。

### 対話セッションの列挙とリモート判定

Windows 11 26H2 を想定し 2026-12-31 に確認した資料は [WTSEnumerateSessionsW](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenumeratesessionsw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenumeratesessionsa)、[WTS_SESSION_INFOW](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ns-wtsapi32-wts_session_infow)、[WTS_INFO_CLASS](https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/ne-wtsapi32-wts_info_class)、[WTSGetActiveConsoleSessionId](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-wtsgetactiveconsolesessionid)、[GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics)、[TOKEN_INFORMATION_CLASS](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ne-winnt-token_information_class) と [GetTokenInformation](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-gettokeninformation)。

ローカルのサーバー、予約値 0、版 1 に限定し、呼び出し側から見える対話セッション 1 件を返す。番号、名前のゲストポインター、状態を 24 バイトの領域に書き、終端込みの名前を同じ割り当てに続ける。利用者名やコンピューター名と端末の名前は区別する。接続スナップショットの A と W は個別に解放できる。トークンの照会権限とサービスからの制限は維持する。

仮想コンソールは Console、画面中継を有効にして起動したセッションは IB-Remote#1 とした。後者には物理コンソールが付いていないためアクティブコンソール番号を 0xffffffff とする。リモートセッションへの所属は切断中も維持する。WTSConnectState はブローカーが受け取った接続・切断に応じて変わる。WTSClientProtocolType はコンソールでは 2 バイトの 0。画面中継だけでは通信方式が確定しないので、リモートでは未対応エラー 50。WTSIsRemoteSession は Server 2025 x64 の A、W で確認した 1 バイトの BOOLEAN を用いる。セッション番号と接続状態は各 4 バイト、プロトコルは 2 バイトのまま。

### RDP の 32 ビット色

2026-12-31。MS-RDPBCGR 63.0 の [TS_UD_CS_CORE](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/00f1da4a-ee9c-421a-852f-c19f92343d73)、[TS_BITMAP_CAPABILITYSET](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/76670547-e35c-4b95-a242-5729a21b83f6)、[TS_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/84a3d4d2-5523-4e49-9a48-33952c559485) を参照。高色深度が 24、32 bpp の対応と要求の 2 ビットが揃った場合に 32 を選択する。能力交換で色深度が合わなければ描画に進まない。画面自体は RGB のまま。追加するのは 32 ビットの圧縮時に使う 1 行 1,024 バイトの作業領域。全幅 3 行または 3,072 画素以下の矩形に分け、非圧縮でも従来の各 12 KiB の領域内に収める。直前の画面は変更領域の判定にのみ使う。

[MS-RDPEGDI 34.0 (2024-04-23)](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi) の [RDP6_BITMAP_STREAM](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/9b422f69-8e05-4c6d-b6fb-fa02ef75a8f2)、[走査行の差分](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/c5f101a0-7e67-4f3c-a678-d9760ce8921c)、[符号化](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/7c190070-aabe-4b70-a8dc-0e88f503ae68)、[長い繰り返し](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpegdi/f7e4c717-669e-4f31-8b34-e8f5ab2e107e) に従い、BGRA から A、R、G、B の各面を下から順に生成する。各面の先頭行は絶対値、次の行から 8 ビット符号付き差分。行の先頭の暗黙値はゼロで、行をまたぐ繰り返しは使わない。色差変換と間引きは行わない。アルファは 255 で固定し、相手が DRAW_ALLOW_SKIP_ALPHA を指定した場合だけ省略する。圧縮ヘッダーを含めて小さくならない矩形は非圧縮の BGRA を送る。

### 仮想画面の機器、表示設定と GDI

2026-12-31。Windows 11 26H2 向けに Microsoft Learn Win32 の [EnumDisplayDevicesW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaydevicesw)、[DISPLAY_DEVICEW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-display_devicew)、[EnumDisplaySettingsW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaysettingsw)、[EnumDisplaySettingsExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaysettingsexw)、[DEVMODEW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-devmodew)、[GetDeviceCaps](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getdevicecaps) を参照。

主画面は既存の GetMonitorInfo と共通の `\\.\DISPLAY1`。その下に Monitor0 が 1 台ある。名前の比較は合成した ASCII 範囲で大文字小文字を区別しない。ホストの画面情報は照会しない。DISPLAY_DEVICE の A / W は 424 / 840 バイト、DEVMODE は A が 124 / 156、W が 188 / 220 バイト。EnumDisplaySettings は dmDisplayFrequency まで返し、長い構造体の末尾 32 バイトを保持する。Ex は指定されたサイズで返す。モニターの PnP インターフェイス名、ドライバー固有データ、未定義のフラグは未対応とする。

起動時の表示設定が 1 種類のため、番号 0、現在値と既定値の画素寸法は同じ。番号 0 では位置と固定出力のフラグを立てない。位置は (0, 0)、回転・拡縮なし。作業領域や接続端末の色深度には依存しない。GetDeviceCaps は有効な DC について表示機器の種類、表示寸法とデスクトップ寸法、32 ビット、1 面、色数区分、96 DPI、機器の既定更新頻度を返す。メモリー DC に選択中の画像形式は GetObject で別に調べる。動的なモード変更、実測の物理寸法、ほかの能力番号には未対応。

### ビットマップの行の読み書き

2026-12-31。Windows 11 26H2 向けに Microsoft Learn の [GetDIBits](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getdibits)、[SetDIBits](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setdibits)、[BITMAPINFOHEADER](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfoheader) を参照した。ビット数 0、出力配列なしで属性を照会する。画素を転送するときはサイズ 40 のヘッダー、元画像と等しい寸法、BI_RGB、24 または 32 ビットに限定。単色のビットマップは白黒の RGB で読み出せる。デバイス依存ビットマップの内部の行境界は 2 バイト、呼び出し側の配列は 4 バイト。32 ビット同士は第 4 バイトを保ち、24 ビットからの変換ではゼロにする。余白は読み出した画素の末尾にゼロで補い、隣の行や過去のバッファーの内容を含めない。

転送前に選択状態、対象行、全バイト数、アクセス権、処理量を確認。DC に選択されたビットマップ、画素・ヘッダーと対象 DIB の重複、パレット指定、圧縮データは拒否する。入力の符号反転には符号なし整数を用い、最小の負数を高さとして受け取ってもオーバーフローしない。部分転送の先頭行、戻り値と属性の更新は Windows 比較用の `dibrows` で独立に観測する。

### 画像配列のウィンドウへの直接描画

2026-12-31。Windows 11 26H2 向けに [StretchDIBits](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-stretchdibits)、[SetDIBitsToDevice](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setdibitstodevice)、[BITMAPINFO](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-bitmapinfo) を確認。入力画像の複製を作らず、同期呼び出し中に検証したゲストのバイト列を既存の拡縮処理から読み取る。入力にハンドルを発行しない。描画先がウィンドウなら従来どおりブローカーが許可する領域だけを更新する。直接描画でも既存の描画量の上限を適用する。

24 / 32 ビット無圧縮、色指定 DIB_RGB_COLORS、40 バイトのヘッダー、縦横最大 2,048。StretchDIBits は正の矩形と SRCCOPY、SetDIBitsToDevice は画像の一部の走査行を渡す場合に対応する。画像の高さの符号と矩形の大きさの符号は別に扱う。反転する矩形、範囲外の切り出し、カラーインデックス、描画先と入力画素の重複は拒否する。原点からの等倍転送は先頭の指定行数を使う。拡縮時の転送元 Y と部分転送の開始行は下端基準で、行の並びだけを高さの符号から求める。下から格納した帯が要求領域の上に出る場合の戻り値は、上にはみ出した行を引く。これらは 26100.34034 の自作試験での観測に基づく。原点以外の等倍転送と転送先のクリップを dibedge で別途比較する。

### 仮想画面のデバイス情報

2026-12-31。Windows 11 26H2 向けに Microsoft Learn の [GetDC](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdc)、[ReleaseDC](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasedc)、[CreateDCW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createdcw)、[CreateICW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createicw)、[DeleteDC](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-deletedc)、[CreateCompatibleBitmap](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createcompatiblebitmap) を確認。

`GetDC(NULL)` とデスクトップ HWND の共通 DC は元の呼出スレッドと HWND を照合して `ReleaseDC` で返す。`CreateDC` / `CreateIC` の A・W は DISPLAY または列挙した仮想アダプターの名前を受け、`DeleteDC` で解放する。特定プリンター、モード変更、ポート指定は未対応。表示 DC は作成元スレッドの終了時に失効する。DC に表示用バッファーを割り当てず、メモリー DC と合わせて 8 個までとした。互換画像は 32 ビット、互換メモリー DC の初期画像は 1 ビット。

この実装では画面全体の DC に対する要求を機器情報、文字寸法、属性とクリップ範囲の照会などに制限する。画面を転送元にする操作も拒否。既存の自プロセスのウィンドウ、私有画像への描画は継続。Windows の通常のデスクトップ描画の一部を制限しており、顧客間隔離の合格条件は別途検証を要する。

### 部分転送の開始行と並び

`GetDIBits` / `SetDIBits` の開始行を常に下端から数える。残り行数で要求を切り詰め、転送領域の上端を画像の高さ − 開始行 − 実際の行数で求める。負の高さの配列はこの範囲の上から順に並ぶ。DIB セクション自体の格納方向は別に扱う。これは上記の公開仕様を読んだうえで、自作 PE の [Server 2025 x64 の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52938439189/job/163898329557) に合わせた判断。`SetDIBitsToDevice` の座標規則は独立に比較する。

### 仮想インターフェイスの状態と転送量

2026-12-31。Windows 11 26H2 向けに Microsoft Learn の [GetIfEntry2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getifentry2)、[GetIfEntry2Ex](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getifentry2ex)、[GetIfTable2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getiftable2)、[GetIfTable2Ex](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getiftable2ex)、[MIB_IF_TABLE_LEVEL](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ne-netioapi-mib_if_table_level)、[MIB_IF_ROW2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_if_row2)、[MIB_IF_TABLE2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_if_table2)、[FreeMibTable](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-freemibtable) を確認。統計の区別には [ドライバー向けの各フィールドの説明](https://learn.microsoft.com/en-us/windows-hardware/drivers/network/mib-if-row2) も参照。

1 行 1,352 バイト、先頭の件数から 8 バイト境界にそろえる。既存の仮想ループバックのインデックス、LUID、GUID、MTU、表示名を使う。表ごとに独立した領域を所有し、後から別の送受信が発生しても書き換えない。個別取得は LUID を優先する。フィルターのない仮想インターフェイスでは通常表と下層の表の値が一致する。統計なしの指定は仲介プロセスへの問い合わせを行わない。

仲介プロセスは各セッションで送受信の回数とバイト数を各 64 ビットで持つ。照会の要求にペイロードを許さず、応答を 32 バイトに固定した。UDP は空データグラムを 1 件とし、宛先なし、受信容量不足などで受信キューに入らないものは受信側の破棄に数える。ストリームは実際に受け渡せた部分を 1 件とする。読み出しや待ちの再試行時には増やさない。ペイロードの長さと仮想キューに渡った単位を計数している。物理回線のヘッダー、分割、再送、Windows の実機のカウンターとの厳密な一致は対象外。Linux の通信や他のセッションの構成、アドレス、識別子は取り込まない。

### IPv4・IPv6 の機器別設定と名前

2026-12-31。Windows 11 26H2 向けに [GetIpInterfaceTable](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getipinterfacetable)、[GetIpInterfaceEntry](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-getipinterfaceentry)、[InitializeIpInterfaceEntry](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-initializeipinterfaceentry)、[MIB_IPINTERFACE_ROW](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_ipinterface_row)、[MIB_IPINTERFACE_TABLE](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_ipinterface_table) を確認。168 バイトの行を 8 バイト境界に置く。既存の IPv4・IPv6 経路を確認したうえで 1 件ずつ返す。仮想機器の MTU とメトリックはアダプター情報と共有する。転送・近隣探索・既定経路は無効。統計は機器単位であり、この設定表には複製しない。

[ConvertInterfaceLuidToNameA](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-convertinterfaceluidtonamea) / [W](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-convertinterfaceluidtonamew)、[ConvertInterfaceNameToLuidA](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-convertinterfacenametoluida) / [W](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-convertinterfacenametoluidw)、[if_indextoname](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-if_indextoname)、[if_nametoindex](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-if_nametoindex) を確認。`loopback_1` は本実装での仮想機器名とした。表示用の別名、DNS ホスト名、GUID は別々に扱う。`if_indextoname` が呼出側のポインターを返すため IP Helper の返却経路を 64 ビットにした。外部インターフェイス、通信設定変更、実機ドライバーのロードには対応しない。

### 同じデスクトップの両 ISA で通信を確認

2026-12-31。Windows 11 26H2 の [WSAEventSelect](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsaeventselect)、[WSAEnumNetworkEvents](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsaenumnetworkevents)、[MsgWaitForMultipleObjectsEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex)、[send](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-send)、[recv](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-recv) を参照。自作アプリは Win32 のイベントで双方の準備を待ち、IPv4 / IPv6 の UDP 受信、両プロセスの終了通知、UI メッセージをまとめて待機する。ソケットと機器情報は仮想セッション内に限る。各 PE は同じソースの別ビルドで、起動順にかかわらず x64 は左、ARM64 は右を担当する。

自分の送受信の件数とバイト数は各プロセスで数え、受信側で連番を基に 24 / 256 / 1,024 バイトの内容を検証する。機器全体の送信量と破棄件数は GetIfEntry2 から得る。履歴は各ウィンドウのメモリーに 3 件まで保持。VPN 接続、物理機器、外部アドレスは扱わない。

### IP 設定の初期値とデスクトップごとのループバック

2026-12-31。[InitializeIpInterfaceEntry](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-initializeipinterfaceentry) の初期値の説明と [MIB_IPINTERFACE_ROW](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_ipinterface_row) に対する実測には差があった。補助環境の 26100.34034 では Family、LUID、Index、BaseReachableTime、RetransmitTime、PathMtuDiscoveryTimeout、NlMtu がゼロ。残る各バイトはパディングも含めて全ビットが 1。照会前の初期化と照会後の値の組み立てを分けた。日本語版 26H2 で同じかは未検証。

Kubernetes v1.38 向けに、通信モニターは 1 個の不変 [ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/) を各顧客の名前空間に作り、2 ファイルとも同じ Pod に渡す。状態の識別子を必須とし、ホスト ISA の指定にかかわらず両方を起動する。再開用の起動順変更でも入力ファイルは共通。仮想 UDP のキュー、イベント、接続状態を PVC に書かない。比較用のローカル試験で使う RDP 中継は運用者側に置く。

### 仮想ループバックの 2 プロセスを使った応答時間

2026-12-31。`tests/traffic/rounds.sha256` は送信直後の途中画面を完了と数えないため、双方の描画が終わった自作アプリの P6 出力全体を 32 枚分記録した。`tests/folio-ui traffic` は両方の起動順で、`tools/rdp-profile --traffic` は RDP 経由で同じハッシュを照合する。応答時間の計測に使う接続は手元の専用ソケット。CPU と RSS はサーバー側のプロセス群のみを集計する。RSS 合計は共有ページを重複計上しうる。

### セッション内の UDP 統計と待受一覧

2026-12-31。Windows 11 26H2 向けに Microsoft Learn の [GetUdpStatistics](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudpstatistics)、[Ex](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudpstatisticsex)、[Ex2](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudpstatisticsex2)、[MIB_UDPSTATS](https://learn.microsoft.com/en-us/windows/win32/api/udpmib/ns-udpmib-mib_udpstats)、[MIB_UDPSTATS2](https://learn.microsoft.com/en-us/windows/win32/api/udpmib/ns-udpmib-mib_udpstats2) を参照。IPv4 と IPv6 の送信数、受信数、待受なし、受信エラーを分ける。受信数はキューへの格納時に加算し、ゼロ長データグラムも含む。MSG_PEEK による読み取りや再試行では増やさない。宛先がない場合は NoPorts、キュー満杯または接続先と異なる送信元による破棄は InErrors とした。この分類の Windows での照合は未了。

[GetUdpTable](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudptable)、[GetUdp6Table](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudp6table)、[IPv4 行](https://learn.microsoft.com/en-us/windows/win32/api/udpmib/ns-udpmib-mib_udprow)、[IPv6 行](https://learn.microsoft.com/en-us/windows/win32/api/udpmib/ns-udpmib-mib_udp6row) に基づき、仲介プロセスから集計値と最大 32 個の待受状態を 1 回で受け取る。送信元のホスト情報や他のセッションを調べない。サイズ照会後に件数が増えた場合は再び必要量を返す。並べ替えはアドレスと数値のポート順で行い、行への書き込み時にネットワークバイト順に直す。スコープ ID は仮想ループバックでゼロ。所有プロセスの照会や外部経路は対象外。

### 重ならないビットマップの部分転送

[SetDIBitsToDevice](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setdibitstodevice) で画像の帯が描画要求に重ならない場合、26100.34034 の `dibedge` では上下どちらの格納方向でも渡した 3 行が戻り、画素は不変だった。入力の行数と実際に更新された画素数を別に扱う。上側と下側の離れた帯を含む `dibgap` で条件をさらに分ける。

### Windows Installer 5.0 の複製ファイル

2026-12-31、Windows 11 26H2 日本語版を目標に [DuplicateFile 表](https://learn.microsoft.com/en-us/windows/win32/msi/duplicatefile-table)、[InstallFiles](https://learn.microsoft.com/en-us/windows/win32/msi/installfiles-action)、[DuplicateFiles](https://learn.microsoft.com/en-us/windows/win32/msi/duplicatefiles-action)、[RemoveDuplicateFiles](https://learn.microsoft.com/en-us/windows/win32/msi/removeduplicatefiles-action) を参照。新規導入で InstallFiles 後の DuplicateFiles に限る。選択された Component_ について同じ CAB 内の File_ を検査し、費用計算済みの Directory 行から複製先を決める。DestName が空なら元の長い名前を使う。元と同じファイル名・ディレクトリは処理しない。AppSearch や任意のプロパティによるパス、元ファイルの外部参照、既存製品の上書き・修復は対象外。未解決の宛先は診断して中断するため Windows のスキップ動作とは異なる。

各宛先の容量を個別に計上する。アーカイブの展開を繰り返さず、必要な元ファイルを一度だけサービスの非公開領域に保持し、全長と順序を確認してから各複製を仲介プロセスに送る。同一トランザクションの衝突検査、公開、破棄を共用する。アプリの削除には無条件の RemoveDuplicateFiles を含む削除手順と、導入時に保存した所有物の照合が必要。削除時の任意パス指定は受け取らない。

### 圧縮媒体での部分選択と画面・UDP の境界値

2026-12-31。[MS-CAB 1.3、2011-03-04 版](https://download.microsoft.com/download/4/D/A/4DA14F27-B4EF-4170-A6E6-5B1EF85B1BAA/%5BMS-CAB%5D.pdf) の CFFILE と CFDATA の境界は一致するとは限らない。[展開先の選択](../src/cabselect.h) は全体の入力位置、選択済みの出力位置、複製元ごとの先頭からの位置を別に管理する。出力が受理されたときだけ各位置を進める。選択対象の上限は File 表に合わせて 16 件。複製元は展開順と異なる順序で要求でき、同じ元への複数回の要求は同じバイト数のときだけ共有する。全量を受け取るまで複製に使えない。

[GetUdpStatisticsEx](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudpstatisticsex) と [Ex2](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getudpstatisticsex2) の公開仕様には無効な family で 87 とある。Windows Server 2025 の 26100.34034 は 7 を渡すと両 API とも 50 を返して出力を変更しなかったため、16 ビット内の未対応の値はこの観測に合わせた。上位ビットを含む値の扱いは `udpaf` で比較する。ホストの統計値・アドレス・ポートは採録しない。

[SetDIBitsToDevice](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setdibitstodevice) では、ボトムアップ画像の供給帯の終端が要求範囲の先頭に一致すると 0 が返った。間に 1 行以上のすき間があれば供給行数が返る。どちらも画素は変化しない。`dibjoin` では 24 / 32 ビット、正負の高さ、3 種類の要求開始位置、境界の前後と一致、1 行と 2 行を区別した。

### Windows Installer の導入先変更

2026-12-31。Windows Installer 5.0 の [MsiSetTargetPath](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisettargetpatha)、[MsiGetTargetPath](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigettargetpathw)、[Directory 表](https://learn.microsoft.com/en-us/windows/win32/msi/directory-table) を参照。日本語版 Windows 11 26H2 向けに A / W を実装した。公開番号は [以前の照合](../tests/msiplanslots/observed.txt) の [11・12 項目目](../tests/msiplanslots/entries.inc) に基づき W が 147、A が 146。

- `CostFinalize` 後、`InstallValidate` 前に限り、区切りで終わる仮想ドライブ内の絶対パスを受け付ける。A は CP932 から変換してから区切りを処理する。比較は末尾区切りを含む正規化済みの名前で行い、同じ場所とその配下の行を一緒に変更する。
- 変更候補は全件を別領域で検査する。既存ファイルと衝突する場合、読み取り専用の場所、子を含めると長すぎる場合、認められないドライブの場合は旧設定を残す。検査は仲介プロセスの属性照会で行う。照会・書式展開・即時実行 DLL の変更は同じセッションの値を参照し、ソース側のパスと不変の MSI は書き換えない。
- 導入開始時に変更された行と Directory 表のキーを照合し、確定した導入先で既存の全ファイルの検証を行う。保留実行中、既に導入済みの機能の移動、他のドライブや共有、未解決のフォルダーは非対応。照会専用に開いたハンドルに導入権限を与えない。

### UDP 統計の family 引数

[追加の観測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52954798387/job/163952965239) で `GetUdpStatisticsEx` と `GetUdpStatisticsEx2` は 0x10002、0x10017 を受け入れ、0xffffffff を 50 で拒否した。両関数では呼び出し側の DWORD を ADDRESS_FAMILY の幅に変換してから選択する。比較環境から取得するのは成功・失敗と自作バッファへの書込範囲まで。どちらの統計を返すかは、セッション内で異なる値の通信量を作って検査する。

### 部品単位の導入要求と機能別容量

2026-12-31。Windows Installer 5.0 の [MsiSetComponentState](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetcomponentstatew)、[MsiGetComponentState](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetcomponentstatew)、[MsiGetFeatureCost](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturecosta)、[FileCost](https://learn.microsoft.com/en-us/windows/win32/msi/filecost-action)、[File Costing](https://learn.microsoft.com/en-us/windows/win32/msi/file-costing) を参照した。公開番号 53・54・134・135 は [自作の照合結果](../tests/msiplanslots/observed.txt) に従った。

`CostFinalize` 済みの新規導入で、ローカルへの配置と除外を部品単位で受け付ける。機能の選択、既存の導入状態、今回の部品の要求を分けた。機能を選び直した場合は関連する部品の要求を再計算し、導入レベルの再設定で全体を再計算する。費用計算時に条件が偽だった部品の有効化と、`InstallValidate` 以降の変更を拒否する。ソースからの実行は対象外。

機能のみ、子孫を含む、親を含む各集合から部品の和集合を求め、[仮想ドライブ](../src/drive.h) の割当単位で各ファイルを切り上げて 512 バイト単位に換算する。導入先変更を反映するため、問い合わせ時点のパスで仮想ファイルの属性を確認する。既存ファイルの置換、別ボリューム、予約容量、移動・複製、ショートカット等の追加費用には対応しない。ファイル以外の資源やロールバック用の一時領域を含む総容量としては使えない。容量照会の結果によって仲介側の割当上限は変わらない。

### 部品の除外と関連する削除処理

2026-12-31。Windows Installer 5.0 の [RemoveShortcuts](https://learn.microsoft.com/en-us/windows/win32/msi/removeshortcuts-action)、[RemoveFile 表](https://learn.microsoft.com/en-us/windows/win32/msi/removefile-table)、[RemoveFolders](https://learn.microsoft.com/en-us/windows/win32/msi/removefolders-action) に従い、関連する部品と資源を照らし合わせる。登録製品のない新規ボリュームに限り、個別に除外された未導入の部品がある場合にも、それと無関係な処理は進められる。除外した部品に紐付くファイルの削除指定やフォルダーの削除はエラー 50 で中止し、削除権限を与えない。

自作の即時 DLL が機能と部品に別々の要求を出す。再読込時に [機能](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiqueryfeaturestatew)、[機械単位の部品登録](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiquerycomponentstatew)、[キーパス](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetcomponentpathw) を別々に照会する。選択の矛盾を Windows が導入時にどう調整するかは、比較用のクリーンな環境での確認が残る。

### RDP の差分画像で比較する範囲

2026-12-31。[自作の転送形式](../src/updates.h) のコピー命令は直前の画像の同じ位置を参照する。デコーダーではコピー以外で更新した範囲の左右端を各行について保持し、画像全体の検証が終わってから送信側に渡す。全画面の再送、操作欄、遅延で中間の画像が省略された場合など、送信元と比較元の両方が一致しない限り全域を比較対象にする。比較範囲は RGB の画素単位で右端を含めず、従来の 8 画素ごとの比較単位に広げる。同値の再描画もあるため、その中で実際に異なる画素を調べる。[MS-RDPBCGR 63.0 TS_BITMAP_DATA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/84a3d4d2-5523-4e49-9a48-33952c559485) の送信矩形は右端と下端を含む。クライアントの変更は不要。

### 機能ごとの既定属性を変更する

2026-12-31。Windows Installer 5.0 の [MsiSetFeatureAttributesW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeatureattributesw)、[MsiGetFeatureInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeatureinfow) と [Feature 表](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table) を参照。変更範囲は `CostInitialize` の後から `CostFinalize` の前まで。表と公開 API のビット割り当てが異なるため、各セッションで受けた属性を表の値に変換し、照会と機能選択の両方に使う。UI だけの不在禁止属性を保存し、読み取り専用のデータベースや別のハンドルは変更しない。ローカル配置が明示された場合のみ対応する。ソース実行、広告、親に追従する選択は未対応。

容量調査用の `msidiskreq` は自作パッケージを通常モードと機械状態を無視するモードで順に開く。[MsiGetFeatureCostA](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturecosta) の呼出順と [InstallValidate](https://learn.microsoft.com/en-us/windows/win32/msi/installvalidate-action)、[CostingComplete](https://learn.microsoft.com/en-us/windows/win32/msi/costingcomplete) を参照し、検証の前後で 5 種の要求を照会する。比較環境ではインストールや登録を実行しない。`InstallValidate` 単独の呼び出しと、一連の導入処理内の検証は試験を分ける。

### 部品の処理予定と単独の容量検証

2026-12-31。[Windows Server 2025 x64 26100.34034](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52958339249/job/163964759087) と [Windows 11 ARM64 25H2 26200.10251](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52961287118/job/163974485785) で、未導入部品への除外要求後、`MsiGetComponentState` の処理予定は −1、`$Documents=2` の条件式は偽になった。要求を保持して削除対象の有無を検査しつつ、実行する処理がない状態を返す。`CostFinalize` 直後の `MsiGetFeatureCost` で ABSENT と LOCAL は 0x80000000、DEFAULT と UNKNOWN は 0、未定義の機能では 1606 と出力値 0 を観測した。ここでは 0x80000000 を容量に加算しない。

[InstallValidate](https://learn.microsoft.com/en-us/windows/win32/msi/installvalidate-action) を単独で呼び出すと、対応する通常の新規パッケージに限り、導入可能な各ファイルの配置先と重複を調べる。ファイルごとに切り上げたセクター数を部品に集計し、選択中の部品だけを合計して仮想ボリュームの残量と比較する。容量の予約やファイル作成は行わない。再検証は最新の空き容量を使う。[CostingComplete](https://learn.microsoft.com/en-us/windows/win32/msi/costingcomplete) と [OutOfDiskSpace](https://learn.microsoft.com/en-us/windows/win32/msi/outofdiskspace) は計算済みかと容量が足りるかを別々に示す。制限付きの単独呼び出しは引き続き 5。既存の宛先、追加資源を持つ表、複数ドライブ、ソース実行の確定費用は対象外。実際の導入には別途、既存の仲介側の検証が必要である。

### 容量列挙とエラー情報の比較

2026-12-31。Windows Installer 5.0 の [MsiVerifyDiskSpace](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiverifydiskspace)、[MsiEnumComponentCostsW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msienumcomponentcostsw)、[MsiGetLastErrorRecord](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetlasterrorrecord) を参照。自作パッケージだけを使い、検証中の値と確定後の値、最終容量と一時容量、バッファ不足、未知の部品、エラー記録の読出しと消去を比較する。公開名と番号は同一プロセス内で比較し、番号で関数を呼ばない。結果にはコード、個数、試験文字列との一致だけを含め、ドライブ名、パス、ハンドル、アドレス、エラー文字列は出力しない。

属性照会の比較は 1 回の費用計算に限定した。再計算と開き直しの動作は両 ISA の専用ボリュームで別途検査する。比較用の 4 試験は別々のファイルで実行し、数値や終了値が異なる場合には全 4 件の終了時点で失敗させる。ハッシュ不一致やタイムアウトは直ちに停止する。後片付けではファイル共有とロック競合のみ 25 ms 間隔、最大 40 回まで再試行し、失敗時には結果を出力してから終了する。

## RDP の復号と矩形作成を分けた比較

`tools/rdp-compare` は既存の `traffic` の x64・ARM64 を同時起動し、同じ操作列を撮り直す。`tests/traffic/rounds.sha256` で固定したフレームを既存の `build/web-test --updates-wide` で圧縮し、セッションを閉じてから同じプロセス内で再生する。比較範囲を保持しない復号と通常の復号で、基準を含む 33 枚の PPM のハッシュと各 RDP パケットの長さ・内容を照合。復号だけ、24 ビット RLE への変換だけ、両方を連続実行の 3 種類。各組で順番を交替し、最初の 6 組を除き 24 組を記録する。`traffic_us` はコミット、ホスト、組番号、処理、比較範囲、1 更新あたりの経過・プロセス CPU 時間（µs、32 更新の平均）。CPU の計時粒度と GC の影響がある。CI の合否は画素・出力・構造の一致で決め、速度には閾値を置かない。入出力と TLS を含む測定には従来の `tools/rdp-profile --traffic` を使う。

## 属性試験のファイル寿命

Windows 参照側の `msiattrset` は、試験用の親が空の専用ディレクトリを作る。`parent` 指定時は PE 自身がハンドルを閉じて結果を返し、終了後に親が残った自作 MSI のハッシュを照合し、その 1 ファイルと空ディレクトリを削除する。失敗は比較不合格。通常起動の PE は従来どおり自分で削除する。

## 部品別の容量と検証の時点

2026-12-31。Windows Installer 5.0 の [MsiEnumComponentCostsW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msienumcomponentcostsw) と [MsiVerifyDiskSpace](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiverifydiskspace) を上記の自作試験で補った。新規ファイルだけを置く既存の限定モデルで、`MsiVerifyDiskSpace` はその時点のゲスト容量に照らして計算する。結果の公開と選択の固定は `InstallValidate` で行う。再計算開始時に前回の公開を取り消す。機械状態を無視するセッションの `InstallValidate` は参照値 1626 で止め、ボリュームを照会しない。

`MsiEnumComponentCostsW/A` は検証後の名前付き部品について仮想 C ドライブだけを列挙する。通常ファイルの割当を 512 バイト単位で返す。新規書き込みで作業ファイルをゲスト上に作らない構成に限定。文字数に終端は含めず、短いバッファでも容量を返す。未計算・列挙終了・未知の部品での出力引数は参照機での番兵値を維持する。仕様の説明と異なる部分は対象の日本語版でも確認が要る。機械側のキャッシュを含む全体の集計（空・NULL 名）は 50。複数ドライブ、置換・削除・修復、媒体から実行する部品は未対応。容量不足時の検証エラー 1603 と未選択の既定状態での容量は手元の仮仕様。

## インストーラーの直前のエラー記録

2026-12-31。Windows Installer 5.0 の [MsiGetLastErrorRecord](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetlasterrorrecord) と [エラー番号とフィールド](https://learn.microsoft.com/en-us/windows/win32/msi/windows-installer-error-messages) を参照した。Win32 の最終エラーとは別にプロセスが保持する。対象 API 呼び出しの開始時に古い記録を消し、対応済みの失敗では番号と文字列をコピーする。取り出すときに 1 回だけ通常のレコードを割り当て、容量が足りないときは途中のフィールドを解放する。パッケージを借りる自作 DLL は一時的に独立の記録を使用し、戻るときに破棄する。スレッドやセッションのアクセス制限は維持する。

実装範囲は自作パッケージ内の機能・部品・フォルダー名、SELECT の列・テーブル名、FROM 欠落の一部。エラー 1607 と一緒に取得する番号は両参照環境の観測から照会時は 2711、設定時は 2709。未対応の SQL、引数異常、全種類のレコード生成、表示用のローカライズは未検証。更新対象の未対応な失敗では以前の記録を返さない。ハンドル枯渇、フィールド枯渇の上限はこの実装の値。

## 機能属性の変更時点を独立に比較

2026-12-31。Windows Installer 5.0 の [MsiSetFeatureAttributesW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeatureattributesw)、[MsiGetFeatureInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeatureinfow)、[MsiGetFeatureValidStatesW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturevalidstatesw) を確認。前者は `CostInitialize` の後、`CostFinalize` の前に限定すると記載されるが、先行する変更を受理した比較環境がある。

`tools/msicost-probe --phases` と `tests/installer-components` で、1 プロセスにつき 1 パッケージ、1 回の計算に固定。`test0` は変更なし、1 は初期化前に 17、2 は初期化後に 17、3 は FileCost 後に 17、4 は初期化後に 33、5 は 1 と 2 の両方。6 と 7 は通常の開き方でそれぞれ 0 と 2 を繰り返す。8 は存在しない機能、9 は 2 に続いて FileCost 後に 1 へ戻す。機能情報と状態は分けて照会する。試験ごとの番号、4 時点の設定結果（設定なしの欄は 0）・照会結果・属性、機能と部品それぞれの照会結果と符号付き状態 2 個（8 を加算）、有効な状態を照会する W/A の序数、各照会結果・ビット集合、未知の機能の照会結果・出力・エラー記録番号を収録。未解決の関数は序数の後に Win32 エラーを返して打ち切る。

## RDP の RGB 変換と短い画素列

2026-12-31。MS-RDPBCGR 63.0、[RLE_BITMAP_STREAM](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/b3b60873-16a8-4cbc-8aaa-5f0a93083280) の同色と非圧縮の画素列を使用。24 ビットの RLE は上から下に並ぶ RGB の最下行から走査し、送る色だけを BGR へ変換する。圧縮後が小さくならない場合は従来の非圧縮経路を使う。行の端、バッファ長、最大 12 KiB の出力制限を先に確認。16 ビットの丸めと 32 ビットの平面圧縮は引き続き独立に処理する。

私設形式の 32 更新のうち、リテラル 11,264 件中 10,872 件は 1 画素。短いリテラルと参照コピーは 4 画素、同色の充填は 32 画素まで直接書き込む。長い区間は従来のバッファ操作を維持。比較先と直接圧縮する方の両方が常に同じ間違いをする可能性に備え、`02b93278` で確認した 87 パケット 944,478 バイトの連結 SHA-256 とも照合する。この一致は固定した操作列と 24 ビット色に限る。

## Windows Runtime 文字列と COM 初期化

2026-12-31。対象は Windows 11 26H2 日本語 26300.10253 の両 64 ビット ABI。Microsoft の [HSTRING](https://learn.microsoft.com/en-us/windows/win32/winrt/hstring) と [HSTRING_HEADER](https://learn.microsoft.com/en-us/windows/win32/api/hstring/ns-hstring-hstring_header)、[RoInitialize](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-roinitialize)、[RoUninitialize](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rouninitialize) を参照。`combase.dll` と 2 個の WinRT API セットを自作モジュールに解決する。初期化の種類と成功回数を各 Windows スレッドの COM 状態に反映する。OS のアクティベーションサービスや未実装クラスの初期化は行わない。

[作成](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowscreatestring)は指定の UTF-16 単位数だけをコピーし、終端を補う。[参照](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowscreatestringreference)は終端を検査し、呼び出し元の 24 バイトにゲスト内のアドレス、長さ、検査用の値を記録する。内部表現は独自。参照先と長さを使うたびに再検査し、[複製](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowsduplicatestring)時に所有データへ移す。所有文字列の参照数はゲストに公開しない。読み取り専用の領域を返し、[事前確保](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowspreallocatestringbuffer)した領域だけを [確定](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowspromotestringbuffer)前に書き込めるようにする。空文字列はハンドル 0。長さ、[途中の NUL](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowsstringhasembeddednull)、[比較](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowscomparestringordinal)、[結合](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowsconcatstring)、[部分文字列](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowssubstringwithspecifiedlength)は終端まで走査する文字列 API と区別する。1 プロセスの既存ヒープ上限と 512 区画の制限を共有する。0 文字の事前確保と引数エラー時の出力値は比較を続ける。

## Windows Installer の選択可能な状態

2026-12-31。Microsoft Windows Installer 5.0 の [MsiGetFeatureValidStatesW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturevalidstatesw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeaturevalidstatesa)、[Feature 表](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[MsiSetFeatureAttributesW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msisetfeatureattributesw)、[MsiGetFeatureInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msigetfeatureinfow) を参照。完了した原価計算で検査済みの機能、構成要素、関連付けを用い、選択可能な状態をビット集合として返す。広告と削除の禁止を別に評価し、ローカル専用の要素が直接ある機能と直属の要素がない機能を区別する。ソース専用、親への追従、パッチ適用済み製品には未対応。機能名不明は出力に触れず 1606、直後のレコードは 2711。スクリプト内の実行制限は維持する。

10 条件で設定後もパッケージ情報の属性が変わらなかったため、セッション中の既定値と読み出す表を分けた。情報取得そのものが選択に影響するかは `msivalid` で比較する。ケース 0 は最終選択を読むまで機能情報を照会しない。1〜4 は最初の照会を各工程に 1 回入れ、5 は選択可能な状態を各工程で照会する。6〜7 は初期化後に属性を設定し、8〜9 は初期化前に設定する。9999 は呼び出し省略、900 は初期出力値。比較機ではプロセスごとに専用ディレクトリを用意し、PE と MSI のハッシュを照合する。インストールとサービス操作は実行しない。

## WinRT の文字列置換と両端の処理

2026-12-31。Microsoft の [WindowsTrimStringStart](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowstrimstringstart)、[WindowsTrimStringEnd](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowstrimstringend)、[WindowsReplaceString](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowsreplacestring)（Windows 8 以降）、[API セットの履歴](https://learn.microsoft.com/en-us/uwp/win32-and-com/win32-apis)で 10.0.14393 の `api-ms-win-core-winrt-string-l1-1-0.dll` を確認。WinRT の関数はこの名前のインポートも自作の combase に解決する。

両端から削る文字の集合は 8 KiB のビット配列。文字列置換は `FindStringOrdinal` と検索の前処理を共用し、左端で一致した範囲を消費してから次を探す。必要な長さを先に計算し、出力のたびに予約長を再検査する。別プロセスと共有された参照元が変化し得るため、長さの不一致では出力を破棄する。どちらの操作も同期呼び出し中に既存の NLS 作業域を再利用する。検索が必要なパターンが UTF-16 で 65,536 単位を超える場合は E_OUTOFMEMORY とする独自上限がある。

## Windows.Storage.Streams.Buffer

2026-12-31。照合先は Windows 11 日本語 26H2。公開仕様は [Buffer](https://learn.microsoft.com/en-us/uwp/api/windows.storage.streams.buffer?view=winrt-26100)、[IBuffer](https://learn.microsoft.com/en-us/uwp/api/windows.storage.streams.ibuffer?view=winrt-26100)（API ビュー 26100、UniversalApiContract v1）、[IBufferByteAccess](https://learn.microsoft.com/en-us/windows/win32/api/robuffer/nf-robuffer-ibufferbyteaccess-buffer)、[RoGetActivationFactory](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-rogetactivationfactory)、[RoActivateInstance](https://learn.microsoft.com/en-us/windows/win32/api/roapi/nf-roapi-roactivateinstance)、[IActivationFactory](https://learn.microsoft.com/en-us/windows/win32/api/activation/nn-activation-iactivationfactory)、[IInspectable](https://learn.microsoft.com/en-us/windows/win32/api/inspectable/nn-inspectable-iinspectable)。公開 ABI の識別子は Microsoft win32metadata `5a6e088a7e520ebb6688e2fb98dddd1e293c52fc` の [Streams](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/windows.storage.streams.idl)、[バイトアクセス](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/robuffer.h)、[検査用インターフェイス](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/inspectable.idl)、[生成用インターフェイス](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/activation.idl) を参照。

初期化済みのゲストから受けたクラス名を長さ込みで比較する。自作ファクトリが対応する容量指定の生成だけを実行し、未知のクラスは REGDB_E_CLASSNOTREG。外部登録、ホストの COM サーバー、レジストリによる DLL ロードは行わない。インターフェイスごとに読み取り専用のメソッド表を使い、オブジェクトの参照数と IUnknown のアドレスは共有する。Buffer とそのファクトリだけをこの経路でスレッド間利用可能にした。既存のシェル系オブジェクトの呼び出し元判定は維持する。

[GetIids](https://learn.microsoft.com/en-us/windows/win32/api/inspectable/nf-inspectable-iinspectable-getiids) は呼び出し元が解放できるタスクメモリ、[GetRuntimeClassName](https://learn.microsoft.com/en-us/windows/win32/api/inspectable/nf-inspectable-iinspectable-getruntimeclassname) は独立した HSTRING、[GetTrustLevel](https://learn.microsoft.com/en-us/windows/win32/api/inspectable/nf-inspectable-iinspectable-gettrustlevel) は BaseTrust を返す。生データはワーカー内の専用種別のヒープ。バイト列のアドレス、論理長、容量を区別する。返すのはゲストアドレスだけで、最後の Release で両インターフェイスとバイト領域を破棄する。IInspectable の列挙範囲とコンストラクターのエラーは比較結果に応じて確認を続ける。

## COM のメソッド表と仮想ページ

2026-12-31。Windows.Foundation.IPropertyValue など 32 メソッドを超える公開 ABI を扱うため、メソッドの論理番号と公開済みの入り口を別に管理する。従来の COM と WinRT で、読み取り専用の表と読み取り・実行用の命令列の 2 ページずつを必要時に有効化する。ホスト上での命令の直接実行は行わない。呼び出し可能な位置は内部の表に登録されたものだけ。空きスロット、アラインメント、オブジェクトの種類を検査し、既存の Guard 用領域の手前に収める。VirtualQuery とメモリ参照で同じ境界を使用する。

## 情報取得の順序と初期選択

2026-12-31。前節の機能照会を追加測定で修正した。`CostInitialize` より前に `MsiGetFeatureInfo` に成功した場合をパッケージ単位・機能単位で保持する。初期化時にこの状態を当該原価計算に引き継ぎ、設定された属性は初期値に戻す。先に調べた機能の照会では作成時の情報を返し、通常の順序では変更後の既定値を返す。初期選択から除く場合は親の依存関係を確認し、他の選択された機能も参照する構成要素は保持する。機能の有効状態は初期化前に [1609](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--1300-1699-)、初期化後は FileCost 前から参照可能。単一機能での測定を根拠にしたモデルで、複数機能への一般化や情報を再取得する順序は追加比較が必要。

## HSTRING の境界

2026-12-31。開始位置の範囲を先に調べ、その後で指定長の加算超過を [534](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--500-999-) を含む HRESULT で返す。[指定長の切り出し](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowssubstringwithspecifiedlength)の文書上の E_INVALIDARG とは差がある。[事前確保](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowspreallocatestringbuffer)は長さ 0 でも有効な書き込み領域と破棄可能なハンドルが観測された。通常の空文字列と区別する。確定後の値、空ハンドルの[破棄](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowsdeletestringbuffer)、終端が不正な場合は `winempty` で追加比較する。

## WinRT で型を保った値を渡す

2026-12-31。対象は Windows 11 26H2 日本語 26300.10253。Microsoft の [PropertyValue](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.propertyvalue?view=winrt-26100)、[IPropertyValue](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue?view=winrt-26100)、[PropertyType](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.propertytype?view=winrt-26100) は WinRT 26100 版を確認した。識別子と引数の順序は [Windows.Foundation の公開 IDL、5a6e088a](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/windows.foundation.idl#L581) による。列挙値とメソッドの順序が異なる GUID・日時・期間は対応表で扱う。値型の取得には Inspectable の単独の項目がない。

呼出規約は MSVC 17.0 の [x64](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170) と [Windows ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170) を参照。暗黙の this を含む。x64 の第 2 引数の浮動小数点は XMM1、16 バイトの構造体は間接渡し。ARM64 は整数と浮動小数点を別に数え、Rect は v0 から v3 の下位 32 ビット、GUID は x1 と x2 から受ける。静的な型の幅で読み書きし、浮動小数点のビットを保つ。

同じクラスの複数のインターフェイスで参照数を共有する。値を保持する間に参照元の HSTRING_HEADER が消えるため、参照形式の文字列は作成時に内容を複製し、所有形式は参照を増やす。取得時は呼び出し側が個別に解放できるようにする。外部 COM サーバーの起動は行わない。今回の段階では未照合の数値間変換、配列の生成は E_NOTIMPL。IReference の派生型は未実装。

## 配列の所有権と入れ子の解放

2026-12-31。WinRT 26100 版の [CreateUInt8Array](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.propertyvalue.createuint8array?view=winrt-26100)、[GetStringArray](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.getstringarray?view=winrt-26100)、[GetInspectableArray](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.getinspectablearray?view=winrt-26100)、[公開 IDL の 604～667 行](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/windows.foundation.idl#L604) を照合した。対象は x64 と ARM64 の 64 ビット ABI。両方とも配列長は 32 ビット、要素を指すアドレスは 64 ビットで、総バイト数は 64 ビットの積で上限を確認する。

19 種類の値を作成時に複製する。内部配列にもプロセスのヒープ上限を適用し、バイト列を CPU から直接読み書きできないようにした。取得するたびに `CoTaskMemFree` 用の別の領域を渡す。文字列と同じワーカーの WinRT オブジェクトには要素ごとの参照を持たせる。作成時は全要素を保持できた時点で初めて配列の ID を払い出すため、格納できるのは既存のオブジェクトに限られる。変更できない配列同士で循環参照を作らず、最後に解放する ID が連続する場合も固定長のキューで処理する。要素の途中で容量を超えた場合は取得済みの参照を引き戻す。型をまたぐ配列変換、任意のゲスト製 COM サーバーの呼び出しは未対応。

## HSTRING の文書と観測値の相違

[WindowsCreateStringReference、2026-03-27](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowscreatestringreference) は終端の欠落に E_INVALIDARG、[WindowsDeleteStringBuffer、2024-02-22](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowsdeletestringbuffer) は NULL に E_POINTER を記載。自作 PE で確認した Windows Server 2025 x64 の振る舞いに合わせ、指定長の直後に文字が続く場合は `0x80000017`、空のバッファを解放する場合は解放対象がないため 0 とした。書き込み可能なバッファの終端を失った [WindowsPromoteStringBuffer](https://learn.microsoft.com/en-us/windows/win32/api/winstring/nf-winstring-windowspromotestringbuffer) は従来どおり E_INVALIDARG。対象ビルドの仕様として確定するには日本語 Windows 11 での同一 PE の観測が残る。

## WinRT で要素の型を指定した問い合わせ

2026-12-31。Windows 11 26H2 日本語を目標に、Microsoft の [WinRT 型システム](https://learn.microsoft.com/en-us/uwp/winrt-cref/winrt-type-system) と WinRT 26100 版の [IReference](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ireference-1?view=winrt-26100)、[IReferenceArray](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ireferencearray-1?view=winrt-26100) を確認した。型を指定する前の識別子は Microsoft 公開メタデータ投影 7f2c6a82 の [単独値](https://github.com/microsoft/windows-rs/blob/7f2c6a82fd8ea57a6860b35c3b1642442424e451/crates/libs/reference/src/bindings.rs#L1057) と [配列](https://github.com/microsoft/windows-rs/blob/7f2c6a82fd8ea57a6860b35c3b1642442424e451/crates/libs/windows/src/Windows/Foundation/mod.rs#L1228) で照合した。

単独値 18 種類と配列 19 種類の IID は名前空間と型の署名から公開規約に従って計算する。署名の文字列では構造体の完全名とフィールド順、ABI 上の GUID では先頭 3 要素のバイト順を区別する。定数表をビルド前に作っておくため、ゲストから問い合わせを受けた時に文字列を組み立てたり UUID を生成したりしない。型が一致した場合に限り専用のメソッド表への参照を割り当てる。元の IUnknown と参照数を共有し、型を指定した取得にも前節の複製と寿命の処理を使う。整数と同じ幅の符号なし整数は別の型として扱う。

検査時は `tools/rdp-node verify` の後に `env -i PATH=/usr/bin:/bin build/rdp-node/node --no-global-search-paths --no-addons tools/winrt-iids.cjs | cmp src/winids.inc -` で表を再生成して照合する。一般の WinRT 型を稼働中に解決する機能は含まない。

## WinRT バッファ、共有と弱い参照

2026-12-31。対象は日本語 Windows 11 26H2。Microsoft の WinRT 26100 版 [MemoryBuffer](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.memorybuffer?view=winrt-26100)、[IMemoryBufferReference](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.imemorybufferreference?view=winrt-26100)、[CreateCopyFromMemoryBuffer](https://learn.microsoft.com/en-us/uwp/api/windows.storage.streams.buffer.createcopyfrommemorybuffer?view=winrt-26100)、[CreateMemoryBufferOverIBuffer](https://learn.microsoft.com/en-us/uwp/api/windows.storage.streams.buffer.creatememorybufferoveribuffer?view=winrt-26100) と [GetBuffer](https://learn.microsoft.com/en-us/windows/desktop/WinRT/imemorybufferbyteaccess-getbuffer) を参照。公開メタデータ 5a6e088a の [ストリーム](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/windows.storage.streams.idl#L267)、[メモリ参照](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/windows.foundation.idl#L556)、[バイトアクセス](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/MemoryBuffer.h#L6) で順序と IID を確認。既存バッファを共有するときは同じワーカーの割り当てに対する保持数を増やす。独立したコピーには別の割り当てを使う。COM の参照と共有バイト列の寿命を区別し、残る保持者がなくなるまでバイト列を解放しない。閉じた参照からバイト列を読み直す処理は行わない。

2024-02-22 版の [IWeakReference](https://learn.microsoft.com/en-us/windows/win32/api/weakreference/nn-weakreference-iweakreference)、[IWeakReferenceSource](https://learn.microsoft.com/en-us/windows/win32/api/weakreference/nn-weakreference-iweakreferencesource) と [公開 IDL 5a6e088a](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/WeakReference.idl) を参照した。弱い参照と対象を別々の COM オブジェクトとして管理し、いずれも相手の参照数を増やさない。解放した側の番号を再使用する前に相手の記録を消す。生存中の解決には通常の型問い合わせと同じ判定と参照数の増加を使う。バッファが公開する一覧には弱い参照の取得元を含める。バイトアクセスは個別の問い合わせで取得する。

## WinRT の数値変換

[GetInt32](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.getint32?view=winrt-26100)、[GetUInt64](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.getuint64?view=winrt-26100)、[IsNumericScalar](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.isnumericscalar?view=winrt-26100) を確認した。Windows Server 2025 の実測で数値間の変換ができる場合でも、組み込みの型付き参照は IsNumericScalar の出力が偽で、後続バイトは保たれた。変換できるかどうかをこの値で判定せず、元と先の型で決める。符号と幅を変えるときは符号なしの絶対値で先に範囲を確認し、浮動小数点では既存の命令実装で用いる演算を利用する。要素ごとの検査に失敗した配列を部分的に返さない。

[同一 x64 PE の比較結果](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52979973979/job/164036462699) では、小数部のある値から整数への取得と、下位ビットが失われる整数から浮動小数点への取得で `0x8002000A`。丸めて結果を返すと不一致になる。変換中の例外フラグを使って精度の低下を検出し、ゲストの演算状態は呼び出し前に戻す。型不一致とオーバーフローでは出力先の型の幅だけゼロを書いた。`IReference` と `IReferenceArray` は Int32 のクラス名を照合済み。他の型名は同じ形式で組み立て、順次試験する。

## MemoryBuffer を閉じる際の通知

2026-12-31。WinRT 26100 版の [IMemoryBufferReference.Closed](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.imemorybufferreference.closed?view=winrt-26100)、[MemoryBuffer.Close](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.memorybuffer.close?view=winrt-26100)、[TypedEventHandler](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.typedeventhandler-2?view=winrt-26100)、[登録識別子](https://learn.microsoft.com/en-us/uwp/cpp-ref-for-winrt/event-token) と [Microsoft 公開ヘッダーの型識別子](https://github.com/microsoft/win32metadata/blob/5a6e088a7e520ebb6688e2fb98dddd1e293c52fc/generation/WinSDK/RecompiledIdlHeaders/winrt/windows.foundation.h#L762) を参照した。

Microsoft の文書では親を閉じてから参照を閉じるまでに通知されるが、[Windows Server 2025 x64 の実測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52986888323/job/164059499418) は異なる。親を閉じても通知がなく、個々の参照の Close と、開いたままの参照の最終解放で通知された。実測に合わせ、各参照の容量とデータを解放してからゲストの Invoke を呼ぶ。登録中はゲストの AddRef と Release で受信側を保持する。自身の登録を通知中に解除した場合はその呼び出しの終了まで解放を延期する。送信元も呼び出しが終わるまで保持する。登録番号は作業プロセス内で再利用せず、メモリ位置を含めない。既存のインタープリターを経由し、ホストから PE 内を直接実行しない。

受信側を保持する枠は作業プロセス単位で 256。スレッド間のマーシャリングは未実装。ひとつの参照に対して別スレッドから登録する場合や、別スレッドで登録された通知の解除や Close が必要な場合は `RPC_E_WRONG_THREAD`、戻り値を報告できない最終解放なら診断停止。日本語版での通知時点と再入時の順序は比較待ち。

## スレッドの説明と複製ハンドル

2026-12-31。Windows 11 26H2 日本語を目標に [GetThreadDescription、2022-11-01](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreaddescription)、[SetThreadDescription、2024-02-22](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreaddescription)、[スレッドのアクセス権、2025-07-14](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-security-and-access-rights)、[LocalFree、2021-10-13](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localfree) を確認。

読み取りは THREAD_QUERY_LIMITED_INFORMATION、書き込みは THREAD_SET_LIMITED_INFORMATION を必要とする。疑似ハンドル、作成時のハンドルと同じプロセス内の複製が指すスレッドに UTF-16 の説明を保存する。文字列は既存のヒープ上限に含め、ゲストが直接読めない領域を使う。新しい内容を複製してから古い領域を捨てる。取得ごとに LocalFree できる独立したコピーを渡す。終了したスレッドの状態はスロットを保持する既存のスケジューラに従う。他のワーカーからの名前変更には未対応。

[UNICODE_STRING](https://learn.microsoft.com/en-us/windows/win32/api/ntdef/ns-ntdef-_unicode_string) の 16 ビットのバイト数に終端も収められるよう、実装上の上限を 32,766 UTF-16 コード単位とした。厳密な上限、終了後の変更、失敗時の出力と HRESULT の値は対象 Windows で比較が必要。

## Windows 参照試験での一時ファイル削除

2026-12-31。Windows Server 2025 英語版 26100.34034 の比較中、記録用 PE の削除で共有違反が発生した。Microsoft の [.NET 10 File.Delete](https://learn.microsoft.com/en-us/dotnet/api/system.io.file.delete?view=net-10.0)、[システムエラー 32](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-) と [HRESULT_FROM_WIN32](https://learn.microsoft.com/en-us/windows/win32/api/winerror/nf-winerror-hresult_from_win32) を参照。プロセス終了待ちとストリームの解放後、削除で共有違反を受けた場合だけ最大 8 回、合計 1.8 秒待って再試行する。検査中の送受信遮断と PE の SHA-256 照合は維持する。違反が継続する場合、権限不足、他の入出力エラーでは失敗する。

## 同じプロセス内でスレッドを開く

2026-12-31。Windows 11 26H2 日本語が対象。Microsoft の [OpenThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-openthread)、[GetThreadId](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadid) はいずれも 2024-02-22 版。[アクセス権](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-security-and-access-rights) で確認した情報取得・変更の権限の包含関係を複製処理と共有する。対象は現在の作業プロセスが割り当てたスレッド ID に限る。終了後は同じオブジェクトを指すハンドルが残る間だけ名前を保持し、最後のハンドルを閉じると領域を解放する。別プロセスへの継承、一般権限のマッピングは未実装で拒否する。

スレッド名の API は [HRESULT_FROM_NT](https://learn.microsoft.com/en-us/windows/win32/api/winerror/nf-winerror-hresult_from_nt) と [MS-ERREF の NTSTATUS](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55) を参照した。Windows Server 2025 x64 で得た値は成功時も `0x10000000` が立つ。アクセス権の不足、無効なハンドル、プロセスの疑似ハンドルを渡したときの型の相違を別々に返す。スレッドの最終エラーは上書きしない。

## スレッドのスタック不足からの復帰

2026-12-31。Microsoft の [SetThreadStackGuarantee 2024-02-06](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadstackguarantee)、[Thread Stack Size 2025-07-14](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-stack-size)、[GetCurrentThreadStackLimits 2024-02-22](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadstacklimits)、[MSVC 17 の _resetstkoflw](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/resetstkoflw?view=msvc-170)、[例外のタイミングに関する Microsoft の解説 2021-12-17](https://devblogs.microsoft.com/oldnewthing/20211217-00/?p=106040) を確認した。

要求がゼロなら現在値を返し、減量要求は現在値を維持する。予約範囲と例外処理用の保証量を別に持つ。初期実装では保証量をゲストの 4 KiB 単位に切り上げ、最小 2 ページとした。各スレッドに既に割り当てた領域内で、通常スタックと保証領域の間にガードを設ける。所有者の CPU がこのページを読み書きする場合に限り、例外を配送する前に下限を広げる。これにより配送用のレコードを同じスタックに置ける。仮想メモリ照会と TEB に同じ下限を反映する。

ガードを戻すには例外処理を抜け、スタックポインターが通常領域まで戻っている必要がある。例外中の保証量の拡大、切り替えたファイバーの別スタックは未対応。試験中のオーバーフローは隔離した自作 PE でのみ発生させる。Windows 比較用 PE は予約量の問い合わせと変更のみ行う。

## WinRT の数値の上限とゲスト ISA

WinRT 26100 の [GetDouble](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.getdouble?view=winrt-26100) と [GetUInt64](https://learn.microsoft.com/en-us/uwp/api/windows.foundation.ipropertyvalue.getuint64?view=winrt-26100) の境界動作は自作の同一 PE ごとに比較する。英語版 Windows 11 ARM64 と Server 2025 x64 では 64 ビット整数の上限近くで結果が分かれた。ARM64 ゲストでは整数と浮動小数点数の変換時に丸めや範囲外を検知したら、飽和を含む逆変換で元の値に戻るかを調べる。ゲストの浮動小数点状態を復元し、Linux ホストの型変換には依存しない。参照環境は OS 版も異なるので、違いの原因が ISA だけかは未確定。

## 解釈実行中のスレッド別 CPU 時間

2026-12-31。Win32 [GetThreadTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadtimes) と [GetProcessTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesstimes) は 2022-11-01 版、[FILETIME](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-filetime) は 2024-02-22 版。引数はゲストのポインター 4 本で、作成・終了は UTC、カーネル時間とユーザー時間は経過量をそれぞれ 100 ns 単位で返す。実行中の終了欄は比較しない。

PE ごとに Linux の実行プロセスは 1 個。スレッド切り替えと取得時に仲介側の既存の自己プロセス計測値を読み、前回からの増分だけを実行中の仮想スレッドに足す。時刻の差を CPU 使用量にしない。解釈器とスケジューラーの処理時間を含み、Linux の計測の粒度にも依存する。取得中に値が一時的に下がったら前の最大値から増えるまで加算しない。別の PE や Linux のスレッド ID は照会できない。

通常の PE が API を解決した時点から記録する。未使用なら切り替えごとの追加 IPC は発生しない。遅く動的解決したため過去の切り替えや作成時刻を取得できない場合は ERROR_NOT_SUPPORTED。制限付きのワーカーには新たな計測経路を許可しない。ハンドルの照会権限、複製、終了後の寿命は GetThreadId と共有する。

## コンソールの文字、色、カーソルとスクロール

2026-12-31。Microsoft Learn の Windows Console [矩形の書き込み](https://learn.microsoft.com/en-us/windows/console/writeconsoleoutput)・[読み出し](https://learn.microsoft.com/en-us/windows/console/readconsoleoutput)、[文字の書き込み](https://learn.microsoft.com/en-us/windows/console/writeconsoleoutputcharacter)・[属性の書き込み](https://learn.microsoft.com/en-us/windows/console/writeconsoleoutputattribute)、[文字の充填](https://learn.microsoft.com/en-us/windows/console/fillconsoleoutputcharacter)・[属性の充填](https://learn.microsoft.com/en-us/windows/console/fillconsoleoutputattribute)、[カーソルの設定](https://learn.microsoft.com/en-us/windows/console/setconsolecursorinfo)・[取得](https://learn.microsoft.com/en-us/windows/console/getconsolecursorinfo) は 2021-02-12 版。[スクロール](https://learn.microsoft.com/en-us/windows/console/scrollconsolescreenbuffer) は 2026-12-31 閲覧の公開版。試験用に作成した非アクティブな画面を使い、ホスト端末への出力は行わない。

座標はゲストの符号付き 16 ビット、矩形の右端と下端も範囲に含む。画面と配列の両方で切り取り、返す範囲だけ更新する。配列の行幅は指定値を保つ。スクロールは移動元と先が重なるので、操作前の 80 列×25 行を既存の一時領域に退避してから、移動先と空いた部分を書き込む。行の物理位置が循環しても、座標は左上を原点とする。

文字だけ、色だけの変更ではカーソルを進めない。全角文字の片方に上書きした場合は古いペアを解消し、隣の色を保つ。単独のサロゲート、全角文字での一括充填、行末の残り 1 セルへの全角書き込み、連続した属性の指定で先行・後続フラグを直接立てる要求は未対応。エラー 50 で書き込み前に停止する。ANSI 版の矩形操作とアクティブ画面の切り替えは未実装。

## コンソールのコードページとタイトル

2026-12-31。Microsoft Learn の Windows Console [文字コード](https://learn.microsoft.com/en-us/windows/console/console-code-pages)、[入力](https://learn.microsoft.com/en-us/windows/console/setconsolecp)・[出力](https://learn.microsoft.com/en-us/windows/console/setconsoleoutputcp)の設定、[プロセス一覧](https://learn.microsoft.com/en-us/windows/console/getconsoleprocesslist)、[タイトル取得](https://learn.microsoft.com/en-us/windows/console/getconsoletitle) は 2021-02-12 版。[WriteConsole](https://learn.microsoft.com/en-us/windows/console/writeconsole) は 2021-12-30 版、[タイトル設定](https://learn.microsoft.com/en-us/windows/console/setconsoletitle) は 2021-08-03 版、[起動時タイトル](https://learn.microsoft.com/en-us/windows/console/getconsoleoriginaltitle) は 2022-07-25 版。

セッション内の独立プロセスごとに仮想コンソールを持つ。入力と出力のコードページを別々に保持し、932 と 65001 に限定する。A 版の画面出力、文字の読み出し、タイトルは出力側を使う。全角の後続セルは二度出力せず、領域末尾で符号化した途中のバイトを返さない。パイプの ReadFile はバイト列のまま。コンソールのキー入力キューは未対応。

起動時のタイトルをコピーし、後の変更から独立させた。変換できない設定は従来の値を残す。Linux 側の端末にタイトル変更は送らない。参加者一覧は単独の仮想コンソールに属する自プロセスの ID を返す。親子共有の一覧はエラー 50。Windows の参照試験では既存のコンソールのコードページとタイトルを変更しない。

## GUI のキャレット

2026-12-31。Microsoft Learn の Win32 USER32 [作成](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createcaret) は 2024-05-07 版、[表示](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showcaret)・[非表示](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-hidecaret)・[破棄](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroycaret)・[位置取得](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getcaretpos)・[点滅間隔](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getcaretblinktime) は 2024-02-22 版。[移動](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcaretpos)・[GUI スレッドの照会](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getguithreadinfo) は 2021-10-13 版。[描画](https://learn.microsoft.com/en-us/windows/win32/menurc/about-carets) は 2020-08-19 版。

GUI キューごとの位置、形と非表示の深さを保持する。ウィンドウの作成元と操作するスレッドを確認し、更新時はブローカーがパイプに対応する所有者と矩形を再検査する。公開済みのクライアント画素だけを合成時に反転し、旧位置と新位置に関係する行を再描画する。重なった前面のウィンドウや装飾への描き込みを避け、GetPixel で読む元の色は保つ。所有者を一時停止中はダイアログと表示を分ける。

試験デスクトップの設定は常時表示（点滅間隔 INFINITE）。アイドル中のタイマーは不要。単色と灰色、通常の最上位ウィンドウが対象。ビットマップ指定、固定タイル表示、子ウィンドウはエラー 50。点滅設定の変更、他のマッピングモードは未実装。

## 子ウィンドウのキャレットとコンソールの読み出し境界

2026-12-31。Microsoft Learn の [子と親の関係](https://learn.microsoft.com/en-us/windows/win32/winmsg/window-features) は当日閲覧版。[MoveWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-movewindow) は 2021-10-13 版、[ShowWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow) は 2023-06-06 版、[DestroyWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-destroywindow) は 2024-06-11 版、[GUITHREADINFO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-guithreadinfo) は 2021-04-02 版。

キャレットの対象に子孫を追加した。GetGUIThreadInfo が返す子の HWND と子領域の座標を保存し、描画時は各親の境界で切り取って最上位のクライアント座標に変換する。親の移動と表示変更でも計算し直す。ブローカーは子のハンドルが送信元の割り当て範囲に属すること、描画矩形が元の幅と高さを超えないことを確認する。表示順が重なる兄弟の個別マスク、標準 EDIT の自動生成、ビットマップ指定は未対応。

[文字の読み出し](https://learn.microsoft.com/en-us/windows/console/readconsoleoutputcharacter)、[矩形の読み出し](https://learn.microsoft.com/en-us/windows/console/readconsoleoutput)、[矩形の書き込み](https://learn.microsoft.com/en-us/windows/console/writeconsoleoutput) は 2021-02-12 版。[低レベル出力](https://learn.microsoft.com/en-us/windows/console/low-level-console-output-functions) は 2020-10-29 版。全角文字は属性上の 2 セルを保持し、文字列の読み出しでは後続セルを重複させない。UTF-8 への変換結果が指定の長さに収まらない場合、補助参照で返った長さは 0 で出力領域はゼロだった。画面の右端・下端を完全に外れた書き込みで矩形が元のまま残る観測は、空の矩形を返すという文書と異なる。Server 2025 での観測を暫定採用し、日本語対象版で再確認する。

### キーボード配列と文字変換

日本語入力の仮想デスクトップに言語 ID 0411、KLID 00000411、ゲスト用の HKL を 1 件置いた。ホストの設定は参照しない。標準は Microsoft の [Japanese](https://learn.microsoft.com/en-us/globalization/keyboards/kbdjpn)（2024-10-24）と [対話図](https://learn.microsoft.com/en-us/globalization/keyboards/kbdjpn.html)（2026-12-31 閲覧）の 101/102 キー配置。例えば Shift+2 で @ を得る。IME の未確定文字列は別管理。現在のプロセスの生存スレッドを照合する。[GetKeyboardLayout](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeyboardlayout)、[List](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeyboardlayoutlist)、[Name](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeyboardlayoutnamew)、[GetKeyboardType](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeyboardtype) は 2024-02-22 版。

[MapVirtualKeyExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeyexw)（2024-02-21）、[VkKeyScanW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-vkkeyscanw)（2024-11-20）と [Ex](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-vkkeyscanexw)（2023-02-09）、[ToUnicode](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-tounicode) と [Ex](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-tounicodeex)（2023-02-02）、[ToAscii](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-toascii)（2023-05-19）と [Ex](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-toasciiex)（2024-02-22）を参照。文字と仮想キーの対応をキューでの WM_CHAR 生成にも使う。呼び出し元の 256 バイトの状態表とキューのキー状態を区別し、Shift、Caps Lock、Ctrl を評価する。未実装のレイアウト切替、デッドキー、AltGr、複数単位の出力は合格範囲外。

### 日本語 106 キーの英数字入力と全角文字の境界

2026-12-31。`--keyboard 106` で同じ入力言語のまま数字・記号の物理配置を切り替える。指定なし、または `--keyboard 101` は既存の配置。全プロセスに起動時の値を渡す。106 では Shift+2 は二重引用符、Shift+0 は文字なし。円記号と「ろ」のキーには別のスキャンコードを持たせ、どちらも修飾なしでは U+005C、文字からの検索は前者を優先した。仮想キーボード種別 7、OEM 固有のサブタイプ 0 を使用。対象版で再確認する。RDP の入力側は接続元の配列で記号を文字に変換済みで、接続時にプロセスの配列を変更しない。かな直接入力、変換・無変換の全操作、各機種固有のキーは未検証。

参照したのは W3C [UI Events KeyboardEvent code Values 2.1.7](https://www.w3.org/TR/2025/REC-uievents-code-20250422/)（2025-04-22）、Microsoft [DirectInput and Japanese Keyboards](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416757(v=vs.85))（2011-09-10）、[日本語 IME](https://support.microsoft.com/ja-jp/windows/hardware/input-devices/microsoft-japanese-ime)（Windows 11、2026-12-31 閲覧）、[GetKeyboardType](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeyboardtype)（2024-02-22）。スキャン位置と出力文字は自作の RDP 側と突き合わせる。独立した Windows 実測を別に保存する。

ReadConsoleOutputCharacterA/W は、指定したセル範囲で切れた全角文字の片側を空白 1 文字、両側を含む場合は元の 1 文字とする。コードページ変換はその後に行う。属性、元の画面のセルは変更しない。これは Server 2025 の短い範囲での観測に基づく。

### 標準 EDIT の入力位置

[キャレット](https://learn.microsoft.com/en-us/windows/win32/menurc/about-carets)（2020-08-19）、[GUITHREADINFO](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-guithreadinfo)（2021-04-02）、[GetCaretPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getcaretpos)（2024-02-22）、[EM_POSFROMCHAR](https://learn.microsoft.com/en-us/windows/win32/controls/em-posfromchar)（2022-11-19）、[EM_SETSEL](https://learn.microsoft.com/en-us/windows/win32/controls/em-setsel) と [EM_SCROLLCARET](https://learn.microsoft.com/en-us/windows/win32/controls/em-scrollcaret)（2020-12-11）を参照。

単一行・複数行の編集欄はフォーカス獲得時にキューのキャレットを取得し、親への通知前に位置を更新する。位置の計算は文字位置照会と共通で、行送り、字幅、タブ、余白、スクロール、変換中の文字幅を使う。編集欄の色付きの線は子の DC で描き、仲介側には論理領域と空の描画領域を送って二重描画を避ける。HideCaret の重複、明示的な破棄、再フォーカスを区別。自動取得は IB16 指定のヘッドレスと可動ウィンドウが対象。固定タイルは従来の欄内描画のみ。逆向きの EM_SETSEL は引数の終端と昇順範囲の終端が異なる。既存の editkeys で右移動の結果が変わるため、昇順範囲の終端を使う挙動を維持し、新しい直接照会の結果と別に比較する。

### IME へアプリから読みと表示文字列を渡す

Microsoft の [ImmSetCompositionStringW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionstringw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionstringa)（2023-02-09）、[ImmGetCompositionStringW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionstringw)（2024-11-20）、[ImmNotifyIME](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immnotifyime)（2022-08-09）、[Composition String](https://learn.microsoft.com/en-us/windows/win32/intl/composition-string)、[WM_IME_COMPOSITION](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-composition)（2021-01-07）、[WM_IME_CHAR](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-char)（2022-08-04）を参照。

開いている自作の日本語 IME に SCS_SETSTR を実装した。W も長さはバイト数で受け取る。入力は CP932 か CP932 で表現できる BMP 文字を各 64 単位までとし、超過分は文字境界で切る。片側を省略した場合は同じ値で補う。指定された読みを先頭に保持し、続くローマ字の入力、削除、変換を同じ制限内で処理する。変換操作なしで確定するとアプリが指定した表示文字列を保つ。この挙動と辞書の順位は自作 IME の設定。

両方の入力と通知キューの空きを検査してから状態を変更する。入力コンテキストを保持する UI スレッド以外の操作は拒否。EDIT は確定時の文字列を写して置換する。通常のウィンドウでは、確定通知を既定の手続きに渡した場合に WM_IME_CHAR を送り、未処理分を WM_CHAR としてキューへ渡す。ANSI の WM_IME_CHAR は上位バイトが先頭の 1 通知で受け取り、WM_CHAR の受信時に別々のバイトに分ける。常駐する既定 IME ウィンドウの見た目、全角英数字モード、外部の辞書や学習データは範囲外。

### 日本語 IME の変換対象と文節の編集

[ImmSetCompositionStringW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionstringw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionstringa)（2023-02-09）、[Composition String](https://learn.microsoft.com/en-us/windows/win32/intl/composition-string)（2021-01-07）に基づく。SCS_CHANGEATTR で未変換の入力全体を選択または解除し、変換済みなら 1 文節だけを対象にする。入力と表示の両側に属性を渡すときは同じ文節を指す必要がある。CP932 の 2 バイトを別々に選択する要求は拒否する。

SCS_CHANGECLAUSE では変換対象の左右どちらか 1 か所を変更する。読みが指定されれば隣接する 2 文節を再変換し、その後に続く表示の位置も計算し直す。表示側だけからの変更は、移す部分を含む文節が読みと同じ長さの場合に限る。漢字から読みの区切りを推測できない場合はエラー 50。長さ、各位置、再変換結果との整合性、通知枠を検査してから切り替える。文節数の増減と再変換要求は未対応。

[ToUnicodeEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-tounicodeex)（2023-02-02）の戻り値の範囲外はアプリが文字として使えない。補助参照機での観測に合わせ、変換後の余白を指定範囲内でゼロにする。上限 65,536 単位はランタイムの資源制限。

### 自作 IME の表示と通知の上限

Microsoft の [ImmIsIME](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immisime)、[ImmGetDescriptionW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetdescriptionw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetdescriptiona)（2024-02-22）、[ImmGetProperty](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetproperty)（2022-08-09）を参照。日本語入力ロケールに自作の InchikiBox IME を関連付ける。Unicode、ひらがな・カタカナ変換、文字列設定を申告する。文の予測、外部 IME 間の設定継承、回転と再変換は申告しない。

- [ImmGetCompositionWindow](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionwindow)、[ImmSetCompositionWindow](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionwindow)、[ImmGetCandidateWindow](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcandidatewindow)、[ImmSetCandidateWindow](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcandidatewindow)（2024-02-22）。[COMPOSITIONFORM](https://learn.microsoft.com/en-us/windows/win32/api/imm/ns-imm-compositionform)（2022-11-19）は 28 バイト、[CANDIDATEFORM](https://learn.microsoft.com/en-us/windows/win32/api/imm/ns-imm-candidateform)（2024-02-22）は 32 バイト。定数は [公開されたヘッダーの値](https://github.com/microsoft/win32metadata/blob/b07213e28bcc48221c155024f9c5e0e1a92c6497/generation/WinSDK/RecompiledIdlHeaders/um/imm.h) を確認。ゲストからフィールドごとに読み取る。
- [変換位置の通知](https://learn.microsoft.com/en-us/windows/win32/intl/imn-setcompositionwindow) と [候補位置の通知](https://learn.microsoft.com/en-us/windows/win32/intl/imn-setcandidatepos)（2021-01-07）はキュー経由。設定が通知可能であることを確かめてから切り替える。変換対象位置は選択文節の末尾。候補は 1 リスト、使用座標は符号付き 16 ビットの範囲。標準 EDIT 内で表示し、指定の除外領域を上下左右へ避ける。収まらない一覧は描かず、パスワード欄にも候補を描かない。別のトップレベルウィンドウとしての表示、候補へのマウス入力、通知の厳密な同期順は未検証。
- 仲介側の入力は 64 件を維持。ワーカーの各 UI スレッドで確定結果 64 文字と前後の通知を同時に保持するため、投稿上限を 128 件にした。空き不足の際は既定手続きによる配信開始前にエラー 1816。再入したアプリ自身が空きを埋める場合までの一括配信は保証しない。WM_IME_CHAR から既定手続きで生成する WM_CHAR の lParam は補助参照機に合わせて 1 とする。元の WM_IME_CHAR に付く値は保持する。

### 単一行 EDIT の左端と上端

Microsoft Learn の [EM_GETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-getrect)、[EM_POSFROMCHAR](https://learn.microsoft.com/en-us/windows/win32/controls/em-posfromchar)、[EM_CHARFROMPOS](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos)（2022-11-19 版）、[EM_GETMARGINS](https://learn.microsoft.com/en-us/windows/win32/controls/em-getmargins)、[EM_SETMARGINS](https://learn.microsoft.com/en-us/windows/win32/controls/em-setmargins)（2020-12-11 版）、[スタイル](https://learn.microsoft.com/en-us/windows/win32/controls/edit-control-styles)（2021-08-19 版）を参照した。座標の数値は自作 PE による 96 DPI の補助観測に限定する。

- `WS_BORDER` の有無で書式矩形を各辺 2 または 0 画素内側に置く。左右余白の初期値は各 0。明示した余白は枠の内側から測り、左右が逆転したときは描画可能幅を 0 にする。書式矩形とキャレットの上端は枠に従う。文字位置照会の単一行の y は 0 を返す。
- 幅の照会、中央・右寄せ、横スクロール、クリック、IME 候補と文字描画に同じ文字送りを使う。文字送りは既存の複数行用観測値、字形は IB16 である。自作 [editascii](../tests/editascii/client.c) は空白から `~` までの各文字の直後に X を置き、座標差の 10 倍に中点（小数点以下切り捨て）で得たインデックスを足して報告する。狭い枠、DPI 切替、任意フォント、言語別の組版、画面の Windows との画素一致は未確認。

### メッセージからキー名を得る

[GetKeyNameTextW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeynametextw) と [GetKeyNameTextA](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getkeynametexta)（Microsoft Learn 2024-06-26 版）のビット定義に従う。16～23 ビットで位置、24 ビットで拡張キー、25 ビットで左右修飾キーを区別するかを判断する。文字キーには配列の通常側の文字を、英字には大文字を使う。返す長さは末尾の NUL を含まない。名前が未対応の場合はエラー 50、出力先が空または容量が正でない場合は 87 を返す。現在の名前は ASCII の範囲に限り、特殊キー名の日本語表記やデッドキーは未対応。

[キーボード入力のスキャンコード表](https://learn.microsoft.com/en-us/windows/win32/inputdev/about-keyboard-input)（2025-07-14 版）、[仮想キー](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes)（2025-10-17 版）、[MapVirtualKeyExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-mapvirtualkeyexw)（2024-02-21 版）を参照。テンキーの数字・演算子、F13～F24、Windows キー、アプリケーションキー等の位置を追加した。テンキーと移動キーに同じ下位バイトがあるため、順引きと逆引きは独立に試験する。RDP からのハードウェア入力、Num Lock の状態による切り替え、すべての言語での表示名は別に検証する。

### 大型 PE とホストのアドレス空間

[Linux man-pages 6.20 の getrlimit(2)](https://man7.org/linux/man-pages/man2/getrlimit.2.html) では RLIMIT_AS は仮想アドレス空間を制限し、上限に達した mmap は ENOMEM で失敗し得る。常駐量だけでは空き容量を判断できない。手元の gVisor 上で `--large-exe` による 26 MiB の自作 PE 用領域の確保が両 ISA とも失敗した。上限を据え置いて同じソースのホスト ELF を小さくすると両方で起動できた。[Clang 18.1.3 の最適化オプション](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/clang/docs/CommandGuide/clang.rst) に従い `inchiki` のみ両ホストで `-Os` にする。`seat`、補助ツール、ゲスト PE、32 MiB の制限、ランチャーのスタック制限は維持する。`-Oz` は未解決の組み込み関数が残るため不採用。新たなランタイムライブラリはリンクしない。

### EDIT とキー名の比較範囲

単一行 EDIT で境界の座標を文字の前後に振り分けるときは、文字送りの半分を切り上げる。これは [EM_CHARFROMPOS](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos)（2022-11-19 版）が指定しない丸め方を英語版の実測で補ったもの。キー名と仮想キーの変換も区別する。F13～F24 のスキャンコードから仮想キーへの変換は残す。101 配列で F13、F23、F24 に名前が返らなかったため、当面はこの範囲の表示名を未対応とする。他の 9 キー、106 配列や日本語版での挙動は個別に確認する。

### ウィンドウと日本語入力の関連付け

- Microsoft Learn [Input Context](https://learn.microsoft.com/en-us/windows/win32/intl/input-context)（2021-01-07 版）、[ImmCreateContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immcreatecontext)、[ImmAssociateContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immassociatecontext)、[ImmDestroyContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immdestroycontext)、[ImmReleaseContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immreleasecontext)（2024-02-22 版）、[ImmGetContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcontext) と [ImmAssociateContextEx](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immassociatecontextex)（2022-08-09 版）に基づく。フラグの数値は [Windows SDK 公開定義 b07213e2](https://github.com/microsoft/win32metadata/blob/b07213e28bcc48221c155024f9c5e0e1a92c6497/generation/WinSDK/RecompiledIdlHeaders/um/imm.h) と照合した。
- 新しいウィンドウはスレッドごとの既定の HIMC を共有する。アプリが作成した HIMC を個別に割り当てると、開閉、変換モード、読み、文節、候補、確定文字列と表示位置を分離できる。ハンドルはゲスト内の識別子。別スレッドや Linux の入力環境には渡さない。
- `IACE_CHILDREN` は指定したウィンドウ自身と呼び出し時点の同一スレッドの子孫に適用。Microsoft Learn の表は子のみと記すが、英語版 Server 2025 で親自身も変わったため、試作には実測値を採用した。日本語版の照合は未完了。`IACE_DEFAULT` は指定 HIMC を無視して既定に戻す。`IACE_IGNORENOCONTEXT` は解除済みの対象を飛ばす。関連付けを変更しても従来の HWND と HIMC の組で参照を返せる。キーと確定結果の送り先もウィンドウ単位で追跡する。
- 試作上の制限として自作コンテキストはプロセス内で同時に 8 個、取得中の参照は各 256 件。識別子は再発行しない。関連付けや取得中の参照が残るコンテキストの破棄、変換先の変更はエラー 170 で拒否する。子孫を一括変更する際は全件を事前確認する。上限、失敗時のエラー、非アクティブなウィンドウのメッセージ順は日本語版 Windows 11 の実測が必要。TSF、他社 IME、学習辞書には未対応。

### IME コンテキストの列挙と無効化

[ImmEnumInputContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immenuminputcontext)、[IMCENUMPROC](https://learn.microsoft.com/en-us/windows/win32/api/imm/nc-imm-imcenumproc)、[ImmDisableIME](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immdisableime)（2024-02-22 版）と、引数の定義を含む MicrosoftDocs 原文 [列挙](https://github.com/MicrosoftDocs/sdk-api/blob/docs/sdk-api-src/content/imm/nf-imm-immenuminputcontext.md)・[無効化](https://github.com/MicrosoftDocs/sdk-api/blob/docs/sdk-api-src/content/imm/nf-imm-immdisableime.md)（資料日付 2022-08-04）を参照。両方とも 0 は呼出元のスレッド。資料上のプロセス全体の指定は列挙が 1、無効化が −1。列挙については下記の実測と異なる。実装範囲は同じゲストプロセスの生存中のスレッド。別プロセスの識別子は解決しない。

- 列挙開始時の識別子を保管し、ゲストのコールバックから復帰するたびに次の識別子が存続しているか再確認する。列挙中に破棄した枠を別のコンテキストが使っても、その項目は渡さない。入れ子の列挙は開始時点が異なる。コールバックだけを理由としてウィンドウの参照数を変えない。別スレッドの列挙がその入力状態を操作する権限を与えることもない。
- 最初の最上位ウィンドウで WM_CREATE を処理する直前を無効化の期限とする。WM_NCCREATE からの呼び出しを扱い、プロセス全体を指定した場合は後で作るスレッドにも反映する。作成済みの独自コンテキストや使用中の状態が残っていれば一括変更を拒否する。この拒否条件、早期打ち切りの戻り値、空集合や列挙順は試作時の方針。日本語版の参照値は未確認。
- [WM_IME_SETCONTEXT](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-setcontext)（2021-01-07 版）、[SetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setfocus)（2024-02-22 版）、[WM_SETFOCUS](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-setfocus) と [WM_KILLFOCUS](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-killfocus)（2025-07-14 版）を比較対象にした。`imactive` は非表示の自作ウィンドウだけでフォーカス遷移の順と、その時点の GetFocus を記録する。WM_IME_SETCONTEXT の通知と描画フラグの反映はまだ未実装。

### フォーカスと IME の通知順

2027-01-01 に [Windows 11 の公開ビルド](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) を再確認。比較目標は一般提供の 26H2（2026-12-11、KB5143899、26300.10253）の日本語版。以下は英語の補助環境と自作 PE に基づく暫定動作。

- [SetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setfocus)（2024-02-22 版）と [WM_ACTIVATE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-activate)（2025-07-14 版）に従い、既定処理から生じるフォーカス取得と明示要求を分ける。初回に非表示のルートを SetFocus でアクティブにした場合は二段の通知を観測した。既に入力先の同じ窓を指定し直しても通知しない。
- [WM_IME_SETCONTEXT](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-setcontext)（2021-01-07 版）の送信を実装。新しい論理上の入力先を公開し、旧窓に WM_KILLFOCUS、旧窓に解除、新窓に有効化、新窓に WM_SETFOCUS の順で送る。解除と有効化のフラグは補助環境の観測値 `0xc000000f`。HIMC を切り離した窓でも通知し、スレッドで IME が無効の場合は省く。処理途中に入力先がさらに変わった場合は通知中の組だけを完了する。アプリが既定処理へ渡す表示フラグを描画に反映する処理、IME 専用のシステムウィンドウは未実装。
- [ImmEnumInputContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immenuminputcontext)（2024-02-22 版）で同一スレッドの既定コンテキストを最初に置き、独自作成分を新しい順に渡す。枠の再利用後も発行順で決める。識別子 1 は資料では現在のプロセス、英語の補助環境ではコールバック 0 回、戻り値 FALSE だった。[別スレッドと枠の再利用を含む試験](../tests/imscope/client.c) も同じ結果を返したため、下記のとおり修正した。

### 大型サービスと遅延実行ファイルの受け渡し（2027-01-01）

- ホストの freestanding 版 memcpy、memset、memmove は 32 バイトずつ処理し、末尾は残った分だけ処理する。重なる領域では方向を選び、1 ブロックを一時退避する。Clang 18.1.3 の固定長組み込みを使用し、[Clang 18.1.8 拡張仕様](https://releases.llvm.org/18.1.8/tools/clang/docs/LanguageExtensions.html) のインライン保証を参照。外部ライブラリ呼び出しの有無は生成した ELF でも検査する。
- 自作 MSI 中の大型サービスと遅延 EXE を同時に承認した場合、展開担当の提出領域を 64 KiB × 4 行と検査語用の 16 バイトにした。仲介側は各行の CRC を自分で生成する。共有内容の一度限りの私有コピー、容量、位置、要求元、期限、128 KiB ごとの通信量の課金を保つ。未公開の領域は引き続き仲介側と限定した検査担当しか読み出せない。
- 仲介から当該 EXE とサービスへは別々の読み取り専用領域を各 256 KiB 確保する。既存の検査単位ごとに行境界に合わせて最大 4 行を渡し、毎回 4 回分の通信枠を消費する。パイプには位置、実データ長、総長を含むヘッダーだけを流す。受信元を担当プロセスの専用チャネルから判断し、単調に進む位置と現在の段階を照合。異なるプロセスではマッピング全体を外し、仲介側以外で再度書き込み可能にできないよう制限を保つ。Linux man-pages 6.20 の [mmap(2)](https://man7.org/linux/man-pages/man2/mmap.2.html) と [mprotect(2)](https://man7.org/linux/man-pages/man2/mprotect.2.html) を参照。
- サービスの受信は元の参照領域の復元と照合の後に限る。各行の比較が済んでからカーソルを確定し、公開前に保管した全内容を再照合する。遅延 EXE も承認済みハッシュと全長の照合を終えるまで実行状態へ移らない。他の通常ファイルや検査用読み出しは以前の 64 KiB 制限のまま。CPU とアドレス空間の上限は各プロセス 1 秒と 32 MiB に据え置いた。

### ビット操作と要素別の可変シフト（2027-01-01）

- [Intel SDM 第1巻](https://cdrdv2-public.intel.com/929351/253665-093-sdm-vol-1.pdf) 5.1.16・21.1.3 節、[第2A巻](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf) と [第2B巻](https://cdrdv2-public.intel.com/929354/253667-093-sdm-vol-2b.pdf) の各命令（093US、2026-09）を参照。[整数命令](../src/bmi.h) は ANDN、BEXTR、BLSI、BLSMSK、BLSR と BZHI、MULX、PDEP、PEXT、RORX、SARX、SHLX、SHRX の 32・64 ビット形式。既存の TZCNT と合わせて仮想 CPU の CPUID.07H.0H の EBX ビット 3 と 8 を有効化。VEX の L、マップ、必須接頭辞、予約ビットを検査し、AVX は公開しない。メモリ参照と入力レジスターの読み取り完了後に出力を書き、MULX の宛先が同じなら上位積が残る。
- A64 2026-03_rel（2026-03-26、Arm 公開命令記述の Stanford 掲載版）の [SSHL](https://www.scs.stanford.edu/~zyedidia/arm64/sshl_advsimd.html)、[SQRSHL](https://www.scs.stanford.edu/~zyedidia/arm64/sqrshl_advsimd.html)、[SMULH](https://www.scs.stanford.edu/~zyedidia/arm64/smulh.html)、[UMULH](https://www.scs.stanford.edu/~zyedidia/arm64/umulh.html) と [Arm ACLE AdvSIMD](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) を参照。[可変シフト](../src/neonint.h) は SSHL、USHL、SRSHL、URSHL、SQSHL、UQSHL、SQRSHL、UQRSHL。各要素の下位 8 ビットを符号付き移動量とし、右シフト時の丸め、要素幅以上の移動、飽和と累積フラグ FPSR.QC を扱う。無効な要素幅は停止。スカラーと 64 ビットベクトルの書き込みで上位の残りを消去する。
- [単体試験](../tests/bitops.c) は命令を直接検査する。ホストとの比較は試験用 ELF に限定。x64 は CPUID で両拡張が揃う場合だけ定義済みのフラグと値を比較し、ARM64 は命令ごとに FPSR を退避・復元する。ゲストが読む機能情報や命令実行にはホストの検出結果を使わない。

### IME 列挙時のスレッドと通知の再入（2027-01-01）

- [ImmCreateContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immcreatecontext)、[ImmEnumInputContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immenuminputcontext)（2024-02-22 版）。既定の入力コンテキストは、まだ窓のないスレッドが最初に独自のものを作成するときにも用意する。プロセス全体では新しいスレッドから、各スレッドの既定、作成の新しい順に列挙。0 は現在、0xffffffff は全体、他は生存中のスレッド ID と照合する。一致しない場合はエラー値を変えず FALSE。これは参照環境での 1 と 0xffffffff の挙動を優先した暫定判断。終了直後の ID、コンテキストなしの場合は [imlife](../tests/imlife/client.c) で追加比較する。
- [WM_KILLFOCUS](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-killfocus)、[WM_SETFOCUS](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-setfocus)（2025-07-14 版）、[WM_IME_SETCONTEXT](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-setcontext)（2021-01-07 版）。[imredirect](../tests/imredirect/client.c) の実測を使った。WM_KILLFOCUS 中の再入後も元の窓の解除を行う。有効化通知中の再入後もその窓に WM_SETFOCUS を届ける。再入で決まった入力先は上書きせず、再入後には対象 HWND の存続を再確認する。[imdrop](../tests/imdrop/client.c) はこの 4 種類の通知からそれぞれ子窓を破棄する。

### 最初の入力コンテキストと破棄中のフォーカス（2027-01-01）

- [ImmEnumInputContext](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immenuminputcontext) と [SetFocus](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setfocus) の Win32 公開仕様を参照。呼出元を含む有効な列挙では、最初の HWND や独自 HIMC の作成前から既定の HIMC を 1 個見せる。無効化済みのスレッドや、他スレッドだけの照会では新規作成しない。
- 切替先を通知する間に WM_KILLFOCUS で以前のウィンドウが消える場合、SetFocus の復帰直前にも同じ HWND の存続を確かめる。閉じた HWND は返さない。モーダル所有者の退避中のツリーは通常の子窓の探索対象外。これらの境界は自作 PE で観測した Server 2025 の動作で、日本語版の確定仕様にはしていない。
- [ReadFileEx](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfileex) と [非同期読み取りの EOF](https://learn.microsoft.com/en-us/windows/win32/fileio/testing-for-the-end-of-a-file) を参照。エラー 38 を受け取る時点も記録する。補助 Server x64 の NTFS 限定で [exerrors](../tests/exerrors) の即時エラー記録が完全一致した場合に 1 回だけ新しい一時ディレクトリで再実行。完了ルーチン側の全記録が得られなければ失敗する。対象 OS とローカルの比較条件に変更なし。

### GDI の論理フォントと画面への転送（2027-01-01）

- [LOGFONTW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-logfontw)、[CreateFontW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createfontw)、[CreateFontIndirectW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createfontindirectw) と [GetTextFaceW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextfacew)（関数は 2024-02-22 版）を参照。両 ABI の 14 引数と間接指定を同じ [記述子](../src/fontapi.h) に変換。先頭 28 バイトに CP932 の 32 バイトまたは UTF-16 の 32 単位が続く。[GetObjectW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getobjectw)（2023-02-09）は論理値、GetTextFace は実際に選んだ IB16 を返す。指定された名前でホストのファイルは開かない。
- [GetStockObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getstockobject)（2022-10-12）、[SelectObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-selectobject)（2021-10-13）、[DeleteObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-deleteobject)（2024-02-22）。固定 7 種、プロセスごとに作成 32 個。選択中の独自フォントは画面とメモリ DC をすべて調べて削除を拒否する。解放後にスロットを再使用してもハンドルは再発行しない。
- [GetTextMetricsW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextmetricsw)（2024-11-20）、[GetTextExtentPoint32W](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentpoint32w)（2023-02-09）を参照。IB16 で高さ 1～64、指定する平均幅 1～32 画素。高さ 0 は 16、幅 0 は縦横比を維持する。内部レディングは 0。和文・半角の送り幅を計測、折り返し、クリッピング、実際の描画で共有する。太字、斜体、下線、取り消し線はビットマップ上で合成する。回転、範囲外のサイズ、未対応文字セットや出力精度は失敗する。Windows 固有書体、アウトライン、カーニング、フォント列挙や品質指定による違いは未再現。
- [描画リスト](../src/drawlist.h) が渡すフォント情報は寸法と装飾の値だけ。仲介側は予約領域、長さ、範囲、装飾を検査し、拡大する面積に応じてテキストの処理量を最大 16 倍に換算してから描画する。選択解除や削除後にも古いポインターを参照しない。

### 入力コンテキストごとの変換中の書体（2027-01-01）

- [ImmSetCompositionFontW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionfontw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immsetcompositionfonta)（2024-02-22）、[ImmGetCompositionFontW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionfontw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionfonta)（2024-11-20）を参照。GDI と [LOGFONT の検査・変換](../src/logfont.h) を共有し、全項目の検査に通った値を HIMC 内に複製する。HFONT の作成や DC への選択は不要。未設定の取得は 0、出力領域は保持する。
- [IMN_SETCOMPOSITIONFONT](https://learn.microsoft.com/en-us/windows/win32/intl/imn-setcompositionfont)（2021-01-07）は [WM_IME_NOTIFY](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-notify) で渡す。現在の試作は、設定済みの値と同じ場合も保存後に、その HIMC に関連付けられた入力先へ同期通知する。受信中に再設定、関連先の切替、HIMC の破棄もできるため、ゲストから戻った後に同じスロットへ書き戻さない。初期値、通知先と順序は版ごとの比較が必要。
- EDIT の変換中だけ一時表示してキャレットの高さ・位置と候補欄を追従させる。伏せ字では置換済みの字形で幅を計算し、描画列にも置換後の文字だけを記録する。確定・取消後は通常の本文の書体に戻る。指定なしでは既存の編集表示を維持する。候補リスト本体や確定済みの文書の文字サイズは変更しない。

### 指定幅に収まる日本語と文字別の幅（2027-01-01）

- [GetTextExtentExPointW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentexpointw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentexpointa)（2023-02-09）と [GetTextExtentPointW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextextentpointw)（2024-11-20）を参照。[測定処理](../src/gdiwidth.h) は CP932 バイト位置と UTF-16 単位位置を保持し、2 バイト文字の両位置に同じ累積幅を返す。UTF-16 の補助文字も途中で分割しない。収まる範囲と無関係に SIZE は全文、収まる個数の出力を省いた場合は指定幅を無視する。戻り幅の配列は全文分の領域を検査する。収まった部分より後の要素に依存してはならない。
- [GetCharWidth32W](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharwidth32w)、[GetCharWidthFloatW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharwidthfloatw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharwidthfloata)（2024-11-20）、[GetCharWidthW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharwidthw)（2024-02-22）。選択した IB16 の両端を含む 256 文字までの範囲に対応し、整数と単精度浮動小数点の表現を返す。文字別の照会で未収録なら既定文字 `?` の幅を使う。文字列中の欠字は従来どおり全角の枠で表示。ANSI の 2 バイト値を上位から CP932 として読む点、未収録の補助文字、空文字列の出力は対象版での確認を要する。
- [GetTextCharset](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextcharset) と [GetTextCharsetInfo](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextcharsetinfo)（2025-08-15）、[FONTSIGNATURE](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-fontsignature)（2024-02-22）。IB16 は日本語のビットマップ書体で、文字セット 128 と 6 個の 0 の DWORD を返す。無効な DC、未読込の書体、非 0 の予約値は DEFAULT_CHARSET で失敗。

### 描画先の状態を保存して戻す（2027-01-01）

- [SaveDC](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-savedc)・[RestoreDC](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-restoredc)（2024-02-22）を参照。保存番号は描画先ごとに 1 から始まる。正は保存番号、負は最上段を -1 とする相対位置。復元した段とその上の段は消える。番号 0 と範囲外は状態を変えずエラー 87。試作の上限はプロセス全体で 64 段。使い切るとエラー 8 で、他の DC の保存分を消さない。
- [SelectObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-selectobject)（2021-10-13）と [DeleteObject](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-deleteobject)（2024-02-22）を参照。[保存領域](../src/dcsave.h) は書体、ブラシ、ビットマップの識別子と各色、背景・伸縮モード、ブラシ原点を記録する。画像の画素は複製しない。保存中の自作オブジェクトの削除と、別 DC への同一ビットマップの選択は拒否する。遅延削除などの境界は Windows 側の追加比較を要する。
- 画面の切り取りと描画権限は現在のウィンドウに従う。保存領域から描画先、所有者、画面の範囲を復元しない。メモリ DC の境界は選び直した画像の寸法で決める。EndPaint、ReleaseDC、DeleteDC、作成スレッドに紐付くメモリ DC の破棄で各段の参照を外す。パレット、ペン、任意の座標変換の保存は未対応。

### 作業日誌の計測と照合（2027-01-01）

[収集](../tools/collect) で `tools/profile --worklog` の手元 10 行と CI 20 行もまとめる。両方に同じコミットと作業日誌 PE の組を要求し、既存の単独試験 `worklog-ci.tsv` とは区別する。各セッションの起動、接続待機、操作、切断待機、再接続をこの順で確認する。操作回数は 1 セッション 32 回。RDP のプロセス数・画像量を含む計測は列が異なり、別に集計する。

### 書体名の終端と初期状態（2027-01-01）

[GetTextFaceA](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextfacea) と [GetTextFaceW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextfacew)（2024-02-22）は、出力先が NULL の照会で終端を含む必要量を返す。実コピーでは [fontface](../tests/fontface/client.c) の観測を基に、A は終端を除くバイト数、W は終端を含む UTF-16 単位数を返す。容量 1 の A は 0 を返しても 1 バイトの終端を書き込む。IB16 の名前は ASCII。任意の多バイト書体名の途中での切り詰めは未検証。

### 文字を描く位置と初期ビットマップ（2027-01-01）

- [MoveToEx](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-movetoex)、[GetCurrentPositionEx](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcurrentpositionex)（2024-02-22）。論理座標は現段階で 1 単位 1 画素。ブラシ原点と現在位置を分け、POINT は 32 ビット 2 個とする。SaveDC の対象に現在位置と整列方法を追加。
- [SetTextAlign](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-settextalign) と [GetTextAlign](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-gettextalign)（2021-10-13）、[TextOutW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-textoutw) と [A](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-textouta)（2023-02-09）。横書き IB16 の文字幅、高さとアセントを使い、左・右・中央、上・下・ベースラインを合わせてから描画列に格納する。TA_UPDATECP は引数の位置を無視し、成功後だけ現在位置を更新する。右揃えで左へ進み、中央では維持する挙動は比較待ち。右から左への組版と縦書きは未対応。
- [CreateCompatibleDC](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-createcompatibledc)（2024-02-22）。作成直後のモノクロ 1 × 1 画素に文字を描けなかったため、共通のストックハンドルに対して DC ごとに 2 バイトの行を確保。ゲストからアドレス指定できる DIB の枠を使わず、DC 再利用時に消去する。RestoreDC は選択を戻し、描いた内容を保つ。初期色と DC 間の画素共有の有無は対象版照合が必要。

### 文字ごとの移動と矩形指定（2027-01-01）

- [ExtTextOutW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-exttextoutw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-exttextouta)（2023-02-09）、[SetBkMode](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-setbkmode)（2025-05-01）を参照。[文字の配置](../src/exttext.h) は UTF-16 単位ごと、CP932 は元のバイトごとに指定された移動量を文字ごとに集める。幅が標準と同じ部分はまとめて転送し、異なる位置では描画を分ける。文字列や配列と描画先の DIB が重なり得るため、矩形・全移動量・次の現在位置を描画の前に検査する。
- ETO_OPAQUE の塗りつぶしは空文字と透明モードにも適用。ETO_CLIPPED は表示領域をさらに狭める。窓の描画には従来の仲介側のクリップが残る。ETO_PDY の垂直成分は現段階で正を上に仮定。TA_UPDATECP との組み合わせ、隣り合う字形が重なる際の背景、逆向きの矩形、補助文字の割り当ては参照比較が必要。
- 上限は既存の 256 UTF-16 単位と CP932 最大 512 バイト。仕様の最大 8192 文字、グリフ番号、双方向整形、言語別置換は未対応で要求を拒否。座標を 64 ビットで足し、各文字までの累積移動量と次の現在位置が符号付き 32 ビットから外れるとエラー 534。

### アプリが指定する書体と変換前の書体（2027-01-01）

- [WM_SETFONT](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-setfont)・[WM_GETFONT](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-getfont)（2025-07-14）に従い、BUTTON と STATIC に対して A/W 両経路から HFONT を指定できる。既定値は NULL。コントロールの大きさを変えずに字形、配置と基準高さを再計算する。再描画を求めるのは lParam 下位 16 ビットが非 0 の時。描画中のサブクラスは再設定や自身の破棄が可能なので、復帰後には元スロットを再使用しない。
- ペイント DC と独立に各コントロールが借りている HFONT を保存。アプリが書体を差し替えるか、WM_NCDESTROY が完了するまで削除を拒否する。制御側からは自動削除しない。Windows 側の寿命違反時の挙動は未検証。
- [ImmGetCompositionFontW](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionfontw)・[A](https://learn.microsoft.com/en-us/windows/win32/api/imm/nf-imm-immgetcompositionfonta)（2024-11-20）。既定・新規どちらの HIMC にも未設定時の取得に成功した補助比較から、従来の「未設定なら 0」を修正。既定は自作 IB16 の高さ 16、半角幅 8、ウェイト 400、SHIFTJIS_CHARSET とした。取得だけで明示設定、HFONT 消費、通知、表示変更は行わない。日本語版固有の値は要照合。

### 一覧とコンボボックスの行高（2027-01-01）

- [LB_GETITEMHEIGHT](https://learn.microsoft.com/en-us/windows/win32/controls/lb-getitemheight)・[CB_GETITEMHEIGHT](https://learn.microsoft.com/en-us/windows/win32/controls/cb-getitemheight)（2020-12-11）に合わせ、一覧の項目と選択欄の高さを区別する。固定行高の LISTBOX と CBS_DROPDOWNLIST は WM_SETFONT で書体を借り、通常行と選択行、開いたメニューも同じ書体で描く。描画用に一時作成する領域には元のコントロールで確定した寸法を値渡しする。
- [リストのスタイル](https://learn.microsoft.com/en-us/windows/win32/controls/list-box-styles)（2021-03-22）・[LB_GETITEMRECT](https://learn.microsoft.com/en-us/windows/win32/controls/lb-getitemrect)（2022-11-19）・[LB_ITEMFROMPOINT](https://learn.microsoft.com/en-us/windows/win32/controls/lb-itemfrompoint)（2020-12-11）。LBS_NOINTEGRALHEIGHT は外寸を保持し、それ以外は現在の高さに収まる行数に切り下げる。選択が画面内にあった場合に限って再度見える位置へ調整する。寸法変更時に使用中の DC や退避中の画面と競合する場合は、状態を変える前にエラー 170 で拒否する。
- [CB_GETDROPPEDCONTROLRECT](https://learn.microsoft.com/en-us/windows/win32/controls/cb-getdroppedcontrolrect)（2022-11-19）。選択欄は行高に 2 画素を加え、既存の枠 6 画素、下のリスト高さを維持する。寸法調整、明示的な行高の再設定順、選択位置は自作画面での方針。Windows 参照では同じ PE が返す相対寸法を別に記録する。可変行高とオーナー描画は対象外。

### EDIT の書体、行配置とカーソル（2027-01-01）

- [WM_SETFONT](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-setfont)（2025-07-14）で書体を受け取る。未指定は従来の文字ごとの送り、指定時は同じ書体を DC で測った半角・全角の送りを使う。切替時には行のキャッシュと横位置を更新し、選択と取り消し履歴を保持する。再描画なしでもフォーカスを持つ入力欄のキャレット位置を更新する。
- [EM_GETRECT](https://learn.microsoft.com/en-us/windows/win32/controls/em-getrect)・[EM_POSFROMCHAR](https://learn.microsoft.com/en-us/windows/win32/controls/em-posfromchar)・[EM_CHARFROMPOS](https://learn.microsoft.com/en-us/windows/win32/controls/em-charfrompos)（2022-11-19）の座標を、選択領域、折り返し、スクロール時の描画と共通の寸法から求める。[EM_LINESCROLL](https://learn.microsoft.com/en-us/windows/win32/controls/em-linescroll)・[EM_SETTABSTOPS](https://learn.microsoft.com/en-us/windows/win32/controls/em-settabstops)（2020-12-11）。横スクロールは半角幅で数え、タブの指定は既存のダイアログ単位を使う。A から W への転送に、符号付きの移動量を渡す EM_LINESCROLL を追加した。
- 入力中に IME が明示された書体を持つ場合は変換中だけそちらの幅と高さを使う。未設定なら入力欄の書体に従う。候補一覧は独立した既定書体で描画し、伏せ字の欄では候補を描かない。任意の書体・可変 DPI・縦書きの再現は未対応。

### Windows Installer の機能利用履歴（2027-01-01）

- [MsiUseFeatureW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeaturew)（2023-02-09）、[MsiUseFeatureExW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiusefeatureexw)（2024-02-22）、[MsiGetFeatureUsageA](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureusagea)（2024-11-20）と各 A/W 版を接続。[公開ヘッダーの宣言](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/Msi.h)（2027-01-01 照合）のモード 0 と INSTALLMODE_NODETECTION（-2）、予約値 0 を受理する。対象はこのスコープのマシン単位の製品 1 件と、公開されたローカル機能。広告、配布元実行、個別ユーザー管理と自動修復は未対応。
- 仲介側は正規化した製品 GUID と大文字小文字を区別した機能名を検証する。実際の製品と登録順を引き直し、ローカルの機能を使うときだけ利用回数と日本時間の日付をまとめて変更する。日付は MS-DOS 形式。回数のあふれと表現範囲外の日付は拒否する。読み取り専用の検査では照会のみを許可し、未使用の照会は 1603 を返して出力を維持する。未導入・未公開の利用で回数は増えない。
- 保存時のバージョン 1〜4 は利用履歴なし。履歴がある場合のみ 5〜8 とし、長さが必ず 38 の製品・アップグレード GUID の各 64 ワード欄で、終端より後の 48 バイトずつを 16 件分の回数と日付に使う。通常の通信形式、容量とメタデータ上限は変わらない。新形式の読込は日付、回数、機能の登録先を検証する。履歴がある保存先は旧版では開けない。製品の削除で履歴も破棄する。

### 導入済みコンポーネントの取得（2027-01-01）

- Windows Installer 5.0 系の [MsiProvideComponentW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidecomponentw)（2023-02-09）、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiprovidecomponenta)、[公開定数](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/Msi.h)、[エラー一覧](https://learn.microsoft.com/en-us/windows/win32/msi/error-codes) を参照。ローカル導入済み製品で既定モードは機能と親の登録済みキーを検査し、修復・再導入が必要なら未対応の 50 で止める。EXISTING は当該キーの不在で 2、NODETECTION と NOSOURCERESOLUTION は登録されたローカルパスを返す。広告、配布元からの実行、再導入フラグは対象外。
- [FeatureComponents](https://learn.microsoft.com/en-us/windows/win32/msi/featurecomponents-table)、[Feature](https://learn.microsoft.com/en-us/windows/win32/msi/feature-table)、[Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table) の対応を導入済み媒体から検証する。呼出しごとの再読込では仲介通信の上限に達したため、製品・パッケージ ID と対応表だけをワーカーに最大 4096 バイトで保持。ファイルやディレクトリの実在と登録情報は毎回仲介側で取り直す。条件により導入されなかった構成要素は 1634、別の機能のみの構成要素は 1607 とする。
- パス変換を MsiGetComponentPath と共有し、成功時は前節の利用履歴に反映する。長さのみ・出力なしは加算、短い領域（234）と読取専用（5）は加算しない。エラーの優先順を含め自作媒体での暫定仕様。インストール済み製品を使った対象 Windows での比較が必要。
- msi.dll の番号は自作 [msiidentity](../tests/msiidentity/observed.txt) と [msimaint](../tests/msimaint/server.txt) の比較記録を根拠に追加。A/W の順で GetFeatureUsage は 59/60、ProvideComponent は 104/107、UseFeature は 154/155、UseFeatureEx は 192/193。空き番号 105 は未解決のままにした。

### 文書保存時の ReplaceFile（2027-01-01）

- Microsoft [ReplaceFileW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew)・[ReplaceFileA](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilea)（2023-06-01）を参照。対象はセッション内の同一ボリュームの通常ファイル。旧文書の作成時刻と DACL を残し、新しいファイルの内容、ID、最終書込時刻を採用する。指定時は旧文書をバックアップへ移動する。別ファイルシステムへの名前解決は行わない。
- ワーカーで正規化した最大 3 個の UTF-16 名をまとめて送り、仲介側でも長さ、文字、親、別名の衝突、削除・作成権、元の読み書き、共有、読取専用、マッピングと ACL 容量を検査してから動かす。バックアップの上書きで配列を詰めた場合は、新しいファイルを名前から引き直す。削除共有付きのハンドルがある場合はバックアップに移った内容を引き続き読める。成功時だけ既存の保存処理へ渡す。
- 未対応は WRITE_THROUGH、別ストリーム、暗号化、圧縮、8.3 名、開いたまま残す名前のない旧ファイル、処理途中の障害に伴う個別エラー。保存媒体・システム所有ファイルは変更しない。失敗時のコードと監視通知の順序は対象 Windows と追加照合する。今回の試験ではクラッシュ後の復旧やファイルシステム全体の原子性は評価していない。

### 登録された製品の管理区分（2027-01-01）

- Windows Installer 5.0 系。[MsiIsProductElevatedW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevatedw) と [A 版](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevateda)（2023-02-09）、[導入先の区分](https://learn.microsoft.com/en-us/windows/win32/msi/installation-context)、[MsiGetProductInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfow)、[Ex 版](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetproductinfoexw)、[ヘッダーのプロパティ名](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/Msi.h) を確認。
- 管理区分は保存領域の製品登録から判断する。GUID を検証し、仲介側から受け取った ProductRecord と一致して初めて BOOL を 4 バイト書く。現行の ProductRecord はマシン単位のインストールのみ。該当時は管理対象で AssignmentType は文字列の 1。ユーザー単位の照会で代用せず、呼び出し元の権限やホストの設定には作用しない。広告とユーザー単位の製品は未対応。Ex での AssignmentType の受理は共通の照会実装による暫定仕様。
- [MsiGetFeatureUsageW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msigetfeatureusagew) の未登録製品に対するエラーを実測に合わせて 1605 とした。製品が既知で履歴がない場合の扱いと区別する。製品が未登録なら利用回数と日付は書き換えない。

### バックアップを省略した上書き時の開いたファイル（2027-01-01）

- 上記の [ReplaceFileW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew)（2023-06-01）と dd62916d の両比較環境で、旧ファイルが読取・削除を共有する場合を確認した。バックアップ名を省略しても古いハンドルから旧データと旧 ID を読める。ディレクトリの同名エントリは新しいデータと ID を指す。
- 仲介側で旧ファイルを名前の検索、列挙、親の移動・削除、保存対象から外す。通常の削除保留とは別に扱い、ハンドルから削除を取り消して古い名前を復活させる操作を拒否する。旧ファイルの消費領域と ACL 枠は最後のハンドルを閉じるまで保持する。旧ファイルを変更、解放しても置換先に再度通知しない。既存の共有違反、使用中のイメージ、マッピング、読取専用の拒否を維持する。
- [WM_SETFONT](https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-setfont)（2025-07-14）、[EM_SETMARGINS](https://learn.microsoft.com/en-us/windows/win32/controls/em-setmargins)（2020-12-11）と [TEXTMETRICW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-textmetricw) を参照。書体切替時の余白の計測を、描画や文字送りから分けた。EC_USEFONTINFO と NULL での解除は別の操作として記録する。

### 浮動小数点状態の退避と復帰（2027-01-01）

- 日本語版 Windows 11 26H2 向けに、[Intel SDM Vol. 2A 253666-093](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf) の FXSAVE / FXRSTOR、表 3-48、3-49、FLDCW、FNSTCW、FNINIT、FNCLEX、FNSTSW と、MSVC 17.0 の [x64 呼出規約](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170) と [ARM64 呼出規約](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170)、Win32 の [x64 CONTEXT](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-context) を確認。ホストの浮動小数点状態を読み書きせず、明示的なゲスト幅で変換する。
- [fxarea.h](../src/fxarea.h) で x87 の物理タグと TOP から始まる 80 ビットの保存順を対応付け、[x87.h](../src/x87.h) で XMM0〜15 と MXCSR を含めて転送する。REX.W で命令・データのオフセット幅が変わる。Windows の初期制御語は 0x027f、FNINIT は 0x037f。どちらも例外はマスクする。未対応の制御やトラップを拒否し、MXCSR_MASK の値で検査が緩くなることはない。
- 16 バイト境界と全 512 バイトの権限を先に確認し、末尾の予約域とアプリ用領域は書き換えない。2 ページの実際の配置が離れている場合は [sparse.h](../src/sparse.h) で命令の完了まで書戻しを保留する。通常の命令の上限は 32 バイトのまま。x87 算術、非マスク例外、XSAVE、AVX は未対応。CPUID の広告は広げていない。

### x87 の値の入出力と丸め（2027-01-01）

- 前節の [Intel SDM Vol. 2A 253666-093](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf) の FLD、FILD、FST、FSTP、FIST、FISTP、FISTTP、FXCH、FCHS、FABS、FFREE を参照。ゲスト x87 の 80 ビットは符号・指数 16 ビットと明示的な整数部を含む仮数 64 ビットで保持する。メモリ上の 10 バイトと退避時の 16 バイト間隔を区別し、80 ビット同士の移動では非数のペイロードも保存する。
- [extended.h](../src/extended.h) は 16/32/64 ビット符号付き整数と単精度・倍精度の変換で、x87 の四つの丸め方向を使う。FISTTP はゼロ方向固定。MXCSR の非正規化数の扱いは x87 に適用しない。[x87stack.h](../src/x87stack.h) はスタック 8 段の物理タグと TOP、マスクされた例外の無効演算、範囲外、精度、C1 を更新する。メモリは命令ポインターの記録・スタック操作より前に検査する。バイナリ演算と三角関数、非マスク例外はこの段階では未対応。
- [製品の管理区分](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevatedw) の出力値に関する追加測定は未登録の自作 ID に限定する。出力先が変更されたという観測だけから具体的な値は仮定しない。

### x87 演算精度と丸め直後の例外（2027-01-01）

[Intel SDM Vol. 2A 253666-093](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf) の FADD、FSUB、FMUL、FDIV、FCOM、FUCOM、FCOMI、FTST、FCMOVcc と各逆順・整数入力・ポップ形式を確認した。[extmath.h](../src/extmath.h) は 24、53、64 ビットの演算精度と 15 ビット指数を独立に扱う。加減算で最上位ビットを 126 に合わせ、乗算は 128 ビットの積を残し、除算は固定回数で商と余りの有無を求める。演算順、格納先レジスター、比較結果が入るフラグとポップ回数を復号してから適用する。

最小正規化数の近くでは仮数を丸めたときの桁上がりにより、同じ結果でもアンダーフローの有無が変わった。x64 CPU との比較に従い、指数範囲を制限する前に指定精度の丸めで境界に達するかを 1 ビット余分に調べる。単精度・倍精度への格納も同じ判定を使う。x87 の全命令、非マスク例外、ホスト CPU の実装差を網羅したとは扱わない。

### 文字の送り幅を構成する距離（2027-01-01）

日本語版 Windows 11 26H2 の GDI。Microsoft Learn の [GetCharABCWidthsFloatW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharabcwidthsfloatw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharabcwidthsfloata)、[ABCFLOAT](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-abcfloat)、[GetCharABCWidthsW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharabcwidthsw)（2023-02-09 の関数資料）を確認した。浮動小数点版はビットマップ書体にも適用できる。整数版は TrueType 専用のため、IB16 では未対応エラー 50 とし、出力を変更しない。失敗時の最終エラーは Windows との比較前の暫定値。

[文字幅の取得](../src/gdiwidth.h) では選択した書体の字形を描画時と同じ倍率・太さ・傾斜で走査し、左右の余白と字形の幅を 3 個の binary32 に変換する。空白は字形幅ゼロとして後ろに送り幅を置く。下線と取消線は字形に含めない。欠落文字は既存の幅 API と同様に既定文字を使う。全範囲を変換した後で一度だけ出力を検証する。対象は等倍の論理座標、CP932 と BMP、最大 256 文字。負のはみ出しを含むアウトライン書体と座標変換は対象外。

[補助 Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53133733764/job/164535809097) の editfontmargins では、24 ピクセル指定の書体が TrueType で、変更直後の左・右余白は単一行 2・3、複数行 6・3。システム書体は TrueType でなく双方 0・0。IB16 の余白と異なる。観測値を他の書体に転用せず、字形と入力欄の位置を別々に比較する。

### コピーの途中経過と中止（2027-01-01）

- 日本語版 Windows 11 26H2 を対象に [CopyFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-copyfileexw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-copyfileexa)、[LPPROGRESS_ROUTINE](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nc-winbase-lpprogress_routine)（2024-02-22）を確認。コールバックは全体の大きさ・転送量、現ストリームの大きさ・転送量、ストリーム番号、通知理由、元・先のハンドル、呼出側のデータを受け取る。Windows x64 は第 5〜9 引数をホーム領域の後、ARM64 は第 9 引数だけを SP 位置に置く。
- [実行側](../src/copyprogress.h) はデータ本体に触れず、A/W のパスを解決して [仲介側](../src/diskcopy.h) に送る。仲介側は通常のファイルだけを扱い、共有・アクセス権、削除権、容量、バイト範囲ロックを検査。プロセスごとに最大 8 組の世代付きハンドルと位置を保持する。名前の再解決や通知前のアドレスに頼らず、各回の実ファイル、変更番号、長さを再検査し、1 回最大 4 KiB を転送する。変更は同一の私有ボリューム内に限定した。
- PROGRESS_QUIET でも取消変数を確認する。CANCEL なら削除し、STOP なら転送済みの部分を残す。いずれも ERROR_REQUEST_ABORTED（1235）。単一ストリームと COPY_FILE_FAIL_IF_EXISTS が対象。代替ストリーム、再開フラグ、ネットワーク共有、パッケージの読み取り専用アーカイブ、通知内のブロッキング待機は対象外。同期通知の回数、共有マスク、取消時の挙動は実 Windows との比較を続ける。

### 通知からの再入と再起動（2027-01-01）

[copyjournal](../tests/copyjournal) は自作 PE の中で 4 KiB 目の通知から同じコピー元、別のコピー先を指定してもう一度コピーを開始する。内側の通知中は外側の位置が変化せず、復帰後も最初のハンドルで処理を続けることを確かめる。先頭 4 KiB という区切りと上書き先の ID 維持はこの仲介実装の回帰条件。Windows が任意のファイルで同じ大きさに分けるとは仮定しない。[copyreview](../tests/copyreview) は別のプロセスで保存済みのボリュームだけを読み、元と各コピーの長さ、内容、削除を検証する。読取専用モードの操作制限を維持したまま、ID と更新時刻は作成側で検証する。

### CopyFile2 の構造体と権限（2027-01-01）

- 日本語版 Windows 11 26H2 向けに [CopyFile2](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-copyfile2)（2022-01-31）、[拡張引数](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-copyfile2_extended_parameters)、[通知構造体](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-copyfile2_message)（2021-04-02）、[種別](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ne-winbase-copyfile2_message_type)（2024-02-22）と[戻り値](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nc-winbase-pcopyfile2_progress_routine)（2021-10-13）を確認。
- [実行側](../src/copyprogress.h) で 32 バイトの引数を検査し、通知ごとにゲストのスタックに 80 バイトを確保してフィールドを配置。ストリーム番号は 1、チャンク番号は 0 から。転送前後で異なる共用体とコンテキストを渡し、実際の転送は [仲介側](../src/diskcopy.h) のハンドルで行う。開始時にコピー先のアクセス制御リストを維持することを決め、途中の要求では変更させない。呼出側には HRESULT を返す。
- 通常ファイルの単一ストリーム、既存拒否、取消、途中保存、通知停止が範囲。再開、疎ファイル、ポーリング、エラー時の通知、Windows 固有の通知粒度は未対応。一時停止には再開記録が必要なため未対応の HRESULT を返し、未完了のコピーを取り消す。

### 拡張指定によるファイル作成と同じボリューム内の移動（2027-01-01）

- 日本語版 Windows 11 26H2 向けに [CreateFile2](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfile2)、[CREATEFILE2_EXTENDED_PARAMETERS](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-createfile2_extended_parameters)、[MoveFileWithProgressW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilewithprogressw)、[A 版](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilewithprogressa)、[MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw) を確認。
- [実行側](../src/files.h) は 32 バイトの引数の属性、開き方、セキュリティの指定を別々に検査してから通常のファイル処理に渡す。継承可能なハンドルの指定に対応し、テンプレートと未対応の設定は作成前に拒否する。[仲介側](../src/session.h) は新規の通常ファイルに読み取り専用、隠し、システムの各属性を反映する。
- 移動は同じ私有ボリューム内の名前変更。データの転送がないので進捗を生成しない。COPY_ALLOWED だけでは上書きを許さず、REPLACE_EXISTING を別に判定。WRITE_THROUGH 指定では既存の応答前保存を使う。複数ボリューム間の移動、再起動時の操作予約、ホストの永続媒体の耐障害性は未検証。

### 標準フォントの整数 ABC 幅（2027-01-01）

[GetCharABCWidthsW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharabcwidthsw) と [GetCharABCWidthsFloatW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getcharabcwidthsfloatw)（2023-02-09）は整数版を TrueType に限定して説明している。一方、補助 Windows Server 2025 では [TEXTMETRICW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/ns-wingdi-textmetricw) の TMPF_TRUETYPE が 0 の既定の書体でも整数版の A/W が成功した。日本語版 Windows 11 26H2 での照合を残し、暫定的に自作の IB16 でも整数の測定結果を返す。TrueType フラグは付けない。インクを持つ列を求め、A/B/C の各値を整数または単精度で書き込む。欠字は既定の字形で扱い、文字範囲の検証が終わるまで出力には触れない。フォントの置換、TrueType ラスタライズ、負のサイドベアリングは未対応。

### 一時ファイルを閉じたときの削除（2027-01-01）

- 日本語版 Windows 11 26H2 向けに [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)、[FILE_DISPOSITION_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_disposition_info)（2024-02-22）、[ZwCreateFile](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwcreatefile)、Microsoft の[ファイルとファイルオブジェクトの寿命の説明](https://devblogs.microsoft.com/oldnewthing/20160108-00/?p=92821)（2016-01-08）を確認。
- CreateFileA/W と CreateFile2 で FILE_FLAG_DELETE_ON_CLOSE は DELETE を要求する。NtCreateFile と NtOpenFile で FILE_DELETE_ON_CLOSE を指定する場合は呼出側の DELETE 指定も検査する。通常の共有・アクセス権の検査を通す。[仲介側](../src/session.h) は複製と継承で共有するファイルのカーソルに削除指定を保持し、その最後のハンドルを閉じた時点で削除待ちにする。別に開いてあったハンドルは有効なままで、新規のオープンは拒否。最後の参照がなくなれば容量を解放する。
- ハンドルは再起動を越えないので、削除指定が有効なファイルを保存データ、ID、ACL の全列から除外。既存の別のファイルへの削除指定の引継ぎはしない。メモリマップと削除指定の併用、フォルダー、共有名・デバイスに対する削除指定には非対応。実 Windows でのエラー優先順位とマッピングの挙動は未確認。

### 自動削除と再起動時の文書（2027-01-01）

[書き手](../tests/temphold) は複製したハンドルを持つファイルを改名し、[別の読み手](../tests/temppeer) が開いたまま複製を閉じる。読み手は削除待ちと新規オープン拒否を確認し、既存のハンドルで読み出して別の文書に追記する。8 回終わると書き手が別の一時ファイルを開き FlushFileBuffers 後に合図し、標準入力を待つ。試験側はこの時点のボリュームを複製してから処理を再開する。読み手が一時ファイルを開けることを確認し、書き手はハンドルを残したまま終了する。[独立した検査用 PE](../tests/tempcheck) は保存途中の複製と終了後の原本をそれぞれ別プロセスで読み、一時ファイルが存在せず日誌が復元できることを確かめる。電源断中の媒体障害は模擬していない。

### コピー失敗時の通知（2027-01-01）

- 日本語版 Windows 11 26H2 向けに [COPYFILE2_COPY_PHASE](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ne-winbase-copyfile2_copy_phase)（2024-02-22）、[COPYFILE2_MESSAGE.Error](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-copyfile2_message)（2021-04-02）と補助環境の実測を参照。準備エラーでは、コピー元・先のどちらの段階かを仲介側で区別し、ゲストに HRESULT を通知する。ハンドルを取得できなかったファイルの長さは伝えない。転送開始後に失敗した場合は直前の完了量を使用。通知内で別の API が最後のエラーを変更しても元の HRESULT を返す。
- 明示的な取消時にもストリームの完了を通知する。事前の取消指定で通知先がある場合は開始を通知し、新規のコピー先を取り除く。既存のコピー先はこの要求で切り詰めない。未転送領域の確保時期、停止後のファイル、チャンクサイズは [copystart](../tests/copystart) で比較する。割り込み可能な非同期コピーやサーバー間転送は対象外。

### 拡張削除指定と同名ファイル（2027-01-01）

[日本語版 Windows 11 のリリース情報](https://learn.microsoft.com/ja-jp/windows/release-health/windows11-release-information) で一般提供の 26H2、26300.10253（KB5143899）を再確認。[MS-FSA FileDispositionInformationEx](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fsa/4c26c8cb-5a8f-4339-a372-b315c4974131)（2025-09-09）、[WDK の削除フラグ](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_disposition_information_ex)（2024-02-22）、[Win32 情報クラス](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ne-minwinbase-file_info_by_handle_class) と [NT 情報クラス](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/ne-wdm-_file_information_class) を参照。

- SetFileInformationByHandle のクラス 21 と NtSetInformationFile の 64 は 4 バイトの指定を検査。DELETE を要求し、読み取り専用を無視する指定には属性の書き込み権限も要求する。実行イメージとマップ中のファイルは保護する。
- 通常は全参照の終了まで名前を保持。POSIX 指定では削除を指定したファイルオブジェクトの最後の複製を閉じた段階で名前を解放し、残る読み手の ID、バイト列、容量を保持する。世代の混同を防ぐため、削除待ちの取消で指定元の情報も消す。フォルダー、ON_CLOSE 指定の変更、既存の自動削除との併用は未対応。

### 共有中のファイルの置き換え（2027-01-01）

[WDK FILE_RENAME_INFORMATION](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information)（2022-09-01）、[Win32 FILE_RENAME_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_rename_info)（2026-05-15）、[FILE_INFO_BY_HANDLE_CLASS](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ne-minwinbase-file_info_by_handle_class) を参照。Win32 の FileRenameInfoEx（22）は終端付き DOS パス、NT の FileRenameInformationEx（65）は長さ付きの名前を解釈し、仲介側でフラグと権限を再検査する。

- 置換、POSIX、読み取り専用無視の 3 ビットに対応。移動元の削除権、移動先の親の作成権と既存ファイルの削除権、読み取り専用を無視する場合は属性変更権も要求する。共有削除を拒む読み手、実行中のイメージ、マッピングは保護する。残りの拡張ビットとディレクトリ移動は未対応。
- POSIX 置換時は古いファイルを名前空間から外し、既存の読み手にはその ID とバイト列を残す。解放までの容量計上と削除通知は ReplaceFileW、拡張削除指定と共通。別の要求を受ける前に新しいファイルを同名で公開する。

### 未登録製品の管理状態を受け取る領域（2027-01-01）

[Windows Installer の MsiIsProductElevatedW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevatedw)（2023-02-09）と [A 版](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msiisproductelevateda) を参照。未登録時の BOOL の具体値は、同じ自作 PE を使った補助環境での観測を根拠にした。書式が正しい製品コードの照会が 1605 のときだけ 4 バイトをゼロにする。端末単位で登録済みの製品には従来どおり 1 を書く。照会では呼出元の権限を変更しない。登録の破損、引数エラー、個人単位の配布には今回の観測を適用しない。

### CopyFile2 の失敗時に通知する内容（2027-01-01）

[COPYFILE2_MESSAGE の Error 共用体](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-copyfile2_message)（2021-04-02）と [COPYFILE2_COPY_PHASE](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ne-winbase-copyfile2_copy_phase) の準備・読取段階を参照。複数の失敗条件がある場合に備え、仲介側ではコピー元ファイルのアクセス権、共有、ロック範囲を先に検査する。コピー元のオープン拒否では長さもハンドルも渡さない。

コピー元を開けた後、コピー先の準備に失敗した場合は仮のハンドルを閉じ、ストリーム番号 1 とコピー元の長さを返す。長さ 0 のストリームも区別する。コピー先の変更や進行中ハンドルの発行は行わない。単一の通常データストリームが対象。代替データストリームは未対応。

### コピー開始時のファイル長と停止時のデータ（2027-01-01）

[LPPROGRESS_ROUTINE](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nc-winbase-lpprogress_routine)（2024-02-22）、[PCOPYFILE2_PROGRESS_ROUTINE](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nc-winbase-pcopyfile2_progress_routine)（2021-10-13）を参照。部分コピーを残す STOP と取り消す CANCEL を区別。開始時点での長さ、ゼロ埋め、最後の転送済みチャンクを拒否した後にファイルが消える挙動は補助 Windows の 4,111・8,193 バイトでの観測に基づく。再開情報を使う PAUSE は未対応。

- ボリューム容量、権限、共有を確認した後、最初の通知までにコピー先を最終長にする。置換前に存在した範囲も含めて初期化し、書き込み位置は先頭のままにする。進行中は同じ長さでも更新番号を検査する。
- 転送通知は 64 KiB を単位とした。この値は本実装の選択。4 KiB ごとの仲介要求、ハンドル・ロック・残量の検査、IPC 上限は維持する。転送途中の停止時は書き込み済みの先頭部分と未転送部分のゼロを保存する。より大きいファイルに対する Windows の通知単位は [copystride](../tests/copystride) で別に観測する。

### 名前変更の既存ファイルとエラー値（2027-01-01）

[WDK FILE_RENAME_INFORMATION](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information)（2022-09-01）と自作試験を参照。既存のハンドルが削除を共有していても、通常の置換では既存ファイルを取り除けない。この場合の失敗を補助 Windows の観測に合わせて Win32 の 5、NT の 0xc0000022 に変更した。削除を共有しないハンドル、マッピング、実行中イメージは別に拒否する。POSIX 指定でもこれらを迂回させない。共有を拒んだ場合の Windows の具体的な値は追加試験で区別する。

### 前面切替の時間制限とマウス入力（2027-01-01）

[WM_MOUSEACTIVATE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mouseactivate)（2025-07-14）の 4 戻り値と [SetForegroundWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow)（2025-10-06）を参照。ウィンドウの前面への切替は拒否され得る。表示仲介側は 100 ms 限定かつ 1 回限りの押下による切替許可を維持する。処理に時間がかかり仲介側が切替を拒否しても、元の受け手が生存し、クライアント領域で MA_ACTIVATE を返した場合は押下を届ける。ANDEAT は引き続き破棄する。別の宛先、枠の操作、破棄された窓、通信失敗へ適用しない。100 ms は独自の制限であり Windows の規定時間ではない。

### ファイルを閉じた時点での名前の解放（2027-01-01）

[MS-FSCC 2.4.12](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fscc/2e860264-018a-47b3-8555-565a13b35a45)（2025-11-21）、[MS-FSA](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fsa/4c26c8cb-5a8f-4339-a372-b315c4974131)（2025-09-09）、[WDK](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_disposition_information_ex)（2024-02-22）を参照。FILE_DISPOSITION_ON_CLOSE は自動削除付きで開いたファイルオブジェクトごとに管理する。複製は状態を共有する。POSIX 指定ならその最後の複製を閉じた時に名前を外し、別に開いた旧データと使用量を保持する。通常の開き方には 50 を返す。削除権限・属性・マッピング・保護された保存領域の検査は維持。既に別の削除要求が保留中の場合は切替を拒否する。

FSCC の指定に沿って POSIX ビットの切替として扱う。DELETE ビットがない場合も含め、実ファイルシステムでの結果を記録する試験を分けた。参照結果が出るまで Windows と一致したとは扱わない。

### 通常ボリューム内の進捗通知（2027-01-01）

[CopyFile2 のコールバック](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nc-winbase-pcopyfile2_progress_routine)（2021-10-13）には固定のバイト数の保証がない。補助 Windows Server 2025 の観測に合わせ、先の 64 KiB という通知単位を変更した。通常ボリュームは最大 1 MiB で原本と同じ長さのコピー先を先に確保する。両方を格納できる最大のストリーム 512 KiB までを 1 回にまとめる。仲介側の転送・ロック・変更検出と課金は従来どおり 4 KiB ごと。開始前 STOP、最終転送後の STOP、CANCEL ともに副作用を検査する。大容量、ネットワークドライブ、別のファイルシステムでの単位は未確定。

### 登録済みサービスのアクセス許可の照会（2027-01-01）

[QueryServiceObjectSecurity](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryserviceobjectsecurity)（2021-10-13）と [MS-SCMR RQueryServiceObjectSecurity](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-scmr/7f339950-ce73-4782-9e10-4e1c5924594e)（2020-10-30）を参照。独自 MSI が明示的に設定した DACL を対象とする。管理側のアプリが READ_CONTROL で開くときにそのサービスの ACL を評価する。照会時にも仲介側でハンドルの種類、所有プロセス、世代、権限と要求長を検証する。返すのは自己相対形式のヘッダーと DACL の複製だけ。サイズ不足では必要バイト数と 122 を返し、出力領域は変更しない。

監査情報の取得、書換え、所有者・グループ・整合性ラベル、SCM 自体や既定のアクセス許可の合成は対象外。インストーラーの照会権限と `--inspect-state` の許可操作は拡大しない。

### 開いたままの置換先の共有モード（2027-01-01）

[FILE_RENAME_INFORMATION](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_file_rename_information)（2022-09-01）と追加の補助 Windows 観測を反映。ハンドルで通常の置換を要求した場合、既存ファイルに開いたハンドルがあれば共有モードにかかわらずアクセス拒否。POSIX 指定の置換時だけ、削除の共有を別途検査し許されない場合は共有違反とする。いずれの失敗でも既存の名前、参照先、ハンドルの状態を保持する。パスによる MoveFileEx は別の試験で観測する。

### 自動削除の解除（2027-01-01）

[WDK の FILE_DISPOSITION_ON_CLOSE](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_file_disposition_information_ex)（2024-02-22）と補助 Windows の観測で前の扱いを訂正した。DELETE を付けない 8 と 10 は自動削除を解除する。POSIX を選んでいた場合にも残る。既に解除済みなら参照数を再び減らさない。削除権限を確認し、複製間で共有する指定と保存対象を同時に更新する。独立に開いた別の自動削除はそのまま残す。DELETE を付けて 9 や 11 を指定できるのは対象が自動削除付きの場合である。別途削除保留中のファイルや切離し済みの名前は復元しない。

### サービス名とハンドルで同じ DACL を読む（2027-01-01）

[SE_OBJECT_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/accctrl/ne-accctrl-se_object_type)（2021-06-02）、[GetSecurityInfo](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo)（2021-10-13）、[GetNamedSecurityInfoW](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getnamedsecurityinfow) と [A](https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getnamedsecurityinfoa)（2023-02-09）を参照。SE_SERVICE の名前から同一セッションの SCM に接続し、READ_CONTROL で対象を開く。仲介側で名前の一致を確認してからそのレコードの DACL を評価する。手元のハンドルを使う場合も QueryServiceObjectSecurity と同じ照会を通す。内部で取得したハンドルは照会の成否にかかわらず解放する。

結果は LocalFree で解放する記述子の複製。DACL のポインターはその中を指す。サービスは明示された DACL の読取りに限定する。書換え、監査情報、リモート SCM は扱わない。A 版の SE_FILE_OBJECT は既存のパス変換と同じ処理を通す。

### x87 の整数丸めと ARM64 の対応試験（2027-01-01）

[Intel SDM Vol.2A 253666-093 `3-372 FRNDINT`](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=490) と [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) を参照。D9 FC は ST(0) を丸めてその位置に残す。x87 の丸め方向を使い、精度制御や MXCSR による二重丸めを避ける。整数部分がすでに 64 ビット以上あるときは変換不要。仮数から捨てたビットと絶対値の増分で精度例外と C1 を求め、符号付きゼロを保持する。例外はマスク済みの範囲。

ゲストは x64 で制御語を一時的に変更し、ARM64 では FRINTN/M/P/Z の順で同じ数列を処理する。出力は binary64 の上位 32 ビット。下位が 0 であることを毎回 PE 内で検査する。

### x87 の分類と定数ロード（2027-01-01）

Intel SDM Vol.2A 253666-093 の [FXAM 3-405](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=523) と [Load Constant 3-354](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=472) を参照。FXAM は空のレジスターでも保存されている符号を C1 に反映する。例外を起こす通常のスタック読取りを通さず、占有ビットと生の 80 ビットから C3/C2/C0 を決める。

D9 E8〜EE の定数では、正確な 1 と 0 を除き、下側の仮数と RC から上側にするかを判断する。通常の演算に使う PC への丸め、精度例外と C1 の更新を避ける。値は固定小数点で ln 2 = 2 atanh(1/3)、ln 10 = 3 ln 2 + 2 atanh(1/9)、π = 16 atan(1/5) − 4 atan(1/239) を奇数次の級数で評価し、160 と 320 ビットで切捨て・最近値が一致することを確認した。最後に実命令で丸め方向ごとに照合した。

### パスで指定した移動先を開いたままにした場合（2027-01-01）

[MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)、[MoveFileExA](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexa)、[MoveFileWithProgressW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefilewithprogressw)（各 ms.date 2018-12-05）の既存ファイルの置換を自作 PE で比較した。移動元の削除共有違反は 32 のまま。別の移動先が開かれている状態で置換を要求すると、削除を共有している場合も 5 にする。マッピングだけの場合、コピー、同じファイルを指す 2 つのパスは従来の判定を保った。失敗は名前変更、永続化と通知より先に確定する。

同じファイルへの移動は別の自作 moveidentity で観測する。大文字への変更の有無、置換フラグ、読取り中の共有方法や読取専用属性を変えて、結果・ID の維持・最終パスの末尾 8 文字の先頭・内容を照合する。

### 拡張精度の平方根（2027-01-01）

[Intel SDM Vol.2A 253666-093 FSQRT 3-384](https://cdrdv2-public.intel.com/929353/253666-093-sdm-vol-2a.pdf#page=502) と [Arm Neon Intrinsics Reference ad4d77f](https://arm-software.github.io/acle/neon_intrinsics/advsimd.html) を参照。x87 の D9 FA に既存の整数平方根を共用した。被開数の最上位を指数の偶奇に合わせて 126 または 127 ビット目に置く。64 ビットの整数根 r に対し、(r+0.5)² は r²+r+0.25。したがって余りが r を超えるかと 0 かを残せば、仮数の下に 2 ビット付けるだけで 24、53、64 ビットへの丸めを 1 回で行える。負のゼロは保存する。負の数、非対応の符号化、NaN、非正規数の扱いは状態語も含めて検査する。マスクされない浮動小数点例外は未対応。

### 同じ名前への移動と表記変更の通知（2027-01-01）

[MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)、[ReadDirectoryChangesW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw)、[FILE_NOTIFY_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-file_notify_information)（各 ms.date 2018-12-05）と自作試験の観測に基づく。パス指定の移動では移動元へのアクセスと共有の検査後に移動先の実体を確認する。同一ファイルで表記も変わらなければ、置換フラグや読取専用属性を理由に拒否しない。時間や保存状態に触れず、通知も発行しない。コピーや別ファイルへの置換は従来の検査を通す。

大文字・小文字だけを変更するときは削除通知の後に変更前後の組を送る。詳細は後述の改名通知の訂正を参照。ドライブ間移動、ハードリンクとジャンクションの同一性は対象外。

### Windows Installer の UI とソース一覧のエクスポート（2027-01-01）

[GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress)（2024-02-06）と [MsiSetExternalUIRecord](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluirecord)（2021-10-13）を参照。疎なエクスポート表では番号から非 NULL の値が返っても関数の存在は確定しない。自作試験で公開名との一致を調べて対応する番号だけを記録する。実装と対応が未確認の項目は未登録のままにする。

### 大文字・小文字だけの改名も通知を 2 回に分ける（2027-01-01）

[FILE_NOTIFY_INFORMATION](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-file_notify_information)（2024-02-22）の分類と既存の Windows 参照値を照合した。63782d8d の時点で、同じ実体を指していれば削除通知が不要と判断したのは誤りだった。名前ごとの通知とファイルの実体の寿命は異なる。fdcase は初回の通知だけ、fecase は続けて受け取った結果も検査する。両方を `tests/native-entrypoints --paths` に加えた。

### Windows Installer の外部 UI（2027-01-01）

Windows Installer 5.0 の [MsiSetExternalUIRecord](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluirecord)、[レコード受信関数](https://learn.microsoft.com/en-us/windows/win32/api/msi/nc-msi-installui_handler_record)、[MsiSetExternalUIA](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisetexternaluia)、[MsiProcessMessage](https://learn.microsoft.com/en-us/windows/win32/api/msiquery/nf-msiquery-msiprocessmessage) を参照。レコードと文字列のフィルターを分け、前者が 0 を返したときだけ後者に進む。日本語 ANSI には既存の CP932 変換を使う。現在はエラー、警告、ユーザー、情報の 4 種に限定する。

受信側が項目を変更しても、元のレコードやその後の文字列を壊さないよう、一時ハンドルにコピーする。ローカルのバイト列は別に確保し、読み取り専用の媒体はカーソルを分ける。受信中の再入と一時ハンドルの解放を制限し、受信後は元のハンドルとセッションを再確認する。カスタムアクションからのレコード受信登録は未対応。外部 UI の有効時に実行を制限していた構成操作には同じ制限を適用する。

### 導入元の照会（2027-01-01）

Windows Installer 5.0 の [MsiSourceListGetInfoW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistgetinfow) と [MsiSourceListEnumSourcesW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistenumsourcesw) を A/W の共通処理にした。セッションのブローカーから現在の製品登録を取得し、製品コード、マシン単位の登録と SID を照合する。登録できる導入元は読み取り専用媒体のルート `D:\Package.msi` だけなので、登録の照合後に限りその名前・位置と種類 m を返す。元の媒体にアクセスしない。ネットワークと URL の登録件数は 0。将来別の供給元を認める場合は種類とパスを登録時に永続化する必要がある。パッチ、利用者別の SID 照会、登録の書換えは未対応。

### キャッシュされたインストールディスク（2027-01-01）

Windows Installer 5.0 の [MsiSourceListEnumMediaDisksW](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistenummediadisksw)、[Media 表](https://learn.microsoft.com/en-us/windows/win32/msi/media-table)、[DiskPrompt プロパティ](https://learn.microsoft.com/en-us/windows/win32/msi/diskprompt) に基づく。既存のインストール処理が受け入れる 1 枚構成に限定する。導入元の原本を取り外した後も、同じ領域の不変のデータベースを読み、Media の表示文と Property のテンプレートを区別する。

毎回データベースを開くと反復試験で IPC の上限に達した。上限は維持し、製品コードとパッケージコードの照合を部品の検索と共通化した。両コードの一致を確認後、ワーカーにディスク情報を 4 KiB 以下で保持する。ブローカーには毎回登録を照会し、ハンドルや解放済みの文字列は保持しない。ボリューム名 32、表示文 64、テンプレート 1024 UTF-16 単位を超えるデータは未対応。複数枚、媒体交換、未確認の外部媒体は扱わない。

### オフライン導入状態の照会範囲（2027-01-01）

[検査コマンド](../tools/tailscale-status) で作成時と同じ `--package-mib` を指定できるようにした。容量と利用者・セッションの組み合わせを暗黙に変更しない。`--with-ui` は GUI のファイルを検査に追加する。両 ISA の読み手とすべてのファイルで製品登録数とサービスの報告が一致し、各ファイルの状態も一致したときだけ標準出力にまとめて報告する。

### IP Helper の初回通知と解除（2027-01-01）

Windows 11 向けの [NotifyIpInterfaceChange](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyipinterfacechange)、[NotifyRouteChange2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyroutechange2)、[NotifyUnicastIpAddressChange](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyunicastipaddresschange)、[MIB_NOTIFICATION_TYPE](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ne-netioapi-mib_notification_type)、[CancelMibChangeNotify2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-cancelmibchangenotify2) の公開仕様を参照。種類、アドレスファミリー、64 ビットの呼出元情報とゲストの関数を登録する。初回通知は依頼された場合だけゲストの既存スレッドプールで実行し、行は NULL、種類は 3。仮想ループバックは固定で、稼働中の構成変更や外部インターフェースは対象外。

解除時には未割当の通知を取り除き、実行中なら完了まで待つ。同じ通知内からの自己待機は 1131。古いハンドルで次の登録を取り消さないようにプロセス別の連番を使う。スロットは既存のプール 16 件の範囲を共有し、番号が一巡する前に新規登録を拒否する。

### ボリュームの保存と再読込（2027-01-01）

従来のパッケージ用 CRC-32 更新をセッションの状態スロットでも使う。16 バイトごとの表は合計 16 KiB。未作成時の 1024 バイト未満の断片にはビット単位の更新を残す。チェック値の欄（先頭から 20～23 バイト目、0 起点）を分割して渡したときも 0 とみなす。形式、ページ位置と通番の扱い、検査の回数は維持する。破損検出用で、利用者の認証には使わない。

`tools/state-profile --compare build/before` は新旧で相互に読み書きしてから実行順を交替させて計測する。A は新規書込、B は別 ISA から再読込して縮小と複製、C は元の ISA で再度開いて削除と再拡張を検証する。状態ファイルの初期作成と検査側の出力比較は計時に含めない。

### 未登録製品のディスク情報のエラー順（2027-01-01）

Windows Installer 5.0 の [MsiSourceListEnumMediaDisksA](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistenummediadisksa) と [W](https://learn.microsoft.com/en-us/windows/win32/api/msi/nf-msi-msisourcelistenummediadisksw) は出力バッファがあるときに長さの指定を要求する。未登録と引数不備が重なったときの優先順は [Windows Server 2025 x64 の実測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53173584115/job/164661000988) も参照。A は製品の照会を先に、W は長さの検査を先に行う。失敗時にディスク番号、各長さ、文字列を変更しない。登録済みでは両方とも長さを要求する。未登録の両出力について長さの有無を入れ替える追加試験で優先順を個別に記録する。

### 非整列のリトルエンディアン読み書き（2027-01-01）

Linux x86-64 と AArch64 では `src/linux.h` でリトルエンディアンをビルド時に確認している。`-Os` で 8 バイトの組み立てが 1 バイトずつのループとして残ることを確認し、2、4、8 バイトとコンパイル時に決まる場合だけ `__builtin_memcpy_inline` で指定幅を転送する。未整列ポインターを整数ポインターに変換しない。可変幅と末尾は従来どおりバイト単位で扱う。ゲストのアドレス検査とレイアウトは変えない。

Clang 18 系の [組み込み関数の仕様](https://releases.llvm.org/18.1.8/tools/clang/docs/LanguageExtensions.html)、[MS-MCI 2](https://learn.microsoft.com/en-us/openspecs/exchange_server_protocols/ms-mci/3048c471-f739-4d30-bcb3-a962cfe84a69)、[RFC 1951 第 3.2 節](https://www.rfc-editor.org/rfc/rfc1951.html#section-3.2) を参照。展開器は最後の 8 バイト未満の領域を読み越さず、ビット数の確認と辞書の更新条件を維持する。

### IP Helper の初回通知を登録元に返す（2027-01-01）

[NotifyIpInterfaceChange](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyipinterfacechange)、[NotifyRouteChange2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyroutechange2)、[NotifyUnicastIpAddressChange](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyunicastipaddresschange) の初回通知は登録の確認。初版は非同期の変更通知と同じスレッドを想定したが、[Windows Server 2025 x64 の実測](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53175052655/job/164665650470) ではすべて登録元と同じスレッドで、両方のアドレスファミリーをまとめて指定すると 2 回だった。これを受けて登録元のゲストスレッドで、通常の命令実行ループから順に呼び出すよう変更した。引数と戻り先は Win64 の ABI 別に設定し、復帰時は発行したスレッド、スタック、入れ子、APC の深さを検査する。

[解除の制約](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-cancelmibchangenotify2) に従い、別スレッドの解除は実行中のコールバックが戻るまで待機する。自分または外側の通知を同じスレッドから解除する場合はデッドロック回避のため独自に 1131 を返す。通知中の ExitThread は診断して停止。既存の 16 枠、セッション内の固定ループバックという範囲は維持した。登録途中でハンドルが見える時点は `iporder` で追加比較する。

### ディスク情報で先に確認する長さの訂正（2027-01-01）

前回は A と W で省略する長さが異なる 2 例を版の違いと解釈した。[追加した 8 通り](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53177145917/job/164672274421) で A と W の差がないことを確認した。表示文のバッファだけ指定して長さを省略すると両方とも先に 87。ボリューム名の長さだけを省略したときは未登録の 1605 が先だった。登録済みでは引き続き両バッファの長さを検査する。

### 仮想 UDP 待受の一覧（2027-01-01）

Windows 11 向け [GetExtendedUdpTable](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getextendedudptable)、[IPv4 の所有者つき行](https://learn.microsoft.com/en-us/windows/win32/api/udpmib/ns-udpmib-mib_udprow_owner_pid)、[IPv6 の所有者つき行](https://learn.microsoft.com/en-us/windows/win32/api/udpmib/ns-udpmib-mib_udp6row_owner_pid) を参照。従来の UDP 統計と同じセッション内の表から BASIC と OWNER_PID を生成する。アドレス、スコープ、ポートの数値順を維持し、ポートをネットワークバイト順に変換する。短い出力では必要量だけを書き直し、次の呼び出しで表が増えていれば再び不足を返す。

ブローカーは要求元のチャネルから所有を判断し、行に自分のものかどうかの 1 ビットだけを加える。ワーカーは自プロセスの行でのみ自分の固定ゲスト PID を記入する。同じセッションでも他のプロセスの所有者は情報なしの 0 とする。所有者を取得できる Windows とは差がある。モジュール情報の表はエラー 50。ホストの PID、ソケットや外部ネットワークの照会経路を追加していない。

### 重なった付箋の再描画（2027-01-01）

MS-RDPBCGR 63.0 [2.2.11.2.1 TS_REFRESH_RECT_PDU](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/fe04a39d-dc10-489f-bea7-08dad5538547)。付箋を重ねた直後の差分画面を検証してから、1024 × 432 全体を再要求する。ビットマップの全行、同じゲスト画面のハッシュと接続中の操作帯を照合するまで次の入力は送らない。失敗時には接続段階、試験の手順番号、直前の一致画面、再描画中かどうか、受信した更新パケット数を残す。キー、画像、接続先や接続コードは記録しない。待機条件と制限時間は従来通り。

### 初回通知中のハンドル書き込み順（2027-01-01）

前述の IP Helper の初回通知の扱いを訂正。[Windows Server 2025 x64 の iporder](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53180936063/job/164684274551) では、3 API と 3 アドレスファミリーすべてで、最後の初回通知まで出力欄に呼び出し前の値が残った。初回通知という位置づけは [NotifyRouteChange2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/nf-netioapi-notifyroutechange2) 等を参照し、出力順は今回の実測として扱う。

出力欄の書き込み権限は最初に検査し、アドレスだけをゲストスレッドの通知フレームに保持。書き込み直前に再検査し、最終通知後に登録を公開する。このため登録途中の新しい値を使って解除する待機と独自の 1131 は廃止。先に登録した別の通知は引き続き解除できる。非同期の経路変更とその実行中の解除は未実装。

### UDP 表の所有者とサイズ照会（2027-01-01）

[GetExtendedUdpTable](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getextendedudptable) の OWNER_PID で、同じセッションの別プロセスが所有する仮想ソケットも識別する。仲介側が保持するエンドポイントの所有スロットから、デスクトップで使っている同じ Windows 用 PID を生成する。ホスト PID、ソケット識別子、ペイロードを渡さない。所有者を要求から指定する経路は設けない。基本表の内部転送にも PID を載せない。PID はソート時にアドレスとポートに追随する。

[Windows Server 2025 x64 の 20 ケース](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/53182193435/job/164688240162) に合わせ、無効なファミリーは DWORD 全体で判定して 87。予約値は仕様上 0。出力先が NULL で予約値 1 のサイズ照会には観測した 122 を返し、通常の出力で非ゼロなら拒否を維持する。モジュール情報は未対応。

### 大きなサービスを同梱した自作 MSI の起動（2027-01-01）

[tools/large-exe](../tools/large-exe) を通常の試験にも使う。初期スタックのソフト上限を子で最大 1024 KiB に絞り、既存の低い上限は上げない。アドレス空間 32 MiB と各プロセスの CPU 上限は変更しない。`tests/install-coupled --measure` の計測対象は従来通りランタイム単体の起動から終了までとし、その呼び出しだけ同じ上限をサブシェル内で設定する。親の設定が変わっていないことを呼び出しごとに確認する。

### Mini FAT の読み取り転送（2027-01-01）

[MS-CFB 2.4](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/c5d235f7-b73c-4ec5-bf8d-5c08306cd023) と [2.2](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/05060311-bfce-4b12-874d-71fd4ce63aea) のメジャー版 3 と 4 を参照した。ミニセクターの番号は 4 バイトずつ検査する。連続するデータをまとめて節約した転送と、すでに取得済みの番号の分だけ、同じ Mini FAT セクター内の後続番号をまとめて取得する。1 回最大 32 バイトで、最後のミニセクターの番号まで。内容の先読みには使わず、各カーソルにのみ保持する。

取得済みでも 1 リンクあたり 1 回と 4 バイトを必ず課金する。論理上限の 2048 回、サイズと回数の合計 49152 を変更しない。実際の転送量と転送回数の合計は論理課金を超えない。I/O エラー時は中途の値を利用せず、循環、セクターの重複、末尾も引き続き検査する。

### 大容量の保存と DLL の命令枠（2027-01-01）

小さい DLL の試験では、命令枠を使い切る前にファイルやサービスを公開してしまう実装を区別できない。`tests/install-coupled --measure --cache-slices` では既存の自作 164 MiB MSI の構成に、命令枠をまたぐ自作 DLL（`tests/msislice`）を組み合わせた。2 枠では上限の診断、開始前後の領域全体の SHA-256 一致、書き込み段階への未到達を確認する。8 枠では 3 枠以上を実際に消費し、キャッシュ全体の照合、別 ISA による製品とサービスの再照会まで検査する。固定の実行時間を合格条件には使わない。

### 有限待機の起点（2027-01-01）

Win32 の [単一](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobjectex)・[複数](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjectsex)オブジェクトの待機、[SignalObjectAndWait](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-signalobjectandwait)、[GetOverlappedResultEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getoverlappedresultex) のミリ秒指定に対応する。対象は Windows 11 の x64 と ARM64。応答の遅れで待機時間が延びるのを抑えるため、仲介側が待機集合を登録した直後に単調時計を読み、同じ応答の未使用 2 語で期限を返す。従来の時刻要求 1 回分の予算は引き続き消費する。

即時成立、ポーリング、無期限、APC による中断、失敗では時計を読まない。既に期限を持つ NT とメッセージ待機は独自の期限を維持。ほかのプロセスとの原子性や実時間の保証は加えない。

### 試験計測の終了状態（2027-01-01）

Linux man-pages 6.20 の [wait](https://man7.org/linux/man-pages/man2/wait.2.html)、[wait4](https://man7.org/linux/man-pages/man2/wait4.2.html)、[getrusage](https://man7.org/linux/man-pages/man2/getrusage.2.html) を参照。`tests/measure.c` は子の通常終了と信号終了を区別する。信号終了では計測器の終了値 254 を維持し、標準エラーに信号番号、経過時間、最大 RSS、CPU 時間を項目名付きで出力する。通常の計測結果 3 列と混同しない。信号の送り元や発生原因は特定しない。

### 隔離された導入処理の期限付きポーリング（2027-01-02）

承認済み大型イメージを扱うインストーラーだけに、仲介が書込み、実行側が読み取る共有ページを1枚用意する。ほかの実行側では解除し、展開担当には渡さない。実行側の書込み権限への変更は既存の seccomp で拒否する。期限を保持するのは仲介であり、実行側にホストの時計や待機オブジェクトを公開しない。

非ブロッキングの空の応答について、要求元のクライアントとほかのサービスが停止しており、外部 I/O やタイマーから通知が発生しない既存の条件を満たす場合だけ、一時的な再利用を許す。対象は待機セット、完了ポート、期限待ちと無期限の制御待ち。ID、絶対期限、件数、実行可能スレッド、キューを全件比較し、最大7回の通常のスケジューリング後に再照会する。別の操作、期限、通知、隔離条件の変更、接続終了で無効にする。空の状態だけを再利用し、成功・タイムアウト・APC の結果は必ず従来の仲介が返す。命令数、プロセスごとのCPU・アドレス空間上限、Windowsの期限登録は維持する。

[WaitForSingleObjectEx](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobjectex) と Linux man-pages オンライン版の [ppoll](https://man7.org/linux/man-pages/man2/poll.2.html)、[mprotect](https://man7.org/linux/man-pages/man2/mprotect.2.html) を同日確認。ppoll の待機期限に再利用の期限も加える。ホストによるスケジューリング遅延はあり得る。ゲストへタイムアウトを早く返す処理は加えない。ホストページが4 KiB以外の場合の実機検証は未実施。

### 待機形式の判定と導入時の交替（2027-01-02）

実際の導入では、空の待機照会に許可が出ていなかった。原因を形式、隔離条件、通知キュー、期限などの件数で分けて記録する。API名、ゲストのアドレス、データは出力しない。`WaitBatch` の `inherit` は圧縮した制御待機のマスクで、同じ union の `wait_ms` と重なる。後者の非ゼロを拒否していた判定を除き、圧縮・展開を通した制御待機と有限待機の組合せを自作の回帰試験にした。隔離条件を証明できない実行には引き続き再利用を許可しない。

命令枠を指定した専用インストーラーワーカーだけ、通常の交替間隔を512から4096命令にする。一般ワーカーと依頼主は512のまま。明示的な yield、ブロック、終了は直ちにスケジューラーへ渡す。全体の命令枠、32 MiBのアドレス空間、プロセスごとのCPU上限、仲介側の待機期限は変更しない。4096は本実装の効率のための選択で、Windowsの時間単位のクォンタムと同値という主張はしない。

対象のWindows 11に対し、Microsoft Learnの [Scheduling Priorities](https://learn.microsoft.com/en-us/windows/win32/procthread/scheduling-priorities)、[SwitchToThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-switchtothread)（2024-02-22更新）、[Sleep](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleep) を2027-01-02確認。実時間、全優先順位、マルチコアの実行順は未照合。`tests/localwait.c` は実パイプの応答数、制御待機を含む照会の全件、両ISAの文脈と交替間隔の対象範囲を検査する。

### FAT番号の再利用（2027-01-02）

[MS-CFB 13.0、2026-10-26](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/53989ce4-7b05-4f8d-829b-d08d6148375b) の [2.3 FAT Sectors](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-cfb/30e1013a-a0ff-4404-9ccf-d75d835ff404) を同日確認。通常の割当表にも、カーソルごとの32バイトの保持領域を追加する。先読みは同じFATセクター内と実ファイルの最後のセクター番号までに限る。内容のストリームは先読みしない。節約済みの転送だけを先読みの原資とし、各論理アクセスの1回と4バイトの課金、2048回と49152の予算、割当グラフの検査は維持する。

取得に失敗した範囲を有効な保持データにしない。自作の `tests/range.h` で512 / 4096バイトの非連続なFAT、終端、再利用時の予算不足、途中のI/O失敗と再取得を検査し、実転送量と回数の和が論理課金を超えないことも照合する。この局所的な読み取りの検査を媒体全体の完全性の証明にはしない。

### MSZIPの短い周期（2027-01-02）

[RFC 1951 version 1.3、1996-05、3.2.3と3.2.5](https://www.rfc-editor.org/rfc/rfc1951) を同日確認。DEFLATEの距離は、出力の重なりを含め、過去の同じ距離のバイトを順に複製する。距離2と4では、検査済みの2または4バイトだけから8バイトの周期を作り、残り長が8以上の場合に完全な8バイト単位で保存する。辞書から今回の出力へまたがる部分は従来の経路で先に処理し、端数は1バイトずつ複製する。出力境界、距離、長さの判定、入力と辞書の上限、失敗時の履歴の保持を変更しない。

`tests/mszip.c` は全長さ・距離符号の組合せ870件について、出力末尾を未マップ領域の直前に置く実行も加えた。前方の番兵と全バイトを検査する。保護領域の単位は64 KiBとし、対象とする4 / 16 / 64 KiBホストページの倍数にする。手元では4 KiBホストで実施し、他のページサイズの実機合格とはしない。`-Os`、`-O2`、`-O3`で通過した。

性能の任意測定 `--profile` は各パターン32000ブロック、正確には1000 MiBとする。短いCPUカウンターの粒度の影響を減らし、計測結果を普通の正しさの合格条件には使わない。[生の測定](mszip-20270102.tsv) とその限界は [結果](results.md) に保持する。外部圧縮ライブラリーや第三者の圧縮データは用いない。
