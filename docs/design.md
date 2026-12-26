# 実装判断と残課題

2026-12-26確認。開始時のmasterはMITのLICENSEのみで作業差分なし。特定のWindowsビルドを前提にするNT構造、例外、ローダー規約の確定前に、対象エディション、ビルド、更新リビジョンと必須アプリを確認する。比較対象のOSと提供環境を分離する。

## 境界

1. **ビルド**。Cのfreestanding構成を選択した。Rustのno_stdでも構成できるが、コンパイラ組込み関数とターゲット別配布部品の監査が増える。Goの標準構成ではGCとランタイムも配布範囲になる。Cはメモリ安全性を保証しないので、ゲストアドレスから直接ホストポインターを作らず、アクセスを検査し、プロセスとシステムコールも制限する。
2. **ローダー**。[PE/COFF、PE32+](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)の限定プロファイル。ファイル・イメージ各2 MiB以下、4 KiBの仮想ページ、512バイトのファイル整列、昇順のセクションと読取可能なページ、W+X拒否。希望ベースに配置し、ABSOLUTE・DIR64のブロックと対象を検査する。差分は0で、衝突時のリベースは未実装。最大2インポート記述子、名前解決、明示DLL 1本のコードエクスポートのみ。序数、転送、依存DLL連鎖、DllMain、TLS、例外ディレクトリ、署名、遅延ロード等の非対応形式は拒否。一般のPE検証器ではない。
3. **ABI**。[MSVC 17系 x64](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170)の整数引数はRCX/RDX/R8/R9と戻り先・32バイトのシャドウ領域後の第5〜7引数。[Windows ARM64](https://learn.microsoft.com/en-us/cpp/build/arm64-windows-abi-conventions?view=msvc-170)ではX0〜X6、リンクレジスターX30と16バイト整列のSP。仮想スタックは64 KiB。DWORDは32ビット、アドレスは64ビットのリトルエンディアン。Linuxのsyscall ABIと分離した。可変引数、浮動小数点、PEB/TEB、スタック伸長とアンワインドは未対応。
4. **CPU**。[Intel SDM Vol. 2、Intel 64](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) と [Arm DDI0602 A64](https://developer.arm.com/documentation/ddi0602/latest/) の整数命令の一部。x64はModR/M、SIB、RIP相対を解釈し、ARM64はSPとZRを区別する。減算の借りとCフラグの向きが逆。ホストのページサイズをゲストのページサイズに使わない。コードは非実行データとして読み、JITキャッシュを持たない。単一スレッドのためメモリ順序や原子性を検証できない。次は複数スレッドの順序試験、SIMD状態、例外の配送、4/16/64 KiBホストの実機試験、コード変更と命令キャッシュ同期を追加する。
5. **Win32とNTオブジェクト**。プロセスごとの標準ストリーム3個、閉鎖済みハンドル検出、単一スレッドの最終エラー。IATはホスト関数ポインターを持たず、解決済みのゲストゲートだけを許可する。[GetStdHandle](https://learn.microsoft.com/en-us/windows/console/getstdhandle)、[ReadFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-readfile)、[WriteFile](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile)、[ExitProcess](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-exitprocess) は同期I/Oと終了に限定。1要求最大256バイトに分割し、読取側のパイプ終端でFALSE、転送数0、エラー109。試験PEはReadFile失敗を終端として扱うため、他の読取エラーの識別は範囲外。[CloseHandle](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-closehandle)、[GetLastError](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-getlasterror)、SetLastErrorの最小実装もある。閉鎖はゲスト側スロット失効まで。ホストFDの即時閉鎖、複製、継承、全エラー経路の一致は未検証。Linux終了値は下位8ビット。診断の255は一般のゲスト終了値と衝突しうるため標準エラーも記録する。

## 実行方式の比較

同一ISAのネイティブ実行は例外、シグナル、直接syscall、ホストメモリへのアクセスとABI遷移を安全に仲介できるまで保留。異種ISA両方向とも小さな命令解釈器で始めた。命令単位の停止位置が分かり、実行可能なページ生成やキャッシュ無効化が不要な代わりに、計算量の多いアプリの性能は未知。動的変換は計測後に検討する。

| 方向 | 比較候補 | 採用前の課題 |
|---|---|---|
| AMD64 → AArch64ホスト | [FEX](https://github.com/FEX-Emu/FEX) のFEXCore | Linux向けエミュレーターからの分離、Windows ABIゲート、対象Arm拡張、JITの権限、保守版とサブモジュールの由来 |
| ARM64 → x86-64ホスト | [Dynarmicの公開フォーク](https://github.com/lioncash/dynarmic) | このフォークはアーカイブ済み。保守元、必要なx86拡張、コールバックと例外、コード生成・推移依存を未確認 |

いずれも候補調査のみ。監査済みの版はなく、ビルド・同梱なし。Wine、ReactOS、他プロジェクトのソース、抽出したWindows部品も取り込まない。

[ARM64EC](https://learn.microsoft.com/en-us/windows/arm/arm64ec) と [ARM64X](https://learn.microsoft.com/en-us/windows/arm/arm64x-pe) は専用の拒否試験を持つ。Machine値だけではすべてのハイブリッドを識別できないため、Load Config等を一般形式として黙認しない。[Windows on Armのエミュレーション範囲](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation) に合わせる際は、ビルド別にx86、WOW64、ARM32の可否とDLL遷移を別マトリクスにする。異種プロセス間の標準パイプ連携は混在DLL対応を意味しない。

## 信頼境界

[gVisorのプラットフォーム](https://gvisor.dev/docs/architecture_guide/platforms/) と [脅威モデル](https://gvisor.dev/docs/architecture_guide/security/) を比較した。現状は専用の小さなブローカーである。信頼する起動側が明示した通常ファイルのみを上限付きで読み、ゲスト指定パスをホストで探索しない。親子はアドレス空間を共有せず、標準入力・出力・診断と固定長IPCのみを扱う。呼出側が与える標準FD、パス、ホストとツールチェーンは信頼対象。標準FDのソケットは拒否する。端末、通常ファイル、パイプの相手の安全性までは保証しない。

Linux [seccomp(2)](https://man7.org/linux/man-pages/man2/seccomp.2.html) のアーキテクチャ検査とFD別許可リストを使用。子は専用パイプでのread/writeとexit、親はさらに標準I/Oとwait4。両者のno_new_privsとフィルタ設定、拒否検査とハンドシェイクが済むまでロードしない。CPUは各プロセス2秒、仮想空間32 MiB、ゲスト100万ステップ、要求総量64 KiB。入力待ちの壁時計上限は試験側のtimeoutとPod期限で別途制御する。CLI単体は入力を閉じない限り待ち続け得る。[Linux 6.8 x86-64 stat](https://github.com/torvalds/linux/blob/v6.8/arch/x86/include/uapi/asm/stat.h) と [asm-generic stat](https://github.com/torvalds/linux/blob/v6.8/include/uapi/asm-generic/stat.h) の64ビット配置だけを使用する。

未実装の保護は顧客別の永続領域、IPC名前空間・共有メモリの相互拒否、接続認証、秘密情報分離、監査、DoSとサイドチャネル対策。カーネルの脆弱性やブローカーのバグは脅威として残る。特権Podやホストへのドライバーロードを許可しない。

## 次の最小課題

1. 両ベアメタルで同じ4ファイルを照合し、別セッションのテスト用ファイル・IPC・ネットワークへ到達できないかを実測する。次はセッション専用仲介側でファイルを管理し、2プロセス間でCreateFileWの共有違反と最後のCloseHandle後の再オープンをWindows参照と比較する。成功・失敗、エラー、書込み結果とイベント順序を採取する。
2. TLS初期化、PEB/TEB、例外と巻き戻し、スレッド同期、レジストリ、名前付きパイプ、サービス管理とインストーラーへ進む。同一セッションのウィンドウ、メッセージ、描画、入力・IME、クリップボード、リモート認証、再接続を個別試験にする。
3. ユーザーモード機器はプロトコルとI/O完了、カーネルモードは隔離した独自カーネルモデルでIRP、割り込み、DMAとタイミングを機器ごとに実機比較する。Linux代替機能と元のWindowsドライバーの実行を分ける。純正コンポーネントの存在やMicrosoftによる認証そのものが要件なら、独自実装・非同梱とは両立しないため対象から分離する。

## 一時ファイルの追加範囲

[CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew) のうち、プロセス専用のメモリ上の作業ディレクトリで、ASCIIの限られた相対名、GENERIC_READ/WRITE、FILE_SHARE_READ/WRITE、CREATE_ALWAYSとOPEN_EXISTING、通常属性、同期アクセスを扱う。UTF-16LEで受け取り英字の大小を区別しない。パスの階層、特殊デバイス、テンプレート、セキュリティ属性は対象外。上限は8ファイル、各4096バイト、延べ32オープン。ハンドルを再利用しない。新しい要求のアクセス権と既存の共有許可、既存のアクセス権と新しい共有許可の両方を切り詰め前に照合する。共有違反はINVALID_HANDLE_VALUEとエラー32を返す。

ホスト側のファイルAPIを増やさずゲストごとにデータを破棄する。閉鎖だけではデータは消えない。別プロセスからの再オープンや永続化には、顧客IDとセッションを検証する仲介側のオブジェクト管理が別途必要になる。
