# 依存・配布台帳

2026-12-26確認。両ISA、合計試験の4最適化設定、DLL試験、サーバー用OCIで共通。本体の[MIT原文](../LICENSE)は既存のものを保持した。

| 境界 | 版と由来 | 組込み・配布判断 |
|---|---|---|
| 本体、試験C、定義ファイル、スクリプト | リポジトリの各コミット、独自実装 | MIT。再配布にLICENSEを含める |
| Linuxサーバー用静的ELF | 本体のCとLinux開始コード、直接syscall（ボリューム番号生成の getrandom を含む） | 外部ランタイムライブラリ依存0。後述の文字表を内蔵。libc、CRT、libgcc、compiler-rt、システムヘッダーもリンク・取り込みなし |
| 合計試験のベクトル化 | [自作 C](../tests/sum.c) と [生成](../tools/guests)、LLVM 18.1.3 | MIT。追加した -O2 と -O3 の PE 4 本も各 2,560 バイト。自作 DEF 由来の 4 関数だけをインポートし、SIMD はコンパイラーの命令選択による。外部の関数本体や CRT なし。 |
| 共有ページのアトミック更新 | [C と DEF](../tests/atomicpair)、[生成](../tools/atomicpair-probe)、LLVM 18.1.3 | MIT。試験 PE 2 本はコンパイラーの組込み演算を各 ISA の命令に展開。KERNEL32 の 12 関数名だけをインポートし、libatomic、CRT、SDK なし。 |
| レジストリのキー情報と列挙 | [自作の型・API 宣言](../tests/ntkeys)、[情報クラス](../tests/keylayout)、[容量](../tests/keylengths)、[Win32](../tests/subkeys)、[列挙順と権限](../tests/keyorder)、[生成](../tools/key-probe)、LLVM 18.1.3 | MIT。CRT なしの試験 PE 8 本。自作 DEF から kernel32、ntdll、advapi32 のインポート名だけを生成。 |
| レジストリの長さ・更新日時 | [最大長](../tests/keypeaks)、[更新時刻](../tests/keytimes)、[API 宣言](../tests/ntkeys)、[生成](../tools/key-probe)、LLVM 18.1.3 | MIT。自作試験 PE 4 本。上と同じツール・自作の型・3 DLL の名前だけを使用。 |
| ファイルハンドルの情報 | [独自の型・DEF・照会](../tests/handleinfo)、[短いバッファ](../tests/infobounds)、[変更](../tests/infowrite)、[移動](../tests/infomove)、[削除](../tests/infodelete)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。自作 C と kernel32、ntdll のインポート名だけを含む CRT なしの試験 PE 計 10 本。 |
| アクセス権と永続 ID | [権限](../tests/inforights)、[再オープン](../tests/infoheld)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。上記と同じ独自宣言と DEF。試験 PE 4 本。 |
| NT と Win32 の付与権限 | [試験](../tests/ntaccess)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。独自宣言と DEF から生成。CRT なしの試験 PE 2 本。 |
| ディレクトリの列挙 | [共通の宣言と試験](../tests/ntscan)、[条件](../tests/scanmask)、[バッファ](../tests/scanbounds)、[レイアウト](../tests/scanlayout)、[Win32](../tests/scanwin)、[ハンドル](../tests/dirhandle)、[相対名](../tests/ntrelative)、[拡張](../tests/scanex)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。独自 C と DEF から生成した試験 PE 16 本。CRT・Windows SDK・純正 DLL は含めない。 |
| 列挙の再開 | [境界](../tests/scanstep)、[条件の変更](../tests/scanreset)、[生成](../tools/info-probe)、LLVM 18.1.3 | 上記と同じ独自 C と DEF で作る MIT の試験 PE 4 本。 |
| ファイル名からの照会と名前変更 | [共通の宣言と照会](../tests/ntpath)、[削除](../tests/ntremove)、[NT の変更](../tests/ntrename)、[相対名](../tests/renameroot)、[Win32](../tests/renamewin)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。独自ソースと DEF のみで生成した試験 PE 10 本。CRT・Windows SDK・純正 DLL は含めない。 |
| 名前変更の終端と位置 | [試験](../tests/renameleaf)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。独自 C と DEF による追加の試験 PE 2 本。 |
| Win32 の名前変更 | [終端付き試験](../tests/renamevalid)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。独自 C と DEF から試験 PE 2 本を生成。 |
| 仮想ボリューム | [共通宣言と空き容量](../tests/fsspace)、[NT 形式](../tests/fswire)、[境界](../tests/fsbounds)、[名前](../tests/fsnames)、[上限](../tests/fsquota)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。独自 C と DEF から試験 PE 10 本を生成。上限の試験は自作ランタイムだけで実行。 |
| ドライブの表記とハンドルからのパス取得 | [ANSI](../tests/fsansi)、[ルート](../tests/fsroots)、[容量別の出力](../tests/fspaths)、[最終パス](../tests/finalpath)、[表記と改名](../tests/finalmodes)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。自作の C と DEF のみ、CRT なしの試験 PE 10 本。 |
| ドライブ識別とマウント | [マウント](../tests/fsmount)、[対応するデバイス名](../tests/fsdevice)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。自作の C と DEF のみ、CRT なしの試験 PE 4 本。 |
| 最終パスの長さと末尾の区切り | [ANSI の個数](../tests/fschar)、[末尾と書き込み](../tests/fstail)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。自作の C と DEF から生成した試験 PE 4 本。 |
| テストEXE、DLL | [sum.c](../tests/sum.c) と [自作DLL](../tests/dll)、[ファイル](../tests/file)、[セッション](../tests/session)、[日本語](../tests/nls)、[日本語暦・時刻](../tests/calendar)、[時差](../tests/timezone)、[TLS](../tests/tls)、[GUI](../tests/gui)、[再描画](../tests/paint)、[ウィンドウ間通信](../tests/copydata)、[メモリ](../tests/alloc)、[クリップボード](../tests/clip)、[日本語描画](../tests/text)、[日本語メモ](../tests/editor)、[ボタン付きメモ](../tests/buttons)、[再起動](../tests/volume)、[設定](../tests/registry)、[アトミックとSIMD](../tests/parallel)、[スレッド](../tests/threads)、[プロセス内ロック](../tests/locks)、[初期化とアドレス待機](../tests/once)、[セッション間の拒否](../tests/tenant)、[ロード時通知](../tests/modules)、[DLL 間の呼出し](../tests/chain)、[動的 API 解決](../tests/resolver)、[PEB とモジュール列挙](../tests/loaded)、[サービス](../tests/services)、[スタック復元](../tests/unwind)、[例外](../tests/veh)、[配送レコード観測](../tests/origin)、[未処理例外と再開順](../tests/filters)、[巻き戻し表ありの同一ソース](../tests/resumed)、[C 構造化例外](../tests/seh)、[ハンドラーと保存位置](../tests/walk)、[単精度と倍精度](../tests/real)、[例外順序](../tests/ordered)、[アクセス違反](../tests/faults)、[ガードページ](../tests/guard)、[イメージと私有領域](../tests/dll/regions.c)、[通知と時計](../tests/pump)、[ファイル置換](../tests/storage)、[同期](../tests/sync)、[所有者終了](../tests/ownership)、[共有ページ](../tests/sections)、[ファイルマッピング](../tests/diskview)、[名前の保持](../tests/sharing)、[名前の消滅](../tests/lifetime)、[親子プロセス](../tests/launch)、[名前付きパイプ](../tests/pipes)、[パイプ情報](../tests/pipeinfo)、[双方向メッセージ](../tests/duplex)、[匿名パイプ](../tests/channel)、[標準入出力の継承](../tests/redirect)、[ファイル位置の共有](../tests/filechild)、LLVM 18.1.3 | MIT。インポート名と表のみを自作DEFから生成。KERNEL32・USER32・GDI32・IMM32・ADVAPI32のコード・SDK・純正素材を含まない。Windows側のシステムDLLは参照機が提供 |
| 文机 | [自作ソース・API 宣言](../tests/folio) と [生成コマンド](../tools/folio-probe)、LLVM 18.1.3 | MIT。両 PE は自作 DEF から 4 モジュールのインポートのみを生成。配布する試験用 PE に CRT・フォント・Windows のバイナリ断片なし。画面側のフォントは別掲 |
| 文机のキー操作版 | [追加した C と API 名](../tests/shortcuts)、[生成コマンド](../tools/folio-probe) の shortcuts 設定、LLVM 18.1.3 | MIT。上と同じソースに自作の操作処理と user32.dll の GetKeyState を追加。別の試験用 PE 2 本を同梱。 |
| 文机の可動ウィンドウ版 | [追加した C と API 名](../tests/panels)、[生成コマンド](../tools/folio-probe) の panels 設定、LLVM 18.1.3 | MIT。ショートカット版に自作のドラッグ処理を追加。画面の背景と影は仲介側の自作コードで描画。4 DLL はインポート名のみで CRT なし。自作の試験用 PE 2 本も配布。 |
| 入力フォーカスの観測 | [C、DEF](../tests/focus) と [生成コマンド](../tools/focus-probe)、LLVM 18.1.3 | MIT。自作のソース、API 名、CRT なしの試験用 PE 2 本を配布。Windows の部品や素材なし。 |
| 2 プロセスのフォーカス試験 | [追加の C と API 名](../tests/focuspair)、[生成コマンド](../tools/focus-probe) の pair 設定、LLVM 18.1.3 | MIT。入力フォーカスの観測に独自の同期処理を追加。自作の PE 2 本を試験用に同梱。 |
| クリックによるアクティブ化 | [C、DEF](../tests/mousefocus) と [生成コマンド](../tools/mousefocus-probe)、LLVM 18.1.3 | MIT。自作コード、宣言、3 モジュールの API 名だけで生成。CRT なしの PE 2 本も試験用に配布。 |
| NT 文字列、整数と文字コード | [自作 API 宣言、C、DEF](../tests/rtlstrings)、[整数](../tests/rtlnums)、[割り当て](../tests/rtlcodes)、[UTF](../tests/rtlutf)、[生成](../tools/rtl-probe)、LLVM 18.1.3 | MIT。Windows ヘッダーや CRT なし。計 8 本の試験用 PE を配布。kernel32、ntdll はインポート名だけ。 |
| UTF-8 の境界試験 | [自作 C](../tests/rtlbad)、上と同じ API 宣言・[生成](../tools/rtl-probe)、LLVM 18.1.3 | MIT。定数のバイト列と 2 つのインポート先からなる試験 PE 2 本。 |
| CP932 の NT 文字列 | [自作 C](../tests/rtljp)、同上、LLVM 18.1.3 | MIT。自作 PE 2 本。日本語とバイト列は自作。 |
| プライベートヒープ | [自作 C、DEF](../tests/ntheap)、[生成](../tools/ntheap-probe)、LLVM 18.1.3 | MIT。試験用 PE 2 本、kernel32 と ntdll の名前インポートのみ。 |
| 同一アドレスでの縮小 | [自作 C](../tests/shrink)、上の DEF、[生成](../tools/shrink-probe)、LLVM 18.1.3 | MIT。試験用 PE 2 本。 |
| 固定・移動可能メモリ | [自作 C、DEF](../tests/globalmem)、[生成](../tools/globalmem-probe)、LLVM 18.1.3 | MIT。kernel32 だけをインポートする試験用 PE 2 本。 |
| NT レジストリ | [自作 API 宣言・DEF・キー操作](../tests/ntkeys)、[照会](../tests/ntvalues)、[容量](../tests/keybounds)、[列挙](../tests/valueindex)、[生成](../tools/key-probe)、LLVM 18.1.3 | MIT。試験用 PE 8 本。ntdll、advapi32、kernel32 を名前で参照。 |
| レジストリの再読込 | [自作 C](../tests/keypersist)、上の宣言、DEF と生成手順、LLVM 18.1.3 | MIT。試験用 PE 2 本、同じファイルを引数を変えて 3 回使う。 |
| デスクトップの操作試験 | [操作用 PE](../tests/postdoc) と [生成コマンド](../tools/postdoc-probe)、LLVM 18.1.3 | MIT。自作の 2 つの DEF からユーザー入力用メッセージとプロセス管理のインポートを作る。Linux と分離 Windows の試験に限定 |
| 同期と入出力試験 | [拡張版](../tests/syncex)、[一括入出力](../tests/bulk)、LLVM 18.1.3 | MIT。自作の C とkernel32.dll の API の名前だけの DEF、テスト用の PE を配布する。 |
| NT と Win32 のマッピング試験 | [C と DEF](../tests/ntviews)、[生成](../tools/ntviews-probe)、LLVM 18.1.3 | MIT。下のページ試験と同じ 2 モジュールの API 名を利用。自作ソース、定義、PE を試験用に配布。 |
| 動的な DLL の結合と解放 | [C と DEF](../tests/dynamic)、[生成](../tools/dynamic-probe)、LLVM 18.1.3 | MIT。自作 TLS 宣言と試験処理、KERNEL32.dll のインポートのみの EXE と自作の 3 DLL。追加のインポートは相互に参照する試験 DLL の公開名のみ。ソースと両 ISA のバイナリを試験に配布。 |
| ウィンドウの有効化と表示 | [自作 C と DEF](../tests/windowstate)、[生成](../tools/windowstate-probe)、LLVM 18.1.3 | MIT。独自の構造体と kernel32.dll、user32.dll のインポート名を使う。試験用 PE と独自ソースを配布。 |
| 非表示ウィンドウの位置と通知 | [自作の C と DEF](../tests/placement)、[生成](../tools/placement-probe)、LLVM 18.1.3 | MIT。独自の構造体定義を [共用](../tests/editor/windows.h)。kernel32.dll と user32.dll はインポート名のみ。独自ソースと両 PE を比較試験に配布。 |
| OS の版とアプリ宣言 | [独自の C、DEF、XML、RC](../tests/osversion)、[生成](../tools/osversion-probe)、LLVM 18.1.3 | MIT。同じ自作オブジェクトを宣言あり・なしでリンク。XML の識別子は [公開仕様の値](https://learn.microsoft.com/en-us/windows/win32/sysinfo/targeting-your-application-at-windows-8-1)。ツールは下記 llvm-rc。kernel32.dll と ntdll.dll のインポート名だけを使用。試験ソースと 4 つの PE を配布。 |
| 互換性宣言と比較の境界 | [8.1 宣言の C、XML、RC、DEF](../tests/vercheck)、[条件の C](../tests/vermasks)、[順序の C](../tests/verorder)、[比較条件](../tests/vercondition)、[フィールド](../tests/verlayout)、[生成 1](../tools/vercheck-probe)、[生成 2](../tools/vermasks-probe)、[生成 3](../tools/verorder-probe)、[生成 4](../tools/vercondition-probe)、[生成 5](../tools/verlayout-probe)、LLVM 18.1.3 | MIT。上と同じ DLL 名、公開識別子と独自ソースを使う。2 番目以降は上の試験で作成した .res をハッシュ検査後に利用。各ソースと 10 個の試験用 PE を配布。 |
| ファイルの版情報 | [C、RC と DEF](../tests/fileversion)、[生成](../tools/fileversion-probe)、LLVM 18.1.3 | MIT。後述の llvm-rc で独自に指定した番号、文字列と翻訳表から 1 個のデータを生成し共用。kernel32.dll と version.dll はインポート名のみ。試験ソースと両 PE を配布。 |
| 版情報バッファーの境界 | [自作 C](../tests/versionbounds)、[生成](../tools/versionbounds-probe)、LLVM 18.1.3 | MIT。上の試験で生成した .res を SHA-256 確認後に再利用し、同じ 2 組の API 宣言を使う。試験用 PE とソースを配布。 |
| 版情報バッファーの連続試験 | [別の C](../tests/versionedge)、[生成](../tools/versionedge-probe)、LLVM 18.1.3 | MIT。上と同じ検証済みの .res と DEF のみ。同じ配布範囲。 |
| 版情報コピーの部分出力 | [出力を採取する C](../tests/versionbytes)、[生成](../tools/versionbytes-probe)、LLVM 18.1.3 | MIT。同じ .res と DEF から試験用 PE を作成し、ソースと配布。 |
| キーとスキャンコード | [C と DEF](../tests/keymap)、[生成](../tools/keymap-probe)、LLVM 18.1.3 | MIT。自作の C、型と関数名のみ。自作試験 PE のインポートは kernel32.dll と user32.dll。公開された定数と実行観測に基づく。 |
| 入力の順序 | [独自の C と DEF](../tests/keyevents)、[生成](../tools/keyevents-probe)、LLVM 18.1.3 | MIT。宣言は自作の editor と共有。上記と同じ 2 モジュールのインポートのみ。試験専用の PE を同梱。 |
| プロセスとシステム情報 | [自作 C と DEF](../tests/platform)、[生成](../tools/platform-probe)、LLVM 18.1.3 | MIT。自作試験と PE を配布。名前と独自の宣言から kernel32.dll と ntdll.dll のインポートを生成。 |
| NT と Win32 のページ試験 | [独自の C と DEF](../tests/ntmem)、[生成](../tools/ntmem-probe)、LLVM 18.1.3 | MIT。API 名と宣言から kernel32.dll と ntdll.dll のインポートを生成。実装は取り込まず、試験 PE とソースを配布する。 |
| NT 同期試験 | [C と DEF](../tests/ntsync)、[生成](../tools/ntsync-probe)、LLVM 18.1.3 | MIT。下の NT ファイル試験と同じ独自の宣言とリンク方式。両 PE は試験専用。 |
| 複数ページの文書 | [C と DEF](../tests/bigfile)、[生成](../tools/bigfile-probe)、LLVM 18.1.3 | MIT。NT ファイル試験と同じ方式で生成、試験ソースと PE を配布する。 |
| NT ファイル試験 | [独自の C と DEF](../tests/ntfile)、[生成](../tools/ntfile-probe)、同じ LLVM 18.1.3 | MIT。公開された関数名と自作の宣言から import library を作り、生成 PE は kernel32.dll と ntdll.dll のシンボルをインポートする。Microsoft の SDK、ライブラリ、コード、DLL 本体は不使用。参照用 Windows 上でだけシステムの実装を使用。 |
| 装置・状態値の自作試験 | [client.exe と journal.sys](../tests/device)、[NTSTATUS](../tests/ntstatus)、LLVM 18.1.3 | MIT。自作ソース、構造と DEF のみから生成。ntoskrnl.exe と NTDLL.dll の参照はインポート表内の名前。WDK、SDK、Microsoft の実装・ヘッダー・素材は取り込まない。SYS と装置利用 EXE は Linux 上の仮想装置用、OCI には含めない |
| バッファー I/O、複製と完了 | [client.exe と volume.sys](../tests/buffered)、[生成](../tools/buffered-probe)、LLVM 18.1.3 | MIT。自作の C、構造、DEF から生成した 4 本。ユーザー側の参照名は kernel32.dll と ntdll.dll、SYS は ntoskrnl.exe。CRT、キットのヘッダー、Windows のコードやバイナリを取り込まず、仮想装置の試験だけに使う。 |
| NT 名で開く仮想装置 | [ntdevice](../tests/ntdevice)、[生成](../tools/info-probe)、LLVM 18.1.3 | MIT。自作 C、handleinfo の宣言と DEF、buffered の共有構造を使用。2 ISA の PE は kernel32.dll と ntdll.dll を参照。CRT、SDK、外部バイナリを含めず、試験用としてソース一式に収録する。 |
| 仮想ドライバーサービスの停止と再開 | [制御 PE と SYS](../tests/driversvc)、[生成](../tools/driversvc-probe)、LLVM 18.1.3 | MIT。services と buffered の自作宣言、C、DEF を共有。2 ISA の計 4 本は試験専用。参照名は kernel32.dll、advapi32.dll、ntoskrnl.exe。外部 SDK、CRT、他社のコードは含まない。 |
| 日本語の読み・文節・候補 | [reading](../tests/reading)、[生成](../tools/reading-probe)、LLVM 18.1.3 | MIT。自作の C、editor の宣言と DEF から生成した 2 ISA の PE。参照名は kernel32.dll、user32.dll、imm32.dll。外部辞書、IME の実装、CRT、SDK は取り込まず試験用に配布する。 |
| 候補表示版の文机 | [画面処理](../tests/choices/menu.h)、[生成](../tools/folio-probe)、LLVM 18.1.3 | MIT。自作の editor、folio、shortcuts、panels のコードと DEF を共有し CHOICES を追加した構成。2 ISA の試験 PE は kernel32.dll、user32.dll、gdi32.dll、imm32.dll を参照し CRT、外部 SDK、辞書、フォントを取り込まない。試験用ソースと任意の ConfigMap に収録する。 |
| 文机のインストーラー | [C と DEF](../tests/package)、[生成](../tools/package-probe)、LLVM 18.1.3 | MIT。上記の自作 PE 2 個をそのままバイト配列に変換し、両 ISA で同じ組を埋め込む。試験用 PE のインポートは kernel32.dll の 9 関数。実装と CRT は外部から取り込まない。 |
| インストールの試験 | [自作 PE 3 本と埋め込むデータ](../tests/installer)、LLVM 18.1.3 | MIT。viewer.exe は各 ISA で 1 回だけビルドし、同一の全バイトを setup.exe と remove.exe へ配列として埋め込む。od と awk の出力は自作ファイルの整数列のみ。インストーラー用の外部ライブラリなし |
| OCI | OCI Image Spec 1.1.0に沿って生成 | ベースレイヤーなし。静的ELF 2本（inchiki と seat）、MIT原文、第三者表示、IB16 と OFL 原文、空のマウント先。両CPUでPEは外部の共通成果物 |
| ホスト | Linux 4.19.0-gvisor、CI 7.0.0-1018-aws / 7.0.0-1020-azure | ホストのユーザー空間境界を利用。Linux本体、gVisorやカーネルコードを配布しない |
| ブラウザー用試験画面 | [HTML、CSS、JavaScript、SVG](../web)、自作 | MIT。両 CPU の seat に .incbin で元バイトを埋め込み、閲覧側に配信。権利表示と許諾は同じ ELF に収録し /LICENSE 経由で提供。外部コード、フォント、アイコン、CDN、変換器や JS ライブラリなし。SSH とブラウザーは運用側で提供し、同梱しない |
| 顧客資産 | なし | 顧客のアプリ・ドライバー等を使用・配布する段階で別途確認 |

## ビルド専用

Ubuntu 24.04のllvm-toolchain-18、版 `1:18.1.3-1ubuntu1`。Clang、LLD、LLVMツールと関連ライブラリをビルド機内だけで使用。原文は [Clang](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/clang/LICENSE.TXT)、[LLD](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/lld/LICENSE.TXT)、[LLVM](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/LICENSE.TXT)。Apache-2.0 WITH LLVM-exceptionのコンパイル時にオブジェクトへ埋め込まれる部分の例外を確認した。リンカーの生成する表や命令を含め、ツール本体・ソース・サンプルやライブラリをコピーする許可として扱わない。生成PEのセクション、逆アセンブル、インポートを確認し、ハッシュを固定した。LLVM本体はビルド専用。文字表の表示義務は別途下記に従う。

[手元のツール台帳](tools.tsv) に生成・検査用ツール、LLVM実行時の動的依存のパッケージ名、由来、版、主な許諾と原文ファイルのSHA-256を記録した。個別の正確な条件は同版のUbuntuパッケージの `/usr/share/doc/<package>/copyright` とそこから参照される許諾文による。GPL等を含むOS提供ツールは別プロセスで使用し、そのバイナリや共有ライブラリを成果物に一切組み込まない。LLVM以外のOS保守・通信・CI基盤全体のSBOMではない。GitHub管理のWindows比較機、PowerShell、Git、ghは比較・管理専用で再配布しない。公開リポジトリのCIは[標準ランナー](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)上で[当該プロジェクトの試験](https://docs.github.com/en/site-policy/github-terms/github-terms-for-additional-products-and-features)に限定した。

## 変更時

1. 版、上流原文、由来、任意・推移依存、リンク、生成物、素材、両CPUの配布先と表示義務をレビューする。不明なら採用しない。第三者の条件は書き換えない。
2. [tools/toolchain](../tools/toolchain) はLLVMのパッケージ原文ハッシュ、パス、版、ELFを検査する。Ubuntu標準位置ではdpkg版も検査。ローカル展開版は信頼済みのUbuntuアーカイブであることを別途確認する。手元ではapt索引のSHA-256で検証して展開した。
3. [tools/audit](../tools/audit) は説明用Markdownと記録用TSVを除く追跡ファイル一覧・内容を [review.sha256](../review.sha256) と比較し、シンボリックリンク、サブモジュール、未登録変更、未解決ELFシンボル、動的リンク、RWEを拒否する。仮のGitインデックスに未承認ファイルを追加し、失敗を確認済み。承認済みファイルだけを個別に再ハッシュし、台帳と同じレビューで更新する。CIは外部Actionsを使わない。
4. この検査は許諾の自動判定ではない。台帳とコードを同時改変する攻撃、ビルド機の侵害や外部OSの全更新までは検知できない。マージ前の独立レビューとブランチ保護が必要。

[Microsoft Product Terms](https://www.microsoft.com/licensing/terms/) と対象製品の契約を個別に照合する。顧客が購入済みでも、第三者向けホスティング、マルチテナント利用、遠隔アクセス、アプリやドライバーの複製・再配布、フォントやDRMの権利は未確認。提供可能との判断はしていない。

## 2026-12-26 日本語文字対応表の追加

[WHATWG Encoding](https://github.com/whatwg/encoding/tree/12e5ae955f719d0cbb597547af9e1c68b28db923) の [index-jis0208.txt](https://github.com/whatwg/encoding/blob/12e5ae955f719d0cbb597547af9e1c68b28db923/index-jis0208.txt)（2024-09-18）の数値対だけを [C配列](../src/jis.h) に組み込んだ。[同版の許諾原文](https://github.com/whatwg/encoding/blob/12e5ae955f719d0cbb597547af9e1c68b28db923/LICENSE) はソースへの組込み部分にBSD 3-Clauseを指定する。MITの自作部分と併存できる。他の第三者コード、動的・推移依存、任意機能は追加しない。文書、原表の単体配布はしない。両CPUのELF内に読み取り専用データとして収録し、[THIRD_PARTY_NOTICES](../THIRD_PARTY_NOTICES) に著作権表示、許諾と免責を保持する。再配布する場合は本体のLICENSEと併せて渡す。OCI両レイヤーにも収録。顧客用PEにこの表は入らない。

原表のSHA-256は `341dcde7e8b984e9c7bbf5ed75c8da7c6087d47083a1a2b3ed558bfd5bef9468`。公開標準サイト上の同名ファイルとの一致を確認した。再生成は上記版の2ファイルを引数に `tools/jis-source index-jis0208.txt /path/to/whatwg/LICENSE` を使う。原文と原表のハッシュを検証してから順引きと逆引き配列を生成する。CIではネットワークから再取得せず、レビュー済み生成物と許諾文を検査する。

表示仲介と端末表示の seat は同じ自作 C と監査済みビルド専用ツールを使用。外部ランタイム・フォント・端末ライブラリなし。サーバー用の両 OCI に含める。端末ソフトや認証用の遠隔接続サービスはホスト管理側の環境で、本体には含めない。

## 2026-12-26 日本語ビットマップフォント

フォントの由来は Fontworks の [DotGothic16 Regular 1.101](https://github.com/fontworks-fonts/DotGothic16/tree/14517183ab2f75e8bccafc5a0bff6685d268c687) である。同じコミットの [ライセンス原文](https://github.com/fontworks-fonts/DotGothic16/blob/14517183ab2f75e8bccafc5a0bff6685d268c687/OFL.txt)、[配布元の説明](https://github.com/fontworks-fonts/DotGothic16/blob/14517183ab2f75e8bccafc5a0bff6685d268c687/README-JP.md)、[TTF](https://github.com/fontworks-fonts/DotGothic16/blob/14517183ab2f75e8bccafc5a0bff6685d268c687/fonts/ttf/DotGothic16-Regular.ttf) の Git オブジェクト ID、内部版・権利表示・テーブルを採用前に照合した。TTF の SHA-256 は `155da8f318553c11d9dffc2affbc7c2114c6a46f9740bcf639ed5568af92be71`。上流には Glyphs のソースと生成手順がある。上流のツール、スクリプト、TTF、ドキュメントは同梱しない。

自作の [変換器](../tools/font.c) が公開 TTF の輪郭とマッピングを読み、別名 IB16 の文字コード、幅、単色ビットマップを生成する。対象版の 9,362 グリフはヒント命令の最大長 0 で fpgm と prep を持たない。文字のプログラム、外部の生成ツールやそのコード片を取り込まない。変換器は ELF と同じ監査済み LLVM と自作 C のみを使う。再現時は上記版の原ファイルを用意し、`tools/font-pack /path/to/DotGothic16-Regular.ttf` で入力ハッシュ、生成後の全バイト一致を確認する。通常のビルドに原ファイルは不要。

[SIL OFL 1.1 第 1〜5 条](https://openfontlicense.org/open-font-license-official-text/) により単体販売を禁じ、別ソフトとの同梱と派生フォントの再配布を認める。別名の派生フォント [IB16.ibf](../fonts/IB16.ibf) は **SIL OFL 1.1** のまま配布する。本体は MIT。予約名や著作者名を派生物の名称・宣伝に使用しない。フォントは静的・動的リンクなしの独立した任意データで、実行には明示した場合だけ読み込む。両 CPU のサーバー向け配布物に [著作権表示と原文](../fonts/OFL.txt) を同梱。[二つのハッシュ](../fonts/SHA256SUMS) を固定し、元の改行・空白も維持した。試験 PE と表示クライアントにフォントを埋め込まない。純正 Windows フォントとの描画一致は保証しない。

## 2026-12-26 Pod 専用試験器

[検査器](../tests/pod.c) は自作 MIT、ビルド専用の LLVM と許諾確認済みのホスト用 OS ツールだけを使う。静的 ELF をサーバーの試験用 OCI にだけ同梱する。固定サイズの公開試験 PE を照合する [SHA-256](../tests/fixture-hash.h) は [FIPS 180-4、2015 年 8 月版](https://csrc.nist.gov/pubs/fips/180-4/upd1/final) の数値定数と計算規則から独自に実装した。ライブラリ、サンプルコード、実装断片の取り込みなし。マニフェストの binaryData は GNU coreutils の base64 で変換した既存の自作 PE。イメージに kubectl、シェル、カーネル、CRI、CNI は含めない。運用者側ツールとクラスタの選定は別途監査する。

## 2026-12-26 試験用リソースの生成

[自作の RC、C、DEF と PE](../tests/resources) は MIT。埋め込む文字列、名前、数値とデータは独自に記述した。[生成スクリプト](../tools/resources-probe) では既に使っている Ubuntu の llvm-18（1:18.1.3-1ubuntu1）中の llvm-rc もビルド専用で使う。上流 LLVM 18.1.3 の [許諾原文](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/LICENSE.TXT) は Apache-2.0 WITH LLVM-exception。[対象ファイル一覧](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/llvm/tools/llvm-rc/CMakeLists.txt) と 6 個の C++ 実装の権利表示、Ubuntu 版の原文ハッシュを使用前に照合。手元の amd64 版 llvm-rc の SHA-256 は `66a46a771419740d56b05b5e9cb72e0fc8988eaa7e75db25b48c0baefa339d28`。直接動的依存は libLLVM.so.18.1、libstdc++.so.6、libc.so.6。推移依存を含む一覧は同梱の llvm-dlltool と同じで [台帳](tools.tsv) の範囲内。

`/no-preprocess /X /C 65001` を指定し、外部のインクルードファイル、SDK の定義、OS の素材やテンプレートを利用しない。生成データは 1 個を両 ISA に共用し、リンク後の 7 項目の内容と、インポートが kernel32.dll と user32.dll のみであることを確認した。llvm-rc、ライブラリ、変換途中の .res は配布せず、試験用 PE の .rsrc にツールのコードを含めない。

## 2026-12-26 文字コードの適合試験

[pageinfo](../tests/pageinfo) の自作の型宣言、関数宣言、DEF を dbcs、charstep、mbedge、wcedge、fallback、pageorder、widewalk、sjisstrict、utfchars、defchars、nlsflags で共用する。全て本体と同じ MIT。自作の短い文字列、エラーコード、書き込み範囲、戻り値を観測する。[生成方法](../tools/charset-probe) は既に確認した LLVM 18.1.3 の clang、llvm-dlltool と lld-link のみ。両 CPU の試験 PE で CRT、SDK、外部ライブラリなし。関数名・インポート表から参照する KERNEL32 と USER32 は比較用 Windows が個別に提供し、Linux では独自実装を使う。Windows のバイナリ、文字表、ラベル、ソースを収集・再配布しない。

[localeid](../tests/localeid) から始まるロケール、幅変換、序数比較の 21 組も同じ LLVM で生成し、追加の宣言と DEF は公開 API の仕様を基に自作。各 PE のインポートは KERNEL32 のみ。試験に使う入力と表示文は自作で、他のロケールデータや辞書、Windows 部品を加えない。

[負荷試験](../tests/nlsload) の C、DEF と PE も自作 MIT。検証に使う最大長の入力はゲスト命令で初期化する。localeid と pageinfo の自作宣言、同じ監査済みのコンパイラーとリンカーを使用。外部データやライブラリなし。

[lctag](../tests/lctag) は日本語のスクリプト指定とロケール名の照会を組み合わせる。同じ宣言、生成方法による自作 MIT の PE 2 本。

[一時領域の比較](../tools/nls-usage) では既存の自作ソースだけを別ディレクトリでビルドする。試験用 ELF はローカルで削除。既存の LLVM 18.1.3 の llvm-readelf と監査済みシェル環境をビルド・計測で使用。文字種の対応とパターン検索も独自実装で、OS の照合データ、Unicode ライブラリ、外部 CPU エンジンは追加していない。

## ウィンドウクラスの観測

2026-12-26。[classes の自作宣言と DEF](../tests/classes)、[生成手順](../tools/class-probe) で 9 組 18 本の自作 PE を作成。テストソース、PE、スクリプトは MIT。既存の LLVM 18.1.3 のみをビルド専用で使用し、両方の対象 ABI でインポートは KERNEL32 と USER32 のみ。SDK ライブラリ、CRT、OS の画像、アイコンやカーソルは含まない。Windows の返す手続きとポインターは一致するかを値に変換して検査する。

クラスの追加領域の試験から仕様にない読み出しを除外して [classbytes](../tests/classbytes) に更新した。以前の設定は d66a07b にのみ残す。[生成時の引数](../tests/classargs) と [割当サイズ](../tests/classresize) も同じ宣言、ツールチェーン、ライセンスで生成し、インポート先を再確認した。

[子ウィンドウと通知の比較](../tests/childtree) も 11 組 22 本の自作 PE。自作の以前の宣言を参照し、子の列挙、メッセージ送信、座標変換などの公開 API 名を追加した。上記と同じ MIT、LLVM 18.1.3、インポート元の 2 モジュールを全ての対象で確認。非表示の自作ウィンドウだけを使用し、Windows のコントロールや描画素材を同梱しない。

[子への入力と描画の比較](../tests/childfocus) は画面外に自作の窓を作る 11 組 22 本。上と同じ MIT、LLVM 18.1.3、自作の宣言とコードを使用。インポート先を両 CPU で確認。`childclip` と `childdraw` だけが上記 2 モジュールに加えて GDI32.dll の API 名を使用する。文字、画像、システム DLL は取り込まない。

[画面内での比較](../tests/areadirty) を 9 組 18 本追加。先の自作 PE と同じツール、版、由来、適用条件。`areaclip`、`areadraw` と `areatwin` に GDI32.dll の API 名を含む。5 組は自作の比較ソースを画面内に窓を置く別設定で初めてビルドしたもの。既存の画面外の PE とハッシュは保持した。

[ことづて](../tests/postcard) は自作の C、[宣言](../tests/editor/windows.h)、[API 名](../tests/folio) と [生成コマンド](../tools/postcard-probe) で作成した 2 本の試験 PE。両方とも MIT、Ubuntu LLVM 18.1.3、CRT と SDK ヘッダーなし。KERNEL32、USER32、GDI32、IMM32 の関数名のみを参照する。フォントは既存の IB16 を別途読み込む。画面の比較用に自作の操作列とハッシュを収録し、PE は OCI に追加しない。計測の対照用 ELF は同じソースと版で作った試験専用品で配布しない。

[標準クラスとダイアログ操作の比較](../tests/btnclass) は自作の 18 組 36 本。MIT、Ubuntu LLVM 18.1.3、[生成](../tools/class-probe) は上の子窓と同じ。自作の関数宣言と DEF を使い、両 ISA で KERNEL32.dll と USER32.dll のインポートを確認した。標準コントロールの実装、画像、アイコン、ポインター値は Windows から取り込まない。

[捕捉の中断と静的な表示](../tests/btncancel)、数値の境界と応答中の破棄を 15 組 30 本追加。前項と同じ生成方法、版、モジュール、MIT 条件を確認済み。いずれも比較用で OCI や顧客用の成果物には含めない。

[単一行の EDIT の比較](../tests/editmeta) とクラス照会 21 組 42 本も同じ MIT、同じ Ubuntu LLVM 18.1.3、同じ自作の関数定義。上記 2 モジュールの名前だけをインポートし、組込みコントロールの資材は使わない。

[EDIT のクリップボード比較](../tests/editclip)、余白、文字位置、入力と選択の境界 17 組 34 本は同じ自作 MIT、同じ LLVM、同じ 2 モジュール。4 関数の名前を自作の import 定義に追加。Windows ではクリップボードを書き換える 9 組を使い捨ての比較環境でだけ実行する。

[注文票](../tests/form) は C、構造体・関数宣言、リンク用の関数名、図形描画、試験テキストを自作した MIT の試験用アプリ。[生成手順](../tools/form-probe) は前述の Ubuntu LLVM 18.1.3、同じ 4 モジュールの名前だけを使用。CRT や OS 由来のコード、アイコンや画像は PE に含めない。画像比較には既存の IB16 を使い、リポジトリには画面の SHA-256 を記録する。

[在庫数と親子プロセス](../tests/stock) は MIT の自作 C、関数宣言、インポート用の名前を [Ubuntu LLVM 18.1.3 で生成](../tools/stock-probe) した。x64 と ARM64 各 1 本の EXE と DLL がリポジトリの試験専用。`llvm-readobj --coff-imports --coff-exports` で EXE の参照が KERNEL32 と自作 IBStock に限られ、DLL には外部インポートがないことを両 ISA で確認。CRT、SDK、Windows 配布ファイルは含まない。本体の OCI に同梱しない。Linux v6.8 から参照したのは公開システムコールの番号と意味で、ヘッダーやコードの取り込みはない。

[ビット数と並び替え](../tests/countbits) は自作 C、既存の自作 KERNEL32 関数名、検査用の自作 awk とテキスト。MIT、試験専用、[生成](../tools/count-probe) は Ubuntu LLVM 18.1.3 で 2 PE 各 1 回。`llvm-readobj` と `llvm-objdump` でビット演算が命令列に展開され、外部参照は標準入出力と終了の 4 API だけであることを確認。組み込み関数のライブラリ、CRT、外部ヘッダーの取り込みはない。

[状態フラグ](../tests/flagstate) は自作 C、Windows x64・ARM64 の自作アセンブリ、KERNEL32 の関数名から [生成](../tools/flag-probe)。MIT、Ubuntu LLVM 18.1.3、試験用 PE は `tools/flag-probe full` と `tools/flag-probe grouped` で各 ISA あたり各 1 本。前者はスレッドと終了の 5 API、後者は GetCommandLineW を加えた 6 API だけをインポートし、ツールのランタイムコードをリンクしない。OCI と顧客配布物には含めない。

[転送と再開](../tests/transfer) の C、DEF、両 ISA のアセンブリと [生成手順](../tools/transfer-probe) は自作 MIT。2026-12-27、上記 Ubuntu LLVM 18.1.3 で各 1 PE を生成。`llvm-readobj --coff-imports` で自作 DEF の KERNEL32 10 関数のみ、`llvm-objdump -d` で転送と例外処理の命令を確認。既存の自作例外レコード宣言を利用し、外部ヘッダー、CRT、組み込み関数のライブラリは含めていない。リポジトリ内の試験専用で、OCI と顧客配布の対象外。

[LISTBOX の比較](../tests/lbmeta) は 2026-12-27 に自作の C、既存の自作 USER32・KERNEL32 の DEF と [生成手順](../tools/class-probe) から 28 組 56 本を作成した。MIT、試験専用、Ubuntu LLVM 18.1.3。各 PE のインポートを確認し、上記 2 モジュール以外の参照、CRT や外部のコード・フォント・画像を含まない。Windows の観測値は実行した自作プログラムがメッセージに対して得た数値で、外部のファイルを取り込まない。

[カーソルと通知の追加試験](../tests/lbcursor) は同条件で自作した 20 組 40 本。自作の定義、LLVM 18.1.3 と生成手順を再利用し、実際の PE のインポートは同じ 2 モジュールに限定した。Windows のコントロールは比較用 Windows 自身が提供する。

[文字列リストでの文字入力](../tests/lbcharplain) も同じ生成方法の自作 MIT の 2 本。実際の PE の参照先は USER32、KERNEL32 のみ。先の [lbcharcmd](../tests/lbcharcmd) は試験の前提が成立しないため、元のファイルを保持し、通常終了の件数から除外する。

[仮想キーの親通知](../tests/lbroute) は自作 MIT、同じ手順で 2 本を生成し、参照先が KERNEL32 と USER32 のみであることを検査した。範囲外の戻り値などを含んだ旧試験 lbitemcmd は [両 Windows で異常終了](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52038289206) したため、実行対象と配布物から取り下げた。lbcharcmd のビルド入力として共有したヘッダーだけを残した。

[仕分け箱](../tests/tray) は本体と同じ MIT の自作 C、ヘッダーとモジュール定義、試験データ。EXE は自作 IBCatalog.dll と KERNEL32、USER32、GDI32 の名前のみを参照し、DLL の参照先は KERNEL32 のみ。[生成手順](../tools/tray-probe) は上記の審査済み LLVM 18.1.3 だけを使用し、CRT、SDK、OS の部品、既成の画像や埋め込みデータを含めていない。4 本はリポジトリと比較試験用。フォルダーの図も自作の矩形で構成し、IB16 は別に供給する。[リストの領域確保・比較・エラー試験](../tests/lbcompare) も同じ由来の自作 MIT 8 組 16 本。[class-probe](../tools/class-probe) で生成し、参照先は KERNEL32 と USER32 だけであることを確認した。

[仕分け箱セットアップ](../tests/traysetup) は両 ISA とも自作 MIT。審査済み LLVM 18.1.3 と自作のモジュール定義、共通の [インストール処理](../tests/package/files.h) で [生成](../tools/traysetup-probe)。両 EXE が同じ 4 本の自作 PE をそのまま含む。直接は KERNEL32 だけを参照し、内包する PE の由来と参照先は仕分け箱と同じ。再配布はテスト用リポジトリと必要に応じた試験サーバー用 ConfigMap。外部の実行ファイルや Windows SDK は含まない。

### ハンドルの繰り返し試験

2026-12-27 確認。[handlelife](../tests/handlelife) は本体と同じ MIT の自作 C、既存の [宣言](../tests/pipes/base.h) と公開関数名の DEF を使用する。確認済みの Ubuntu LLVM 18.1.3 で `tools/filechild-probe handlelife` を使用。両 ISA の PE は KERNEL32.dll の 15 関数だけをインポートすることを検査した。CRT、SDK ヘッダー、第三者のリンク用コードを含まない。比較用の両 PE はリポジトリと試験環境に限定し、提供用 OCI に追加しない。

### HKCU の繰り返し試験

2026-12-27 確認。[keylife](../tests/keylife) は自作の MIT の C と既存の [NT 試験宣言と DEF](../tests/ntkeys) を使用。確認済みの LLVM 18.1.3 で `tools/key-probe keylife` により各 ISA に 1 本を生成。KERNEL32 の 3 関数、NTDLL の 4 関数、ADVAPI32 の 5 関数のみをインポートすることを照合。CRT や第三者の DLL を含まない。配布範囲はソースリポジトリと試験環境。

### 仮想デバイスの連続開閉

2026-12-27 確認。[driverlife](../tests/driverlife) は自作 C と既存の [仮想装置](../tests/buffered)・[サービス](../tests/services) の宣言、DEF を利用。確認済みの LLVM 18.1.3 で `tools/driverlife-probe` により x64、ARM64 の各制御用 PE を 1 本ずつ生成。KERNEL32 の 11 関数と ADVAPI32 の 6 関数のみをインポートすることを照合した。既存の [自作 SYS](../tests/driversvc) を同一バイトで使用する。各ファイルは MIT。リポジトリと Linux の隔離された試験環境のみに含め、ホストへのドライバー登録や Windows での実行は行わない。

### 選択式コンボボックスの比較

2026-12-27。30 組 60 本を [自作の試験と宣言](../tests/cbmeta)、[既存の自作 DEF](../tests/btnclass) から [tools/class-probe](../tools/class-probe) と上記の LLVM 18.1.3 で生成した。全 EXE の import は KERNEL32 と USER32 の名前のみ。試験 PE、試験コードと観測用スクリプトは本体と同じ MIT。Windows のコード、CRT、フォント、SDK のヘッダーや import library は取り込まない。配布は比較試験用で、ランタイムの OCI には含めない。

### CI ログの回収と描画の計測

- 2026-12-27 に確認した [GitHub CLI](https://github.com/cli/cli/blob/v2.45.0/LICENSE)、手元は Ubuntu の `gh 2.45.0-1ubuntu0.3`。パッケージの `/usr/share/doc/gh/copyright` は SHA-256 `9900637065bd15f281845af2ba5f4fba1509698a0e67f9821ecf5fd8853e915d`、Expat と BSD-3-Clause の表示。既存のホスト管理ツールとして [ジョブ取得 API](https://docs.github.com/en/rest/actions/workflow-jobs?apiVersion=2022-11-28) を呼ぶ。CLI、内部ライブラリ、生成コードを本体・ゲスト・OCI へ取り込まない。ログ取得はゲスト実行終了後に限り、[CI での検査](../tests/ci-log) は自作の固定入力を使いオフラインで行う。
- [画面合成の試験](../tests/compose.c) は既存の自作実装と計測器を使用。上記の LLVM 18.1.3 でホスト用の静的 ELF をビルドする。試験用バイナリは OCI に含めない。配布する試験ソース、再生する描画命令、測定用のシェルスクリプトは本体と同じ MIT。

### 配送手配

2026-12-27。自作 MIT の [配送手配](../tests/dispatch) と [生成手順](../tools/dispatch-probe) は注文票の宣言と既存の自作 DEF を再利用し、GetCommandLineW の名前を追加。審査済みの LLVM 18.1.3 で CRT なしの PE 2 本を生成。両方とも import は KERNEL32、USER32、GDI32 の関数名だけ。窓の図柄と試験用の選択肢・架空の料金表は自作。Windows 側では同じ EXE を試験用の引数で使用。PowerShell と .NET は参照機上の検査に限り、配布物には入れない。配布は試験ソースと PE、本体の OCI にゲストは含めない。

[一時表示](../src/transient.h)、[単体試験](../tests/transient.c) と画面照合は自作 MIT。既存の描画、試験方法と審査済みのフォントを使用し、画面の検査値は自作プログラムを本ランタイムで実行して算出した。第三者の追加部品はない。

### 画素行の演算

2026-12-27。MIT の [自作 C](../tests/pixelmix/client.c)、既存の [自作 DEF](../tests/kernel32.def)、[スカラー検査](../tests/pixelmix/expected.awk)、独自の境界値と試験用の画素値を使用。[生成手順](../tools/pixelmix-probe) は確認済みの LLVM 18.1.3 の最適化と Windows 既定の ISA を使用する。SDK、CRT、外部の SIMD ヘッダーや画像素材を取り込まない。PE は比較試験用に配布し、OCI に含めない。

2026-12-27。[配送手配を 2 セッションで実行する検査](../tests/dispatch-tenants) と [共通の起動処理](../tests/two-seats.sh) は自作 MIT。従来のホスト側の Bash、検査用 ELF と描画結果のハッシュを使う。Kubernetes の設定を生成する際も [両 PE](../tests/dispatch/SHA256SUMS) は変更せず試験用の ConfigMap のみに含める。追加の素材・実行依存はない。

### 画像の拡大縮小、透明色、合成とグラデーション

2026-12-27。24 組 48 本は [自作の C と宣言](../tests/gdiscale) と [既存の関数名](../tests/raster/kernel32.def) から [tools/class-probe](../tools/class-probe) で生成した。LLVM 18.1.3 で CRT なし、MSIMG32・GDI32・KERNEL32 の関数名のうち使用するものだけを import する。各 PE のインポートを自作 DEF と照合した。参照用 OS の標準 DLL は比較機だけで使用する。提供環境に取り込むソース、試験用 PE、試験の画素と色指定は自作 MIT、ヘッダー・ライブラリ・外部の画像素材の追加はない。PE は OCI に同梱しない。

同日、HALFTONE の画素位置・色・縮小率・境界の比較用に [単一列の色を変える処理](../tests/gdihaxis/pattern.h) 等 20 組 40 本を追加した。上記と同じ自作宣言とツールチェーンを使い、両 ISA の全 import を KERNEL32・GDI32 の自作 DEF と照合した。すべて自作 MIT で、配布範囲も上記と同じ。

2026-12-27。[描画キュー](../src/drawbatch.h)、[作業範囲](../src/rasterarea.h)、[拡大縮小と合成](../src/scale.h)、[メッシュ](../src/gradient.h)、[単体試験](../tests/scaled.c) は既存の自作コードの分割と独自実装で MIT。本体は両 CPU のサーバー側 ELF に静的に含める。MSIMG32 は自作の転送先を列挙する論理モジュール。外部 DLL や素材は配布しない。単体試験は検査用の Linux ELF のみに含める。

2026-12-27。縦横の各方向の色の寄与と、24 bpp・32 bpp で同じ図柄を描く場合の [自作試験](../tests/ghcolumn/probe.h) 20 組 40 本。入力の DIB も読み直して変更がないかを調べる。上記と同じ LLVM 18.1.3、CRT なし。KERNEL32・GDI32 の関数名と自作 DEF を両 ISA で照合。追加の配布物はこの MIT の検査用 PE と自作ソースだけで、本体と OCI の依存関係に変更はない。

### 絵工房

2026-12-27。[絵工房](../tests/stamp/client.c) の山と電車、画面、文言、BMP の読み書き、送受信と Windows 比較用検査器は自作 MIT。[ビルド](../tools/stamp-probe) には上記の LLVM 18.1.3 と既存の自作宣言・DEF を使う。両 ISA とも CRT なし。全 import を KERNEL32、USER32、GDI32、MSIMG32 の自作 DEF と照合した。x64 の画面を手前にするための SetForegroundWindow だけが x64 専用。ライブラリ本体、OS のヘッダー、画像素材は取り込まない。PE は検査用の共通成果物で、通常版 OCI と試験版 OCI のどちらにも入れない。

2026-12-27。[異なる倍率](../tests/gha23) と [2 色の位置・画面境界](../tests/ghshiftx/pair.h) の観測に自作 PE 20 組 40 本を追加。従来の自作宣言、LLVM 18.1.3 と自作 DEF を使い、両 ISA の import が KERNEL32、GDI32 の既存関数のみであることを確認。CRT・追加素材なし、自作 MIT で検査用ソースと PE のみ配布する。

2026-12-27。高倍率、境界、斜線と格子を [位置と前景色を変えて比較](../tests/ghbmain/pattern.h) する自作 PE 20 組 40 本。既存の LLVM 18.1.3 と自作宣言で CRT なし。KERNEL32・GDI32 のみを参照することを全 PE で自作 DEF と照合した。素材追加なし、検査用ソースと PE は自作 MIT。

2026-12-27。[市松模様の隣接色・境界と倍率](../tests/ghcnear/cells.h) を変更する自作試験 16 組 32 本。従来と同じ LLVM 18.1.3、自作 MIT の C と DEF。両 ISA のインポート名を自作定義と照合し、KERNEL32・GDI32 の範囲で CRT なし。追加の外部素材なし。

2026-12-27。[HALFTONE](../src/halftone.h)、[交互に現れる 2 色の判定](../src/descreen.h)、[異なる方向の拡大縮小](../src/mixedscale.h)、[描画の単体試験](../tests/scaled.c) は公開 API と自作画像の観測から自作した MIT の C。数学ライブラリや外部の画像処理コードは使わない。`observed.txt` は自作 PE で採取した色、状態、戻り値等の数値、`expected.txt` は手元の同じ検査項目。絵工房の [セッション試験](../tests/stamp-tenants)、[ファイル検査](../tests/stamp/verify.h)、画面のハッシュ値と操作手順は自作。ホスト側の試験専用で、配布用 OCI に含めない。既存のフォントと実行環境の条件に変更なし。

### スレッドごとの非同期プロシージャ呼び出し

2026-12-27。[自作の宣言と C](../tests/apcqueue) と [従来のビルド手順](../tools/class-probe) で 12 組 24 本の署名なし検査用 PE を生成。LLVM 18.1.3、CRT なし。両 ISA のインポートを全件照合し、自作した KERNEL32 と ntdll の DEF 内の関数だけであることを確認。各プロセスの作成したスレッドと非公開のイベントを使用。テストソース、PE、比較用の数値は本体と同じ MIT。追加の外部部品、OCI への同梱なし。

2026-12-27。[通知の待ち行列](../src/apc.h)、[呼び出しと復帰](../src/apcframe.h)、[待機の中断](../src/sync.h)、[スレッド選択](../src/scheduler.h) は公開仕様と自作試験に基づく MIT の独自実装。両 ISA のサーバー側実行ファイルに組み込む。ホスト側の追加ライブラリ、生成コードの取り込み、外部のスレッド実装なし。比較用 PE と単体試験はサーバー用バイナリには含めない。

### ファイルの完了通知の比較

2026-12-27。[自作 Win32 宣言と専用ファイルの C](../tests/exwrite) 12 組 24 本。検査用に既存 LLVM 18.1.3 と自作 KERNEL32.def を使った。取り込むインポート名を両 ISA で比較し、自作の関数一覧のみで CRT なし。ソース、PE は MIT。通常ファイルだけを試験ごとの空の作業領域に作成し、終了前に削除。ツール、第三者のコードや画像、配布物の範囲に変更なし。

### 通常ファイルの非同期 I/O と NT からの照会

2026-12-27。仲介側のファイル完了状態、イベント検査、ゲストの構造体処理と完了関数の実装は自作 MIT。外部ライブラリや DLL を使用しない。既存の Ubuntu LLVM 18.1.3 をビルド時のみ使い、[NT 側の検査用宣言](../tests/ioevent/api.h) と各 C から 16 組 32 本の検査 PE を生成した。自作の KERNEL32 と ntdll の定義ファイルによりインポートを限定し、`llvm-readobj --coff-imports` で両 ISA の参照先の一致を確認。配列初期化で生じた `memset` 未解決は必要文字だけを設定して解消。CRT やツール側の補助ルーチンは追加していない。検査用 PE と 96 語の自作試験結果の配布範囲は従来どおり。

### NT 完了関数の配置と I/O 完了ポートの試験

2026-12-27。[NT 完了関数](../tests/ioevent/api.h) を使う 6 組に `IO_COMPLETION_ALIGNMENT=16` の構成を追加し、同じ条件で [1 回の呼出し](../tests/ioalign) を検査する。引数と所有する構造体のアドレスを比較し、構造体は自分の変数から読む。[イベントとファイル](../tests/iostate) と [完了ポート](../tests/qcpost) 20 組も自作。既存 LLVM 18.1.3 のみで各 PE を作成し、自作 DEF から参照可能な DLL 名と関数名を対にして両 ISA のインポートと照合。CRT、第三者コード、配布ツールの追加なし。

### 完了ポートの仲介と非同期のパイプ試験

2026-12-27。[完了ポート](../src/completion.h)、[待機とデータ転記](../src/portapi.h)、[試験](../tests/completion.h) は自作 MIT。新たなライブラリやサーバー側の素材なし。[完了の追加試験](../tests/qdzero) 6 組と [名前付きパイプ](../tests/aqopen) 22 組は KERNEL32 の自作宣言を使用し、LLVM 18.1.3 で 56 本の検査 PE を生成した。両 ISA で DLL 名と関数を照合し CRT 参照なし。名前付きパイプは自分の PID を含むローカル名に限定し、既存の同名インスタンスを再利用しない。公開コードおよび検査 PE は MIT のまま。

### パイプの保留と取り消し

2026-12-27。[ゲスト側](../src/pipeasync.h)、[仲介側](../src/pipepending.h)、[単体試験](../tests/pendingpipe.h) は自作 MIT。追加依存なし。[自作 PE 間の通信](../tests/asrequest) 2 組、[取り消しなどの観測](../tests/arcancel) 17 組、[NT からの読み書き](../tests/anwait) 14 組は既存の LLVM 18.1.3 を使い、各ソースを各 ISA に 1 回ずつ変換。66 本の CRT なし PE が参照する DLL と関数は自作の宣言と照合し、KERNEL32 と ntdll のみ。テスト用バイナリを MIT でソース配布に含める。Windows のライブラリ、ヘッダー、アイコンや実行コードの取り込みはない。

### NT の通知とメッセージ待機の試験

2026-12-27。自作の [状態とコンテキストの分離](../src/portapi.h)、[通知順の追加試験](../tests/axall) 12 組と [メッセージ待機の試験](../tests/mwempty) 29 組は MIT。既存の LLVM 18.1.3 で両 ISA 用を各 1 回生成。各組で DLL 名とインポートを比較した。82 本とも CRT は参照せず、自作宣言の KERNEL32、ntdll、USER32 の範囲内。Windows 配布ファイルやコールバックのサンプルコードは未使用。サーバー配布物に新規の第三者部品なし。

### メッセージ待機と回覧板

2026-12-27。[待機処理](../src/msgwait.h)、[追加の境界試験](../tests/myquit) 15 組と [回覧板](../tests/courier) は本体と同じ自作 MIT。既存の Ubuntu LLVM 18.1.3 で各ソースを ISA ごとに 1 回ずつ生成。32 本は CRT なし。インポートと自作の宣言を照合し、境界試験は KERNEL32、USER32、回覧板ではこれに GDI32、IMM32 を加えた範囲。回覧板は x64 側がパイプを作り ARM64 側が開くため両者の関数集合に差がある。PE は試験配布に含み、サーバーへの導入時は別途 ConfigMap で渡す。画面は既存の表示用フォントと自作の線・塗りで構成。追加の第三者依存、SDK のソース断片、Microsoft の配布物なし。

### ディレクトリ変更通知の試験

2026-12-27。[テスト用の宣言](../tests/fdadd/api.h) と 29 組の試験ソースは自作 MIT。[ReadDirectoryChangesW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw) と [通知レイアウト](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-file_notify_information) は仕様を参照。既存の Ubuntu LLVM 18.1.3 で各ソースと ISA につき 1 回生成し、58 本とも自作の KERNEL32 宣言内で両 ISA のインポートが一致。CRT、SDK 由来の実装、第三者のコードや配布物の追加なし。ソースと併せて試験配布に含める。

### 終了要求とフォルダー操作の追加比較

2026-12-27。自作 MIT の [退出要求と既読状態](../tests/mzquitonly) 22 組、[通知の残り方](../tests/febatch) と [同期要求](../tests/fesync) を含む 21 組。Ubuntu LLVM 18.1.3 で 86 PE を各 1 回生成し、同組の両 ISA のインポート一致と自作宣言への限定を照合した。KERNEL32 と USER32 だけを参照する CRT なしの試験配布。追加依存なし。

### 変更の通知と別プロセスでの受信

2026-12-27。[ディレクトリ監視](../src/directorywatch.h)、[フォルダー移動](../src/dirmove.h)、[単体試験](../tests/watch.c)、[通知だけを待つ PE](../tests/fnbasic) 17 組と [発行側](../tests/fwput)、[受信側](../tests/fwlisten) は自作 MIT。既存の Ubuntu LLVM 18.1.3 で 19 ソースを ISA ごとに 1 回ずつ変換。38 本すべて CRT なしで KERNEL32 の自作宣言と照合し、各組で ISA をまたいでインポートが一致。試験用 PE はソース配布に含め、追加の外部実装、監視用のホストライブラリ、データの同梱なし。

### 共有書庫の実行ファイル

2026-12-27。自作 MIT の [文書編集](../tests/shelf/client.c)、[画面描画](../tests/shelf/paint.h)、[保存](../tests/shelf/storage.h)、[検査処理](../tests/shelf/verify.h) と定義ファイル。既に確認した Ubuntu LLVM 18.1.3 をビルド専用に使用。[x64 と ARM64](../tests/shelf/SHA256SUMS) を各 1 回生成。CRT、SDK、純正の DLL、外部のライブラリや素材を追加せず。インポート 56 種を自作定義の関数名と照合した。東京店だけが初期フォーカスに SetForegroundWindow を使う。両 PE は試験用のリポジトリと明示的に生成する専用 ConfigMap に含まれる。サーバー側 OCI と閲覧側に PE を同梱しない。

### 拡張された変更通知の観測

2026-12-27。自作 MIT の [検査コードと定義](../tests/fxadd) を使う 29 組（拡張形式のほか、従来形式と削除時の対照試験を含む）。確認済みの Ubuntu LLVM 18.1.3 で両 CPU 用に各 1 回生成し、58 PE のインポート 27 種を自作 KERNEL32 定義と照合。従来と同じ試験用配布範囲。新しい依存、SDK ヘッダー、CRT、DLL の取り込みなし。

### レジストリの変更通知

2026-12-27。自作の [使い捨てキー用の宣言と試験](../tests/rnvalue) 29 組を MIT で追加。Ubuntu LLVM 18.1.3 による 58 PE の生成は各 1 回。既存と同じ自作宣言と関数名だけの DEF を使い、インポート 24 種を照合した。SDK、CRT、純正部品の取り込みはない。試験専用で、OCI や利用者に配る素材に含めない。比較用 Windows では `-DisposableRegistry` の明示時だけ一時キーを作り、既存のキーは使用しない。

### 変更記録、ハンドル、プロセス間のレジストリ通知

2026-12-27。自作 MIT の [形式とサイズの試験](../tests/fyshort) 29 組（58 PE、インポート 21 種）、[複製時の権限の試験](../tests/hdwait) 15 組（30 PE、18 種）、[書き手](../tests/kwput) と [読み手](../tests/kwread)（4 PE、17 種）。確認済みの Ubuntu LLVM 18.1.3 で各 CPU 向けに各 1 回生成し、インポートは自作 C と DEF の宣言と照合。新たな依存はなく、SDK、CRT、他のライブラリや Windows 由来のバイナリと素材は組み込んでいない。いずれも試験用で OCI と顧客配布物の対象外。

### レジストリの型とファイルの割り当て境界

2026-12-27。自作 MIT の [型と容量の比較](../tests/gvword) 37 組（74 PE、インポート 12 種）と [名前長別の割り当てと変更通知](../tests/fzwide1) 41 組（82 PE、20 種）。Ubuntu LLVM 18.1.3 で各 CPU 版を 1 回ずつビルドした。自作 C、ヘッダー、DEF だけを入力とし、実際のインポートを照合。従来と同じ試験専用の配布範囲。追加の依存、SDK、CRT、Windows 由来のコード・バイナリや素材はない。

### 型を指定した読み取りと短い名前の境界

2026-12-27。自作 MIT の [レジストリの再試験](../tests/gwoutputs) 29 組（58 PE、インポート 12 種）と [短い名前等での比較](../tests/rzshortone) 40 組（80 PE、14 種）。確認済みの Ubuntu LLVM 18.1.3、既存の自作 C ヘッダーと DEF で各 CPU 版を各 1 回生成し、両版のインポートと許可した宣言を照合した。新規の外部依存はなく、SDK、CRT、他のバイナリも取り込んでいない。試験専用、OCI と顧客への配布物には含めない。

### 文字列の保存とストリームの履歴

2026-12-27。自作 MIT の [Win32/NT の値設定比較](../tests/gxterm) 16 組（32 PE、計 12 インポート）と [ファイルの拡大・縮小・改名](../tests/ryresize) 48 組（96 PE、計 17 インポート）。各 2 版を確認済みの Ubuntu LLVM 18.1.3 で各 1 回生成した。自作 C と DEF だけを使用し、両版の COFF インポート一致と宣言リストを照合した。SDK・CRT のリンク、第三者 DLL の取り込み、新たな外部依存はない。試験用で、OCI、顧客向け成果物には含めない。

### 仕事の流れ、共有メモリと追加のストリーム試験

2026-12-27。自作 MIT の [仕事の流れ](../tests/kanban) と [4 プロセスの同期](../tests/quartet) 各 2 PE では、それぞれ 46 種、13 種のインポートを確認した。[拡張方法別の割り当て](../tests/rsend) 28 組 56 PE も自作で、12 種を確認した。Ubuntu LLVM 18.1.3 の確認済みツールによる各 ISA 1 回の生成で、両版のインポートを自作 DEF と照合した。追加依存、SDK、CRT、Windows 由来の部品はない。成果物は試験用。デスクトップ試験では 2 本の PE を ConfigMap で配り、OCI 内の既存 OFL フォントを使う。フォントの許諾文と表示は変更していない。

### 窓の順序と再書き込みの試験

2026-12-27。自作 MIT の [窓の検索](../tests/zgroup) 2 PE と [再書き込み時の割り当て](../tests/ruzero) 28 組 56 PE を追加。確認済みの Ubuntu LLVM 18.1.3、独自宣言と DEF、`tools/class-probe` の `-Oz -ffreestanding -nostdinc`、`/nodefaultlib` を使用。自作の C ヘッダーだけを取り込み、両形式のインポートが一致し、各 21 種（KERNEL32、USER32）と 12 種（KERNEL32）が指定した関数に限られることを確認した。各版と SHA-256 は試験ディレクトリに保管。実行時や顧客向けイメージに試験 DLL や比較用の Windows ファイルを加えていない。比較用の仕分け箱の EXE・DLL は既存の同じ PE を再利用した。

### ファイル割り当ての指定

2026-12-27。自作 MIT の [事前確保、縮小、権限と寿命](../tests/rvbase/api.h) 22 組、44 PE。前項と同じ Ubuntu LLVM 18.1.3 と `tools/class-probe` を使用した。自作 C・DEF と `-ffreestanding -nostdinc /nodefaultlib` により CRT・SDK を使わず、取り込みは自作ヘッダーのみ。両 CPU でインポートが一致し、16 種すべてが KERNEL32・NTDLL 用に宣言した関数であることを確認。版、ハッシュ、公開範囲は試験ソースと同じ。Windows 純正 DLL は配布しない。

### デスクトップの一括配置と連続した書き込み

2026-12-27。[一括配置用の自作 C](../tests/deskpack/setup.c) と [生成手順](../tools/deskpack-probe) は MIT。既存の自作 `kanban`、`quartet`、`zgroup` の各 2 EXE と `modules` の 2 EXE・2 DLL を SHA-256 検査後にバイト配列として取り込む。各ファイル由来のコード、データは従来の許諾通りで合計 50,688 バイト。両方のインストーラー内にそれぞれの原本がちょうど 1 個含まれ、インポートは自作 DEF の KERNEL32 の 11 関数に限られることを確認した。生成物は [2 個のハッシュ](../tests/deskpack/SHA256SUMS) で管理する。試験配布では別個の ConfigMap が配置先。OCI に組み込まない。

[連続書き込みと確保量の試験](../tests/rwbase/api.h) 24 組、48 PE は自作 MIT。両版の 15 種のインポートと KERNEL32・NTDLL 用の宣言を照合済み。上記の 2 種類はともに確認済みの Ubuntu LLVM 18.1.3、`-Oz -ffreestanding -nostdinc`、`/nodefaultlib` で各構成を 1 回ずつ生成した。SDK、CRT、抽出した Windows のファイル、追加のリンク依存はない。試験・開発用で顧客向け配布は行わない。

2026-12-27。[容量試験](../tests/capvol) の 2 PE は KERNEL32 と NTDLL の計 17 関数、[配置](../tests/wpbase/api.h) の 48 PE と [表示遷移](../tests/wqbase/api.h) の 56 PE は KERNEL32 と USER32 の各系列計 21 関数を自作 DEF と照合した。すべて自作 MIT。確認済み Ubuntu LLVM 18.1.3 と [既存の生成手順](../tools/class-probe) で `-Oz -ffreestanding -nostdinc` と `/nodefaultlib` を使用。各構成各 ISA につき 1 回生成、試験用にハッシュを記録した。CRT、SDK、純正 DLL のコードや追加の外部部品は含まず、OCI や顧客向けの配布には含めない。

2026-12-27。[付箋](../tests/sticky) と [画面端の描画](../tests/edgeview) は自作 MIT で各 2 PE。KERNEL32、USER32、GDI32 の各 46・24 関数を確認した。[表示状態の追加観測](../tests/wrbase/api.h) は 35 組 70 PE、[モニター照会](../tests/wmarea/api.h) は 26 組 52 PE で、KERNEL32、USER32 の各 23・22 関数を確認した。全構成について両 ISA のインポートを自作 DEF と照合した。確認済み Ubuntu LLVM 18.1.3 と `tools/class-probe` の `-Oz -ffreestanding -nostdinc`、`/nodefaultlib` で 1 回ずつ生成し、ハッシュを保存した。既存の自作ヘッダーと C ソースのみで、追加のライブラリ、SDK、CRT、Windows 由来の部品は使用していない。配布範囲は開発・試験用。付箋の表示には既存の OFL フォントをホストから指定する。顧客向け配布物や OCI に新しい部品は含めない。

2026-12-27。[窓の照会](../tests/viewpeer/client.c) は 2 PE・27 関数、[DPI と窓枠](../tests/dzbase/api.h) は 39 組 78 PE・19 関数、[システムコマンド](../tests/wybase/api.h) は 14 組 28 PE・21 関数。いずれも KERNEL32 と USER32 のみをインポートする。[拡大表示を加えた付箋](../tests/sticky/draw.h) は 2 PE・46 関数で GDI32 も使用。自作 MIT の C と DEF を前項と同じ Ubuntu LLVM 18.1.3 の構成で各 1 回生成。両 ISA の実際のインポート一覧と自作の宣言を照合し、同じ版の PE を両ホストに渡す。新しい外部ソース、ライブラリ、画像、生成テンプレートはない。開発と比較試験のみで OCI と顧客向けの配布対象外。

### 枠付きの窓、予定表、メニューの照会

2026-12-27。すべて独自の C、宣言、DEF と試験手順。プロジェクト本体と同じ MIT でソース及び試験用 PE を配布する。既確認の Ubuntu LLVM 18.1.3-1ubuntu1 のみで `tools/class-probe` を使い、`-Oz -ffreestanding -nostdinc`、`/nodefaultlib /timestamp:0` と自作のインポート定義で各 ISA につき一度生成した。各ディレクトリの SHA-256、llvm-readobj によるインポート一覧、両 ISA の差分と DEF の範囲を照合した。

| 自作試験 | 組数 | PE 本数 | 宣言した DLL から実際に使う関数の種類 |
|---|---:|---:|---|
| [外枠](../tests/ncbase/api.h) | 52 | 104 | KERNEL32、USER32 の 22 |
| [DPI の幅と丸め](../tests/dmbase/api.h) | 43 | 86 | KERNEL32、USER32 の 8 |
| [メニュー構造](../tests/sybase/api.h) | 48 | 96 | KERNEL32、USER32 の 27 |
| [枠の境界とアプリ指定の寸法](../tests/nxbase/api.h) | 53 | 106 | KERNEL32、USER32 の 16 |
| [自作メニューの寿命と操作](../tests/msbase/api.h) | 58 | 116 | KERNEL32、USER32 の 40 |
| [冬の予定表](../tests/almanac/client.c) | 1 | 2 | KERNEL32、USER32、GDI32 の 34 |

生成物には Windows の DLL 本体、SDK ヘッダー、CRT、メニュー文字列や画像など Windows から取り出した資源を含めない。メニュー試験の出力は自作窓に対する数値、論理値、エラーのみ。枠と記号は自作の描画コード、文字は既確認の IB16 と OFL 表示を利用する。試験用 PE は提供用のランタイム OCI に組み込まない。参照した仕様や命令記述のコードは転記していない。ランタイムの新規依存はない。

### 交換カード、メニュー資源、キー表

2026-12-27。すべて自作 MIT の C、DEF、RC、試験手順。生成は [既確認のビルド専用 Ubuntu LLVM 18.1.3-1ubuntu1](../tools/toolchain) と [共通のビルド手順](../tools/class-probe)。リソース用の llvm-rc も同じビルド専用パッケージに含まれる。ソース、試験用のゲスト PE と観測値を配布し、ホストのビルドツールと中間の OBJ、LIB、RES は配布しない。

| 試験 | 組数 | PE 本数 | 両 ISA で確認したインポートの種類 |
|---|---:|---:|---|
| [交換カード](../tests/indexcards/client.c) | 1 | 2 | KERNEL32、USER32、GDI32 の 54 |
| [固定枠の位置と寸法](../tests/nybase/api.h) | 14 | 28 | KERNEL32、USER32 の 12 |
| [メニュー資源とキーの配信](../tests/mrbase/api.h) | 64 | 128 | KERNEL32、USER32 の 48 |
| [メニュー座標と窓移動](../tests/mbbase/api.h) | 22 | 44 | KERNEL32、USER32 の 27 |

[日本語メニューとキー](../tests/mrbase/app.rc) は自作。`/no-preprocess /X /C 65001` を使い、Windows SDK、標準のアイコンやメニュー、言語パックを取り込まない。生成した RES を同じビルド内の両 ISA で共有し、各 PE のインポートを llvm-readobj で検査して DEF と照合した。コンパイラー生成の ARM64 ST1 は自作プログラムの機械語。命令の動作を独自実装した。第三者の CPU 実装、リンク対象、配布素材に追加はない。既存の IB16 と OFL の配布条件を継続する。

### 階層メニューと右クリック

2026-12-27。すべて本プロジェクトで新規に記述した MIT の C、ヘッダー、DEF、RC、シェルとブラウザーコード。使用した LLVM は上記の Ubuntu 18.1.3 系ビルド専用環境。同一リビジョンの各試験を [class-probe](../tools/class-probe) で ISA ごとに 1 回生成し、両 ISA のインポートを照合した。CRT、Windows SDK のヘッダー、既存の DLL や画像を取り込まない。ショートカット版と右クリック版は同じ自作 [日本語リソース](../tests/cardkeys/app.rc) を使う。その他の追加試験は資源なし。外部依存の追加・更新なし。

| 自作の対象 | 組数 | PE 数 | 参照する DLL 名と異なるインポートの合計 |
|---|---:|---:|---|
| [ショートカット版](../tests/cardkeys) | 1 | 2 | KERNEL32、USER32、GDI32 の 57 |
| [右クリック版](../tests/cardpopup) | 1 | 2 | KERNEL32、USER32、GDI32 の 60 |
| [未表示時の座標と項目 ID](../tests/mgbase/api.h) | 18 | 36 | KERNEL32、USER32 の 26 |
| [ポップアップの通知](../tests/tkbase/api.h) | 16 | 32 | KERNEL32、USER32 の 23 |

生成した PE はリポジトリの試験用。交換カードは指定されたときだけサーバーの ConfigMap にも入る。ブラウザーに渡す操作用コードは MIT の自作部分。取り込み、参照、生成に第三者の新規コードや素材は使わない。

### 注文票のキーボード操作とポップアップの境界

上記と同じ Ubuntu LLVM 18.1.3（1ubuntu1）で、既存の自作ヘッダー、C と .def から生成した試験用 PE。自作部分は MIT。既定ライブラリ、標準ヘッダー、スタートアップコードを使わず、両 ISA の PE のインポートを確認した。サーバーとブラウザーに新しい依存はない。

| 自作の対象 | 組数 | PE 数 | インポート |
|---|---:|---:|---|
| [窓のキー処理](../tests/dgbase/api.h) | 77 | 154 | KERNEL32、USER32 計 25 種 |
| [未表示メニューの端](../tests/gebase/api.h) | 8 | 16 | KERNEL32、USER32 計 17 種 |
| [注文票](../tests/formnav) | 1 | 2 | x64 は 44 種、ARM64 は 43 種。両方で IsDialogMessageW を呼ぶ |

[ダイアログ用の自作試験](../tests/dibase) は 36 組 72 PE、KERNEL32 と USER32 の 33 種のインポートを使用する。[モードレスの注文票](../tests/formdlg) は x64 が 45、ARM64 が 44、[モーダルの注文票](../tests/formmodal) は 42 と 41。注文票は従来の 4 DLL 名を使う。全て上記と同版の [ツール確認](../tools/toolchain) を経て生成する。図形、文言、構成と関数名は自作。llvm-rc に渡す [確認用](../tests/dibase/app.rc) と [注文票用](../tests/formdlg/app.rc) の RC は数値と文字列のみで、プリプロセッサと既定インクルードを無効にしている。組み込む .res は自作のテンプレートのバイト列。PE には SDK、CRT、Windows 資産を含まない。注文票の表示にはランタイムが既存の IB16 を別に読み、サーバー配布には従来の OFL 表示を保つ。

[タイマーの試験](../tests/dtbase) は自作 C、既存の自作 API 宣言、.def を使う MIT の試験用コード。17 組 34 PE、両 ISA 合計で KERNEL32 と USER32 の 20 種の関数を参照する。同じ Ubuntu LLVM 18.1.3（1ubuntu1）で生成し、既定ライブラリなしのインポートを検査した。測定は既存の自作 Linux 用測定器。記述子の処理は Linux の既存 syscall を使い、ホストのパッケージやサーバー、クライアントへの新たな同梱物はない。

[メッセージボックス試験](../tests/bxbase/api.h) の 28 組 56 PE は自作 MIT の C と DEF を同じ LLVM 18 で生成した。両 ISA の `llvm-readobj --file-headers --coff-imports` を確認し、KERNEL32 と USER32 の計 24 種のみ。DLL 本体や CRT は同梱しない。文字は既存の IB16、[マーク](../src/boxpaint.h) は独自の矩形描画を使い、純正アイコンを含めない。新規の第三者依存はない。

2026-12-27。[確認付き注文票](../tests/formreview) は既存の自作注文票と RC を再利用する MIT の自作 PE。LLVM 18 の既確認ツールで両版を 1 回ずつ生成し `llvm-readobj` でヘッダーとインポートを確認した。KERNEL32、USER32、IMM32、GDI32 の計 43 種。新しい [子窓の観測試験](../tests/bxinspect) は自作 C と DEF、KERNEL32、USER32 の計 20 種。既存のゲストバイナリを変更せず追加。DLL、CRT、画像や外部パッケージの取り込みはない。

2026-12-27。追加の [OK ボタン操作](../tests/bxclickok)、[ANSI 窓](../tests/awbase) 53 組、[日本語 CP932](../tests/awjp) はいずれも自作 MIT の試験用 C と既存または自作の DEF。既確認の LLVM 18 で生成し、両 ISA の PE ヘッダーとインポートを確認。KERNEL32 と USER32 のみ、各 18、25（53 組の和集合）、22 種。変換処理は本体の既存表を再利用。第三者の DLL、CRT、変換表の追加はない。

2026-12-27。[文字の配置・表示](../tests/txbase/api.h) は 40 組の通常試験と [日本語 1 組](../tests/txjp)。自作 MIT の C、.def、既存の自作 DIB 試験、同じ LLVM 18 のビルド専用ツールを使用。両 ISA のインポートを照合し、通常の和集合は KERNEL32、USER32、GDI32 の 24 種、日本語は同じ 3 DLL の 19 種。画素比較はメモリ DC 内で完結し、純正フォント、描画ビットマップ、DLL、CRT の取り込みなし。[属性失敗](../tests/ntattr) の自作 PE は KERNEL32 と ntdll の 13 種。文字の配置、送信の分割、PowerShell の一時領域設定は独自実装。外部依存の変更なし。

2026-12-27。[ANSI クラス](../tests/cabase) 36 組と [CP932 の試験](../tests/cajp) 1 組は独自の MIT の C、DEF と既確認の LLVM 18 を利用。両 ISA のインポートは KERNEL32 と USER32 の範囲で、通常分の和集合 42 種、日本語 23 種。[折り返しと下端](../tests/txedges) は同じツールと自作の描画試験を使い、KERNEL32、USER32、GDI32 の 12 種。新しい配布部品はない。`observed.txt` 等は自作 PE が出力した数値のみ。

2026-12-27。[以前の窓関数を呼び出す試験](../tests/cswindowaa/api.h) 20 組は自作の C と既存の自作 DEF。KERNEL32、USER32 の 29 種を確認。[別名試験](../tests/volnames/client.c) は自作の C と DEF で KERNEL32 の 9 種。いずれも既確認の LLVM 18 による CRT なしの 2 種の PE を照合した。記録表は自作 PE の数値で、実行時にランタイムは読まない。手続き変換とボリュームの実装は自作 MIT。依存の追加・変更なし。

### ANSI のメッセージ配送とファイル拡張の境界

2026-12-27。以下はいずれも MIT の自作 C と自作の定義ファイルを既確認の LLVM 18 でビルドした CRT なしの試験用 PE。x64 と ARM64 のヘッダー、インポートとハッシュを検査した。インポート先は実行時に本プロジェクトの実装へ解決する。純正 DLL、CRT、第三者のソース、追加の素材は含まない。両 ISA の実行用イメージの依存に変更はない。

- [メッセージキュー](../tests/cqbase) 24 組、[CP932](../tests/cqjp) 1 組、[保存した窓関数の同一性](../tests/ctabase) 8 組。KERNEL32、USER32 の合計は各群で 28、17、24 種。
- [割り当ての境界](../tests/rjjzero/api.h) 48 組と上限試験 1 組。既存のビルド規則と同じ DEF からリンクし、実際のインポートは KERNEL32 の 9 種。
- [ことづて CP932 版](../tests/post932) は既存の自作アプリを共用。KERNEL32、USER32、GDI32、IMM32 の x64 版 52 種、ARM64 版 51 種。最初に窓を前面へ出す x64 版だけが SetForegroundWindow を参照する。フォントは既存の IB16 と表示条件を継続使用する。

### キュー時刻と試験用のローカル転送

2026-12-27。[終了通知の 8 組](../tests/qtbase/api.h) は自作の C、既存の自作 DEF に Sleep を加えた試験用 PE。既確認の LLVM 18 で生成し、両 ISA とも KERNEL32、USER32 合計 20 種の範囲でインポートを確認。静的な [転送試験用 ELF](../tests/browser-link.c)、[切断試験](../tests/seatinput.c)、[比較処理](../tests/growth.ps1) は自作 MIT。転送器は検査用ワークステーション専用であり OCI、ブラウザーへの配信物、ランタイムには含めない。

[比較先の確認](../tools/client-basis) は既設のパッケージ情報と原文のハッシュを読む。ブラウザーやドライバーの導入、実行、配布を行わない。GitHub の [Ubuntu 24.04 イメージ](https://github.com/actions/runner-images/blob/ubuntu24/20261129.29/images/ubuntu/Ubuntu2404-Readme.md) は Firefox 161.0 を記載し、[構築元](https://github.com/actions/runner-images/blob/ubuntu24/20261129.29/images/ubuntu/scripts/build/install-firefox.sh) は Mozilla Team の PPA を示す。[Firefox の権利説明](https://www.mozilla.org/en-US/about/legal/terms/firefox/) と [MPL 2.0 原文](https://www.mozilla.org/en-US/MPL/2.0/) を確認済み。環境ごとの実際の版と由来は別に照合する。

### 閲覧側の比較機と配布の範囲

2026-12-27。[自作の比較用起動処理](../tests/client-policy.c)、[通信処理](../tests/browser-wire.sh)、[操作と画素照合](../tests/browser-page.js) は MIT。起動処理は本体と同じ LLVM 18 で両 Linux 用の外部ライブラリを使わない静的 ELF にする。いずれも試験ソースとして公開し、OCI、ゲスト PE、ブラウザーへ通常配信するファイルには加えない。実行に新たなパッケージ、ドライバー、ライブラリの導入はない。

| 外部の比較先 | パッケージと収録元 | 観測・照合 |
|---|---|---|
| [Ubuntu 24.04 x86-64](https://github.com/actions/runner-images/blob/ubuntu24/20261129.29/images/ubuntu/scripts/build/install-firefox.sh) | Mozilla Team PPA の firefox `161.0+build1-0ubuntu0.24.04.1~mt1`、[上流の版](https://archive.mozilla.org/pub/firefox/releases/161.0/source/) | [取得した値](../tests/client-x86_64.txt)、[観測ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52164604323/job/161305221169) |
| [Ubuntu 24.04 ARM64](https://github.com/actions/runner-images/blob/ubuntu24-arm64/20261213.212/images/ubuntu/scripts/build/install-firefox.sh) | Mozilla Team PPA の firefox `162.0+build1-0ubuntu0.24.04.1~mt1`、[上流の版](https://archive.mozilla.org/pub/firefox/releases/162.0/source/) | [取得した値](../tests/client-aarch64.txt)、[観測ジョブ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52164604323/job/161305220851) |

[161 の原文](https://github.com/mozilla-firefox/firefox/tree/FIREFOX_161_0_RELEASE/toolkit/content/licenses) と [162 の原文](https://github.com/mozilla-firefox/firefox/tree/FIREFOX_162_0_RELEASE/toolkit/content/licenses) は両方とも Git ツリー `8a10a871a774b35535df013f0f2339de5dd87fb0`。許諾文の 70 件の blob 識別子を照合。ソースの [MPL 2.0](https://www.mozilla.org/en-US/MPL/2.0/)、[実行形式の利用条件](https://www.mozilla.org/en-US/about/legal/terms/firefox/)、[同梱ライブラリの表示](https://github.com/mozilla-firefox/firefox/blob/FIREFOX_162_0_RELEASE/toolkit/content/licenses/lgpl.html) は本体の MIT とは別に扱う。ブラウザー自身が利用する LGPL の共有物などもある。既設の閲覧製品を別プロセスで操作するだけで、これらのコード、プロファイル、ロゴ、素材、生成物は一切取り込まず、リンク、改変、複製配布もしない。結果として得るのは自作描画の一致判定と数値だけ。製品全体やそのオプションの組み込み許可を意味しない。

[比較先の確認](../tools/client-basis) で取得元イメージ、ソース版とリビジョン、パッケージの許諾表示、実体、libxul、直接の NEEDED 名を照合する。未登録のイメージではブラウザーの試験を未検証と表示して起動しない。登録済みでいずれかが変われば CI を失敗させる。これは比較対象の識別用で、外部の OS 全体や動的にロードされる任意の部品まで同一であることの証明には使えない。

### 整数 SIMD の追加試験

2026-12-27。[自作 C と両 ISA のアセンブリ](../tests/lanes) から [既確認の Ubuntu LLVM 18.1.3](../tools/lanes-probe) で PE を生成した。両 ISA の既定の Windows ABI を使い、CRT、外部インクルード、intrinsics ヘッダー、初期化コード、既成のベクトル処理は使わない。[既存の自作 DEF](../tests/kernel32.def) から生成したインポート表は GetStdHandle、ReadFile、WriteFile、ExitProcess だけで、両 PE の実体を確認した。ソース、固定値、PE、スカラー検査と命令実装は MIT。PE は適合試験の配布物に含み、提供用 OCI と閲覧側には入れない。新規の第三者依存はない。

### 保存先の識別とセッション単位の配置

2026-12-27。`src/statescope.h` と保存形式、`tools/tenant-plan`、`tests/state-scope`、`tests/pod-scope` の原文と試験は本体の MIT。既存の自作テンプレート、Bash と標準のホスト用検査コマンドを使用し、追加のライブラリ、ツール、生成コードや素材を取り込まない。ラベル検査を含む両 ISA のサーバー側静的 ELF を既存の OCI に収録する。Kubernetes v1.38 の公開 API を参照して独自に YAML を出力する。クラスタ、CNI、CSI やそのクライアントを同梱しない。顧客配布物の変更なし。

### 時差と日付変更の比較試験

2026-12-27。[日時と規則の型、手続き宣言](../tests/tzseason/api.h)、[インポート宣言](../tests/tzseason/kernel32.def)、`tzseason`、`tzdates`、`tzprofile`、`tzex` の入力と検査処理は自作 MIT。Microsoft の公開 API を参照し、Windows SDK、レジストリの抽出物、タイムゾーンデータファイルや外部ライブラリは使用しない。上記と同じ Ubuntu LLVM 18.1.3、`tools/class-probe tzseason tzdates tzprofile tzex` で設定ごとに 1 回生成。全 8 PE で `llvm-readobj --coff-imports --file-headers` を確認し、インポートは自作 DEF で指定した KERNEL32 の関数のみ。CRT、DLL 本体なし。既存 LLVM の生成物に関する扱いを適用し、テスト専用にソース、PE と SHA-256 を保存。配信用 OCI と顧客のデスクトップにテストを追加しない。

### API セットの名前と時刻の追加観測

2026-12-27。`ascore`、`asfiles`、`asload`、`asname`、`tzpacific`、`tzoptions` の C、DEF、日時の入力、ローダーと時刻の検証は自作 MIT。[公開されている契約名](https://learn.microsoft.com/en-us/uwp/win32-and-com/win32-apis) と関数名を選び、自作宣言のみから `tools/class-probe` と既存 LLVM 18.1.3 で生成した。全 12 PE で `llvm-readobj` のヘッダー、インポートと両 ISA の関数名を照合。`ascore` は API セット 11 種のみ、`asfiles` は 4 種と KERNEL32、残りは KERNEL32 のみ。CRT、Windows 側のライブラリ、ローダーのスキーマ、タイムゾーンデータを含まない。元の LLVM の生成物条件を適用する。試験用ソースとバイナリだけをリポジトリに置き、OCI や顧客への配布物には含めない。`observed.txt` は自作試験の数値出力。

[契約名の解決](../src/contract.h) と [タイムゾーン変換](../src/timezones.h) も本体の MIT。照会対象を自ら選び、公開された関数名、時差の規則、上記の比較試験の結果から作成した。両ホストの本体に静的に含める。外部の名前解決器、タイムゾーンデータベースや追加依存なし。

### 遅延読み込みの試験用 PE

2026-12-27。自作の [C、DEF、試験用 EXE と DLL](../tests/delay) は各 ISA に 2 EXE と 1 DLL。[生成手順](../tools/delay-probe) は確認済みの Ubuntu LLVM 18.1.3（1ubuntu1）をビルド時のみ使用。既存の [文字列用 DEF](../tests/ascore/string.def) と上記 DEF から作るインポートライブラリはビルド内に限る。自作のヘルパーとランタイムの実装は MIT。Windows SDK、delayimp.lib、CRT、Windows 由来の DLL、ビルドツールを同梱しない。

`/delayload` はリンカーが x64 と ARM64 の呼び出しを中継する短い命令列を EXE に生成するため、[LLD 18.1.3 の COFF/DLL.cpp](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/lld/COFF/DLL.cpp)、[COFF/Writer.cpp](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/lld/COFF/Writer.cpp) と [同版の許諾原文](https://github.com/llvm/llvm-project/blob/llvmorg-18.1.3/lld/LICENSE.TXT) を確認した。これらの断片の由来は LLVM プロジェクト、Apache-2.0 WITH LLVM-exception。自作コードをコンパイルした結果、オブジェクト形式に埋め込まれる部分には同例外があり、4(a)、4(b)、4(d) の条件が免除される。対象はリポジトリとソース配布物の試験 PE で、サーバー側の ELF にこの中継コードは入らない。LLVM のソースを取り込んでいない。新規リンク依存と追加の顧客配布物はない。

### CPU 機能照会と汎用タイマー

2026-12-27。[試験 C、DEF、命令の単体試験](../tests/cpucaps) と CPU・API の処理は自作 MIT。命令名と機能番号は [公開資料](design.md#ゲストの-cpu-機能と時刻命令) から確認した。確認済みの Ubuntu LLVM 18.1.3（1ubuntu1）で [各 ISA に 1 本](../tools/cpucaps-probe) を生成し、リポジトリとソース配布物に含める。インラインアセンブリも自作。既存の生成方法と同じく、KERNEL32 は宣言をもとにしたインポートのみ。外部のソース、CPU 照会ライブラリ、SDK、CRT、ビルド用バイナリを取り込まない。

### 仮想ボリュームの一時ファイル

2026-12-27。[tempdir](../tests/tempdir)、[tempnames](../tests/tempnames)、[tempcreate](../tests/tempcreate) の C、DEF、入力、検査と実装は自作 MIT。既存の自作試験ヘッダーと [生成スクリプト](../tools/class-probe) を使い、確認済みの Ubuntu LLVM 18.1.3（1ubuntu1）で各 2 PE を生成した。再現は空の生成先で `tools/class-probe tempdir tempnames tempcreate` を 1 回。KERNEL32 の名前によるインポートだけで、外部 SDK、CRT、実 DLL や素材を追加していない。試験用 PE はリポジトリとソース配布物に含み、サーバーの実行ファイルには結合しない。

### 保存ファイルと通信権限の検査

2026-12-27。Linux v6.12 の公開ユーザー ABI で [x86-64 の stat](https://github.com/torvalds/linux/blob/v6.12/arch/x86/include/uapi/asm/stat.h)、[汎用 stat](https://github.com/torvalds/linux/blob/v6.12/include/uapi/asm-generic/stat.h)、[ARM64 のフラグ](https://github.com/torvalds/linux/blob/v6.12/arch/arm64/include/uapi/asm/fcntl.h)、[汎用フラグ](https://github.com/torvalds/linux/blob/v6.12/include/uapi/asm-generic/fcntl.h) を確認した。参照したのは ABI の数値とフィールド配置。実装と試験は自作 MIT。カーネルのコードやヘッダーを取り込まず、ホストのシステムコールを使う。新しい配布依存、ゲスト PE、同梱ツールはない。

### プロセス終了通知の対照試験

2026-12-27。自作 MIT の [endnotify](../tests/endnotify) と既存の自作ヘッダー、DEF を使用。[生成手順](../tools/end-probe) は監査済み Ubuntu LLVM 18.1.3 (1ubuntu1) の clang、llvm-dlltool、lld-link のみ。両 ISA の PE には CRT と外部オブジェクトを加えず、実行ファイルはテスト自身の IBEnd.dll と KERNEL32.dll、DLL は KERNEL32.dll のみをインポートする。自作 PE 4 個と SHA-256 はソース・試験用。提供イメージの同梱物、ホストのリンク対象、生成コードの条件は従来どおり。

### ワークステーション名、フォルダー、論理 CPU の試験

2026-12-27。実装、資料の解釈、[名前と環境](../tests/windirs)、[一時名の追加事例](../tests/temprange)、[論理 CPU](../tests/topocpu) の C、DEF と検査は自作 MIT。依存の追加・更新はない。既存の [生成ツール](../tools/class-probe) と Ubuntu LLVM 18.1.3 (1ubuntu1) を使い、10 種 × 2 ISA の試験 PE は CRT、外部 SDK、外部ライブラリや素材なし。自作 DEF の KERNEL32.dll、ユーザー名照会用 ADVAPI32.dll のインポートだけを記録する。CPUID の短いインライン命令も自作。試験 PE はソースと検証用に配布し、提供用 OCI には追加しない。参照機の名前、利用者名、パス文字列、物理 CPU マスクを比較値に保存しない。

### SHELL32、OLE32、Unicode 引数の試験

2026-12-27。既存の監査済み Ubuntu LLVM 18.1.3 (1ubuntu1) と [生成手順](../tools/class-probe) を使用。フォルダー、メモリー、引数、追加の名前・パス・CPU の 16 種 × 2 ISA は自作 C、DEF から各 1 回生成した CRT なしの PE。インポート先はテストごとに KERNEL32、SHELL32、OLE32 または ADVAPI32 の部分集合。これらの名前に対応する配布側のコードは MIT の自作実装で、Windows DLL、SDK ヘッダー、インポートライブラリ、他プロジェクトのパーサーは同梱しない。GUID、CSIDL、フラグは公開仕様のインターフェース数値を確認した。[フォルダー試験](../tests/shellset/client.c) は識別子の文字列表記を自前で解析する。ソース・検証用の成果物と提供イメージの区別は従来どおり。追加の第三者依存はない。

### 起動情報と標準ハンドルの追加試験

2026-12-27。自作の [実装](../src/startup.h)、[試験用 PE と宣言](../tests/startinfo)、[生成手順](../tools/class-probe) を MIT で配布する。以前に確認済みの Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）をビルド時に使い、取り込むヘッダー、CRT、オブジェクト、SDK、ランタイム依存を追加していない。AMD64 と ARM64 のインポート表を確認した。KERNEL32 と USER32 の関数名を自作の定義ファイルから登録し、提供する環境には自作処理だけを含める。比較機で記録するのは自作試験で得た数値や成否のみ。起動先パス、標準ハンドルの実値、Windows のファイルは収録しない。

### プロセス情報の取得

2026-12-27。[API の宣言](../tests/imgpath/api.h)、KERNEL32 と ADVAPI32 のインポート定義、試験と実装は自作。既存の Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）で生成した。K32 名は関数名として参照し、PSAPI.DLL、SDK、外部ライブラリー、CRT のコードは含めない。参照試験は自作 PE のヘッダーと API 同士の関係だけを記録し、実行パス、プロセス ID やハンドル実数は記録しない。新規の依存はない。

### 形式判定とウィンドウの表示順

2026-12-27。Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）の既存設定で、[表示試験用ソース](../tests/startdetail/show.h) の PE サブシステムを切り替えた。生成後に両 ISA でサブシステムとインポートを確認。対象は既存の自作 KERNEL32 と USER32 のみ。[形式判定の検査データ](../tests/binlocal/client.c) は公開仕様を基に自作し、ゲストが自分の仮想ファイルに書く。実行や外部 PE の複製は行わない。生成物の由来、MIT での公開範囲、同梱する表示に変更はない。

### シェルからの起動と試験入力の検査

2026-12-28。既存の Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）を使用。[構造体と宣言](../tests/execwide/api.h)、SHELL32 と KERNEL32 のインポート定義、4 本の起動試験と [パイプ試験](../tests/imgpipe/client.c) は独自の MIT ソース。生成した両形式の PE で参照 DLL 名を検査した。初稿で ARM64 の構造体初期化が要求した memcpy は静的な領域への個別代入で解消した。CRT、シェル本体、SDK のヘッダー、追加のライブラリを組み込んでいない。試験入力の再抽選はホスト側の既存シェルと自作の試験用 ELF 内で行う。サーバー用 OCI には含めない。

### 文書の関連付け

2026-12-28。[試験](../tests/assocwide) の W 版、A 版、編集、再読込、拒否、自プロセス照会はすべて自作。既存の Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）で生成した 12 ファイルは KERNEL32、USER32、ADVAPI32、SHELL32 のうち使用分のインポートのみ。ARM64 で初稿が要求した暗黙のコピーは定数の格納場所を変更して回避した。生成物は検証用で、DLL 本体、第三者のコマンド定義、レジストリの実データ、追加の実行時依存は含まない。

### 文書一覧、メモ帳、パイプの試験

2026-12-28。`tests/letterbox` と `tests/inkpad` の日本語本文、レイアウト、図形、Win32 宣言、`tests/assocwa`、`tests/assocaw` と `tests/imgorder` は本体と同じ自作 MIT。既存の Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）で CRT、SDK、既成のインポートライブラリを使わず生成した。インポートは自作定義からの KERNEL32、USER32、GDI32、SHELL32、ADVAPI32 の各サブセット。既存の IB16 の文字をサーバーで描画し、テスト用 PE、参照画像、フォントを顧客向けのアプリとして再配布しない。ソース配布に含むテスト用 PE と、サーバー OCI に含むフォントの扱いは上の台帳どおり。新規外部依存なし。

### 文書編集用の Pod 定義と長いパスの比較

2026-12-28。既存の自作 PE を ConfigMap の `binaryData` として試験用のサーバーに渡す。ラベル、コマンド、ファイルの投影と試験スクリプトは本体と同じ MIT。実行イメージの依存に変更なし。`tests/assocwa` と `tests/assocaw` は Windows 上の長いパスを検証できるよう自作コードを改訂し、既存の LLVM 18.1.3 で各版を生成。旧 PE と同じ KERNEL32 と SHELL32 だけをインポートする。

### SHLWAPI の関連付け照会

2026-12-28。API 名、引数、定数は [設計に列挙した公開仕様](design.md#ファイルを開く前の関連付け照会) を参照。PE 上のモジュールの表、ゲストへの書き戻し、登録照会、`tests/assocwide/shlwapi.def` と試験プログラムは自作 MIT。Ubuntu LLVM 18.1.3 でビルドした [比較用](../tests/assocprobe/SHA256SUMS) は KERNEL32 と SHLWAPI、[セッション内試験用](../tests/assocquery/SHA256SUMS) はさらに ADVAPI32 と SHELL32 をインポートする。純正 DLL を含めず、Linux 上では自作の関数を解決する。ARM64 のビルド時にローカル構造体の複製で `memcpy` が未解決になったため、静的な初期値に改訂した。CRT、SDK、追加のライブラリ、外部素材は導入していない。

### 文書アプリのインストーラー

2026-12-28。`tests/inksetup`、`tests/inkobstacle`、試験、Pod 生成の追加分は自作 MIT。既存の Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）と既存のビルド用 `od`、`awk` により、[一覧](../tests/letterbox/SHA256SUMS) と [メモ帳](../tests/inkpad/SHA256SUMS) の AMD64、ARM64 の計 4 本を変換せず符号なしバイトの初期値にする。出力の [インストーラー](../tests/inksetup/SHA256SUMS) 各 1 本に 4 本が各 1 回含まれることを確認した。外側の PE のインポートは KERNEL32 と ADVAPI32。[競合試験](../tests/inkobstacle/SHA256SUMS) はさらに SHELL32 を使用。いずれも自作宣言とインポート定義を使用し、SDK、CRT、追加のライブラリや純正素材を含めない。インストーラーは試験用 ConfigMap として渡し、OCI 本体やリモートクライアントには追加しない。競合用 PE は試験だけで使う。

## RDP を選んだ場合のホストとクライアント

2026-12-28 確認。`rdp/*.cjs`、試験クライアント、起動用シェル、`deploy/InchikiBox.rdp` は独自作成の MIT 対象。一次資料は [接続設計](design.md#リモート-デスクトップ接続) を参照。仕様書の本文、サンプル、鍵、証明書や第三者の RDP コードを同梱しない。既存の [フォントと表示](../THIRD_PARTY_NOTICES) の条件を保持する。

| 用途 | 版、原文、取得経路 | 組込みと配布 |
|---|---|---|
| Linux 上の任意のホストプロセス | [Node.js v24.21.0](https://nodejs.org/dist/v24.21.0/)、[著作権表示・全収録ライセンス](https://github.com/nodejs/node/blob/v24.21.0/LICENSE)、[公開 SHA-256](https://nodejs.org/dist/v24.21.0/SHASUMS256.txt) | 本体は MIT。Linux x64 と arm64 の公式 tar.xz から `bin/node` と改変していない `LICENSE` のみを利用者の作業領域に展開する。別プロセスで JavaScript を実行する。PE、静的 ELF、OCI、ソース配布、Windows の接続ファイルに Node やライブラリーは含めない。 |
| 同バイナリの暗号・TLS | [OpenSSL 3.5.8 の同梱原文](https://github.com/nodejs/node/blob/v24.21.0/deps/openssl/openssl/LICENSE.txt)、Apache-2.0 | Node に収録済みの `node:crypto` と `node:tls`。暗号ライブラリーは独立してリンク、複製、更新しない。ローカルで生成する鍵と公開証明書にはライブラリーのコードを含めない。 |
| 同バイナリ内の推移依存と任意機能 | 同じ版の [由来と原文一覧](https://github.com/nodejs/node/blob/v24.21.0/LICENSE) と [deps](https://github.com/nodejs/node/tree/v24.21.0/deps) | V8 13.6.233.17-node.53 (BSD)、libuv 1.52.1 (MIT)、ICU 78.3 (Unicode)、c-ares 1.34.8 (MIT)、zlib 1.3.2.1-motley-8002e91 (zlib)、Brotli 1.2.0 (MIT)、zstd 1.5.7 (BSD 選択可)、SQLite 3.53.4 (public domain) 等は公式配布の版に固定。由来と表示を全件含む原文を両 CPU で照合。ICU の configure に関する Autoconf の表示、開発・試験・生成ツールも区別した。npm、Corepack、外部モジュール、アドオン、生成ツールを導入せず、取り込むコードはない。 |
| 操作端末 | Windows 11 標準の mstsc、Windows OpenSSH、Linux 側 SSH サーバー。導入済み OS の範囲で使用 | 接続設定と自作スクリプトを渡す。Windows の部品、SSH 実装、証明書ストアを配布しない。製品の許諾、ホスティング、利用者の組織ポリシーは別途確認する。 |

[取得と照合](../tools/rdp-node) では公式アーカイブと抽出後の実行ファイルを別々に照合。原文 SHA-256 は Node `5888dbb9a1d2b18f2c3e6c5f6af1b39de658372b402a0577b002777f14c62ace`、収録 OpenSSL `7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a`。両 CPU の固定値の由来は SHA 一覧 `f410428039e2c922a14058df067a4482691c9304a5c01a75847f9f3f2d3307f6`。外部パッケージをビルドに足さない。CI の [全体の照合](../tools/audit) に続いて [RDP の照合](../tools/rdp-audit) がモジュールの固定リスト、接続先・転送設定を含む原文と CRLF 配布物のハッシュを検査する。版、配布範囲や組込み方法を変更する前に再審査する。

## Windows の接続比較とシェルの追加試験

2026-12-28。Windows 上の [接続確認](../tests/rdp-windows.ps1) では同じ Node.js v24.21.0 の公式 win-x64、win-arm64 の node.exe を比較専用に使う。上記のライセンス原文と SHA 一覧、適合する Machine を照合し、使用後は作業領域から削除。Windows の正規環境の mstsc.exe は OS にインストールされているものをその場で実行するだけで、版とハッシュを記録する。[Ubuntu の外部比較](rdp-comparison.md) は別の手動試験であり、比較用の第三者バイナリを配布せず、プロジェクトには取り込まない。

[検索順](../tests/findcross/lookup.h)、[容量](../tests/assocsmall/sizing.h)、[未登録拡張子](../tests/assocnone/client.c) の 5 組の PE と DEF の追加は独自 MIT。[生成手順](../tools/class-probe) は既存と同じ LLVM 18.1.3。API 名と自作 C のみを使い、CRT や第三者の断片は追加しない。

2026-12-28。使い捨て Windows の比較時に限り、PowerShell 7.6 の [Add-Type -AssemblyName](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/add-type?view=powershell-7.6) で比較機に導入済みの .NET 10 UIAutomationClient と UIAutomationTypes を利用できる場合は読み込む。Windows の提供条件下で比較用に起動した標準クライアントの窓の状態と、既知の英語のボタンがあるかを観測する。型のソース生成、コンパイル、追加取得、配布物への複製はしない。手順と API は [比較試験](rdp.md) に記載。

[TLS の独立比較](../tests/rdp-schannel.ps1) では、Windows の比較環境に導入済みの PowerShell 7、.NET、Schannel を比較時だけ使い、PowerShell と CLR の版を記録する。2026-12-28 に [PowerShell 7.5](https://github.com/PowerShell/PowerShell/blob/v7.5.0/LICENSE.txt)・[7.6](https://github.com/PowerShell/PowerShell/blob/v7.6.0/LICENSE.txt)、[.NET 9](https://github.com/dotnet/runtime/blob/v9.0.0/LICENSE.TXT)・[10](https://github.com/dotnet/runtime/blob/v10.0.0/LICENSE.TXT) の上流の MIT 原文を確認。Windows の Schannel は比較用 OS の機能。Windows 端末用の起動スクリプトは既設の [TcpClient](https://learn.microsoft.com/en-us/dotnet/api/system.net.sockets.tcpclient?view=netframework-4.8.1) と [NetworkStream](https://learn.microsoft.com/en-us/dotnet/api/system.net.sockets.networkstream.read?view=netframework-4.8.1) を使用。いずれもランタイムに取り込んだり、Microsoft のコードや実行ファイルを再配布したりしない。Windows 版の SSH と mstsc から得た結果はこの比較と分ける。

### RDP 用アーカイブの配布範囲

2026-12-28。[生成器](../tools/rdp-package) は自作 MIT。Windows 用は CRLF の設定、自作 MIT の[管理者用の起動](../deploy/Start-InchikiBox.ps1)と[接続](../deploy/Open-InchikiBox.ps1)の両スクリプト、手順、MIT 原文、ハッシュのみ。Windows 11 の PowerShell、任意の診断で使う標準の Get-WinEvent、NetTCPIP、OpenSSH クライアント、mstsc は操作端末の既設品を使う。Windows PowerShell 5.1 のプロセス制御と .NET Framework 4.8.1 の入出力を使い、コードの動的な生成、モジュールの追加や取得は行わない。実行ファイル、モジュールやコード片は取り込まない。Linux 用は上記の自作ランタイムと仲介プロセスの静的 ELF、ソース、自作設定と接続処理、導入・文書一覧・メモ帳・予定表・[日別メモ](../tests/daybook/SHA256SUMS)・アプリ一覧と 3 つの道具・付箋・仕分け箱と専用インストーラー・[絵工房](../tests/stamp/SHA256SUMS)・[回覧板](../tests/courier/SHA256SUMS) の既存 PE 各 2 本、[仕分け箱](../tests/tray) の同じ ISA 専用の独自 DLL 2 本、IB16 とその OFL 原文、MIT 原文、第三者表示を同梱する。Node.js、OS、コンパイラ、秘密鍵、利用者のファイルは同梱しない。取得した Node.js のライセンスを `tools/rdp-node` が Linux 上で保持する。

2026-12-28。日別メモの C、描画、モジュール定義、検査と操作手順は本体と同じ自作 MIT。既存の自作 Win32 宣言を使う。[生成手順](../tools/class-probe) の Ubuntu LLVM 18.1.3、-Oz と /nodefaultlib で、各 ISA に 1 本だけ生成した。llvm-readobj で両方とも KERNEL32、USER32、GDI32 の計 39 インポートであることを確認した。CRT、Windows SDK、第三者コードや追加素材は入れていない。Linux のサーバー用とソース用に収録し、接続端末には配らない。

作成に使ったホスト用 Ubuntu 24.04 の [GNU tar](https://packages.ubuntu.com/source/noble/tar) 1.35+dfsg-3ubuntu0.4、[GNU gzip](https://packages.ubuntu.com/source/noble/gzip) 1.12-1ubuntu3.2、[GNU coreutils](https://packages.ubuntu.com/source/noble/coreutils) 9.4-3ubuntu6.2 は本体 GPL-3.0-or-later。各パッケージの `/usr/share/doc/*/copyright` と [GPLv3 原文第 2 条](https://gcc.gnu.org/onlinedocs/libstdc%2B%2B/manual/appendix_gpl.html) を確認した。シェルから独立したプロセスを呼び出し、ファイルの複製・整列・検査、ustar の作成、gzip 圧縮だけに使う。実行形式、ライブラリやプログラム片は成果物に含めない。生成時には上流の版、配布元の許諾文と著作権表示の SHA-256 を照合し、展開試験で内容を検査する。

2026-12-28。[複数起動の試験 PE](../tests/triolaunch) は本体と同じ自作 MIT。公開 Win32 仕様に基づく自作の kernel32.def から上記固定版の llvm-dlltool でインポート用ライブラリを作り、`tools/class-probe triolaunch` で x64、ARM64 各 1 本を生成した。PE のインポートは KERNEL32.dll のみ。CRT、Windows SDK、純正 DLL のコードは含まず、別名の試験用ファイルは同一バイト列を複製する。ソースと比較試験に含め、RDP 配布物には入れない。比較時の PowerShell と Windows ファイアウォールは比較 OS の導入済み機能を利用し、配布しない。

2026-12-28。アプリ一覧、メモ帳、電卓、カレンダーは独自の C、Win32 宣言、DEF、描画。すべて本体と同じ MIT。文字は既存 IB16 を使い、追加のフォント、アイコン、第三者ソースはない。上記の Ubuntu LLVM 18.1.3 で `tools/class-probe appdesk notedesk pocketcalc monthgrid` を実行。`-Oz`、`/nodefaultlib`、GUI サブシステム。各 2 ISA の PE は Linux のサーバー用とソースに収録する。Windows 用クライアントには収録しない。`llvm-readobj --coff-imports` の結果は当初 KERNEL32、USER32、GDI32 のみ。2026-12-30 にアプリ一覧だけを同じツールで両 ISA それぞれ 1 回更新した。自作のショートカット処理に OLE32 と SHELL32 のインポートを加え、両形式で 46 件が自作 DEF の宣言内で一致した。

| PE のハッシュ一覧 | インポート数（各 ISA） |
|---|---:|
| [アプリ一覧](../tests/appdesk/SHA256SUMS) | 46 |
| [メモ帳](../tests/notedesk/SHA256SUMS) | 43 |
| [電卓](../tests/pocketcalc/SHA256SUMS) | 42 |
| [カレンダー](../tests/monthgrid/SHA256SUMS) | 41 |

### SSH から受け取った TLS 指紋の確認

2026-12-28。任意の照合は自作 MIT の PowerShell で、端末に導入済みの Windows PowerShell 5.1 と .NET Framework、比較時には PowerShell 7.6 と .NET 10 の標準 API を使う。OS 部品の再配布や外部モジュールの取得はしない。TLS と SHA-256 は既存の .NET 実装を用いる。Windows 端末のスクリプトにだけ組み込み、ゲストや OCI には含めない。

[MS-RDPBCGR の接続確認](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rdpbcgr/b88f4666-f1b8-4a22-bc41-a62721a6d97b) と .NET Framework 4.8.1 の [SslStream](https://learn.microsoft.com/en-us/dotnet/api/system.net.security.sslstream.authenticateasclient?view=netframework-4.8.1)、[検証コールバック](https://learn.microsoft.com/en-us/dotnet/api/system.net.security.remotecertificatevalidationcallback?view=netframework-4.8.1)、[証明書のエラー](https://learn.microsoft.com/en-us/dotnet/api/system.net.security.sslpolicyerrors?view=netframework-4.8.1)、[チェーンの状態](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainstatusflags?view=netframework-4.8.1) を確認。検査用ストリームだけに、SSH 経由で指定した単一の自己署名証明書を許可する。信頼済みルートがないこと以外の証明書エラー、名前の不一致、異なる指紋は拒否する。mstsc 側の認証設定、Windows の信頼ストアや警告には介入しない。

### サービス照会と Tailscale の調査

2026-12-28。[自作の照会プログラム](../tests/scquery/query.c)、DEF と仲介側は MIT。従来の確認済み LLVM 18.1.3 のみで CRT をリンクせず、両 CPU 向けに生成した PE はリポジトリの試験用。参照 Windows の部品は配布物に含めない。ランタイムやキットに新たな外部依存はない。

[Windows 版 1.106.6](https://pkgs.tailscale.com/stable/#windows) はゲスト候補。今回は公式文書に基づくサービス状態の照会に限る。Windows GUI とオープンソース部分の扱いが異なり、[利用規約](https://tailscale.com/terms) の 2.1～2.4 に基づく第三者提供の権限、対象版の全構成要素、再配布の条件は未確認。[判断の詳細](tailscale.md) を参照。ダウンロード、組み込み、同梱、顧客提供は行っていない。

### セッション内 UDP

2026-12-28。[自作 Winsock 互換関数](../src/winsock.h)、[仲介側](../src/loopback.h)、[試験用 PE のソース、DEF、バイナリ](../tests/wsa) は MIT。既存の LLVM 18.1.3 を使い、参照機の DLL、ヘッダー、インポートライブラリを持ち込まない。対象の 2 PE は試験用のみ。サーバー側のランタイムは外部の通信ライブラリをリンクせず、WS2_32.dll はゲスト内の自作 API 一覧から構成する。

[ストリームの試験](../tests/tcp) も自作 MIT。2026-12-28、確認済み LLVM 18.1.3 で既存の自作 Win32 宣言と新しい DEF から 2 本の PE を生成した。ランタイムへの外部ライブラリの追加はない。

### ホスト名の照会

2026-12-28。[自作の照会スクリプト](../tools/rdp-hostname) と既存の [コンピューター名を読む 2 本の PE](../tests/winlabels/SHA256SUMS) を Linux 用 RDP キットに収録した。どちらも自作 MIT。Windows 用の配布物には追加しない。[Winsock の照会試験](../tests/wsname) も自作 MIT で、既存の LLVM 18.1.3 のみで生成した。Linux の名前解決ライブラリ、外部 DNS、Windows DLL を使用していない。

### IP Helper

2026-12-28、[互換 API](../src/iphelper.h)、[試験 PE と宣言](../tests/iphelper)、[生成手順](../tools/iphelper-probe) は自作 MIT。[公開仕様](design.md#ip-helper-とセッション内の経路) に基づいており Windows SDK、実在する IPHLPAPI.DLL、Linux のネットワーク管理ライブラリを組み込まない。試験 PE は監査済み LLVM 18.1.3 で生成した。配布するランタイムには自作の実装だけを含める。

### DNSAPI とキャッシュ

2026-12-28、[API](../src/dnsapi.h)、[キャッシュ](../src/dnsbroker.h)、[試験](../tests/dns) は上記の公開仕様に基づく自作 MIT。キャッシュと API は両 CPU のランタイムに組み込む。試験用 DEF と PE は監査済み LLVM 18.1.3 で生成した自作コードのみ。外部のリゾルバーや DNS ライブラリは取り込んでいない。

### 共有サービスプロセス

2026-12-28、[仲介側](../src/scgroup.h)、[実行側](../src/sharedhost.h)、[試験の制御側とサービス側](../tests/scgroup) は独自実装の MIT。試験用 PE は自作の宣言と DEF を再利用し、確認済み LLVM 18.1.3 で生成した。Windows のサービスホスト、サービス DLL、SDK は配布物に含めない。

### WinHTTP

2026-12-28、[API](../src/winhttp.h)、[URL 処理](../src/httpurl.h)、[設定読取](../src/httpproxy.h)、[PE 試験](../tests/http)、[メモリー上のレジストリ試験](../tests/httpopts.c) は自作 MIT。宣言、DEF、PE は自作および確認済み LLVM 18.1.3 による生成分だけ。Windows DLL、HTTP ライブラリ、プロキシ自動設定用スクリプトエンジンは取り込んでいない。

### ネットワークサービスの PE

2026-12-28、[サービスホスト](../guest/network) と [ビルド手順](../tools/network-host) は自作 MIT。[共有プロセス試験](../tests/services/winsvc.h) の自作 ABI 宣言を利用した。両 ISA の PE は監査済み LLVM 18.1.3 で CRT をリンクせず生成。自作 DEF が指定する Windows API 名と、独自の ibservice.dll の受信・応答のシンボルだけをインポートする。純正 DLL、svchost.exe、Tailscale のコードやパッケージは含まない。PE はサーバー側の任意の起動用成果物で、Windows クライアントに送らない。

### Windows Installer レコード

2026-12-28、[互換 API](../src/msirecord.h) と [レコード比較試験](../tests/msirec) は自作 MIT。既存の監査済み LLVM 18.1.3 と手書きの DEF を使用した。実 Windows の MSI.DLL は参照側でシステムが提供するものだけを使い、取得、再配布しない。この比較で製品の登録、インストール、自動更新は行わない。

2026-12-28、[複合ファイル処理](../src/cfb.h)、[MSI 読み取り](../src/msistorage.h)、[SQL の制限付き実装](../src/msiselect.h)、[試験データ作成と参照用 PE](../tests/msidb) は自作 MIT。MS-CFB と公開 API 資料、[形式に関する資料](design.md#msi-データベースと読み取り専用の照会) を参照し、外部の実装、SDK、ライブラリ、既成パッケージは取り込んでいない。既存の LLVM 18.1.3 だけでリンクする。配布するのは自作のソース、ランタイム、試験 PE。参照側 Windows が提供する MSI.DLL は比較時だけ使用する。

2026-12-28、[COM 初期化](../src/apartment.h) と [試験 PE](../tests/aptcom) は自作 MIT。監査済みの LLVM 18.1.3、手書きの Ole32 と Kernel32 用 DEF を使用し、Windows の DLL と COM サーバーを配布しない。

2026-12-28、[MSI 概要情報](../src/msisummary.h)、[プロパティ](../src/msiproperties.h)、[条件式](../src/msicondition.h)、[試験パッケージと生成元](../tests/msipkg) は自作 MIT。サーバー側は自作の解析処理だけを含む。ビルド専用ツールは既存の LLVM 18.1.3 で自作のソースを静的リンクし、埋め込みには既存の od と awk で自作バイト列を数値化した。追加ライブラリ、外部のコード生成断片、Windows 由来のファイルはない。生成物は試験 PE にだけ収録し、Tailscale の本体もデータも含めない。

2026-12-28、[インストールの仲介](../src/deployfiles.h)、[サービスホスト](../guest/system)、[クライアント](../tests/msiinstall) は自作 MIT。既存の監査済み LLVM 18.1.3、手書きの DEF と自作の試験用 MSI を使用。非公開の作業領域に置いた [Windows 版 Tailscale 1.106.6](tailscale.md#導入媒体の確認) は利用者指定の独立したアプリ媒体。MIT プロジェクトの依存に追加しない。ソース、試験、CI、OCI、接続キットに取り込まず、第三者向け再配布やホスティングは未許諾として扱う。

2026-12-28、[読み取り専用媒体](../src/media.h)、[複合ファイルの部分読み込み](../src/cfbcursor.h)、[Windows 用の照会 PE](../tests/msimedia) と [試験データ](../tests/range.h) は独自実装 MIT。LLVM 18.1.3 の監査済み設定と手書きの DEF で生成した。Windows-1252 の該当範囲は同じ符号位置への数値変換で、変換表の取り込みはない。公式 MSI 1.106.6 は [ワークスペース内の利用者指定媒体](tailscale.md#導入媒体の確認) として読み取り専用で使用。ビルド、依存、サンプル、Git、OCI、リモート接続用の配布物すべてから除外する。

2026-12-28、[MSI カタログ](../src/msicatalog.h)、[試験 PE](../tests/msicatalog)、[文字列境界試験](../tests/range.h) は自作 MIT。公開された表定義、既存の複合ファイル解析、独自テストに基づく。ツールチェーンと配布範囲の変更なし。新しい依存も第三者コードの取り込みもない。

2026-12-28、[ストリームと仮想表](../src/msistream.h)、[MSZIP データの作成](../tests/msicab/content.h)、[テスト PE](../tests/msicab/client.c) は MIT 自作。[公開形式](design.md#埋め込みストリームと-cab) から実装し、コード例、他者の圧縮ライブラリ、SDK、実製品の CAB やバイト列を使用していない。LLVM 18.1.3 と手書きの DEF は従前どおり。新しい依存なし。

2026-12-28。[MSZIP](../src/mszip.h)、[CAB](../src/cabinet.h)、[展開と配置](../src/msicabinet.h)、[試験](../tests/msideflate/client.c) は本体と同じ MIT の自作コード。上記の公開形式を参照した。第三者の展開ライブラリ、生成テーブル、圧縮データの取得・組み込みはない。圧縮試験には既存の自作 MSI を再利用した。ビルド用 LLVM 18.1.3、実行時依存、配布範囲の変更なし。

2026-12-28。媒体からのインストールと [MSI 呼び出し用 PE](../tests/msisetup/client.c) は自作 MIT。手書きの宣言と DEF、LLVM 18.1.3 で生成する。試験媒体は自作 MSI のみ。新規依存、実製品の同梱、配布範囲の変更はない。

2026-12-28。[CFB 順次読み取り](../src/cfbsweep.h)、[大容量の自作データ](../tests/msilarge/content.h)、[展開検査](../src/msicabinet.h) は MIT 自作。MS-CFB、MS-CAB、MS-MCI、RFC 1951 の公開仕様を参照した。長さ・距離表は規則から独自に計算。LLVM 18.1.3 のビット反転組み込み関数は同じツールチェーンで命令に展開され、外部の実行時ライブラリ追加なし。実製品の媒体・展開データ・顧客ファイルを試験や配布物に含めない。

2026-12-28。大容量用の[保存領域](../src/pkgstore.h)、[サービスとの転送](../src/installstore.h)、[既存の Win32 呼び出しを使う再読込 PE](../tests/msistored/client.c) は MIT 自作。CRC-32 は既存の自前の状態検査と同じ多項式からテーブルを計算する。外部ライブラリ、SDK、既製テーブル、実製品の同梱なし。手書き DEF、LLVM 18.1.3、配布範囲は変更なし。

2026-12-28。専用の展開・設定照会・起動、[サービス用 MSI 生成](../tests/msisvc/content.h)、[ゲストの導入処理](../src/msiservices.h)、[状態の保存](../src/scstate.h)、[照会 PE](../tests/scsaved) はすべて自作 MIT。既存の固定版ツールを継続し、実行時・生成物とも新規の第三者コードはない。生成する MSI に収録するファイルは [既存の自作サービス](../tests/services/job.c) のハッシュを照合した PE のみ。Tailscale のインストーラー、VFS イメージ、文字・画像・ドライバー等はテスト配布物や OCI に含めない。

2026-12-28。製品登録と列挙、検索、[属性幅の異なる自作 MSI](../tests/msisearch/upgrade.h)、表定義・関連製品の検査 PE は自作 MIT。[一次資料](design.md#msi-の製品登録と検索) の仕様から記述した。従来と同じ LLVM 18.1.3 のクロスビルド、手書きの宣言と DEF、CRT なし。自作の job.exe は既存のハッシュを確認してビルド用 MSI に格納する。検査 PE は試験資材、MSI 生成器はビルド専用。外部 MSI とそのキャッシュは配布外。新規の外部ソース、リンク対象、第三者素材なし。

2026-12-28。HKLM の版プロファイル、[MSI レジストリ検索](../src/msireglocator.h)、[自作媒体の検索表](../tests/msiapp/locator.h)、検査用 PE は自作 MIT。[参照した仕様](design.md#読み取り専用の-hklm-と-msi-の-appsearch) から独自実装した。ビルド専用の LLVM 18.1.3、手書きの宣言と DEF、自作の試験資材のみ。Windows のハイブや SDK ヘッダーの取り込み、外部の配布物、追加リンク対象なし。

2026-12-28。MSI の実行順、条件、初期値、[自作の検査表](../tests/msiseq/actions.h) と検査 PE は [公開仕様](design.md#msi-の実行順と条件) に基づく自作 MIT。版照会 PE は既存の自作テスト用 6,144 バイトの MSI を同梱する。ビルド専用の LLVM 18.1.3、手書きの DEF と宣言を使用。外部インストーラー、WiX のコード、OS 部品は同梱せず、新規の外部依存なし。

2026-12-28。[即時実行用ローダー](../src/msiactiondll.h)、[自作 DLL](../tests/msidll/actions.c)、[自作 MSI の表](../tests/msidll/tables.h) は [公開仕様](design.md#msi-の即時実行-dll) から独自実装した MIT のソース。試験用 DLL は LLVM 18.1.3、手書きの DEF と宣言、CRT なしで生成する。MSI の生成はビルド専用。試験には同じ DLL を格納し、サービス用の配布物への追加はない。WiX のソース、外部製品の DLL、追加のリンク対象は含まない。

2026-12-28。媒体の [Binary 表](../src/msibinary.h)、[ストリーム検査](../tests/msibinary/client.c)、[参照寿命とアクション照会](../tests/msibind/client.c) は [一次資料](design.md#msi-の-binary-表と参照の寿命) に基づく自作 MIT。試験用の 6 件のオブジェクトは自作 DLL と短い独自のバイト列。LLVM 18.1.3 はビルド専用、手書きの宣言と DEF、CRT なし。第三者の DLL や画像、静的ライブラリは取り込んでいない。

2026-12-28。MSI を再度開く検査 PE は自作 MIT。LLVM 18.1.3、独自の宣言と DEF、CRT なし。試験資材のみ。外部ソース、追加の依存物なし。

2026-12-28。[2 本目の DLL](../tests/msipair/verify.c) と [自作 FAT 生成処理](../tests/msipair/pack.h)、起動側のサイズ検査、PE 再配置、媒体の転送と測定は自作 MIT。[一次資料](design.md#複数の即時実行-dll-と大きなモジュール) に基づく。大きい読み取り専用セクションは独自の配列で、第三者資材を含まない。既存の LLVM 18.1.3 と手書き DEF から生成するテスト DLL に CRT はリンクしない。検査用 MSI はビルド生成物。追加依存なし。

2026-12-28。`tests/msiver` の追加 4 本は同じ自作 C と既存の自作 XML、8.1 用の自作 XML を既確認の LLVM 18.1.3 でリンクした試験用 PE。宣言の識別子は [Microsoft のアプリケーション マニフェスト仕様](https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests) に基づく。CRT と OS の資材は含めない。追加した `.rc` と `.xml` は MIT。試験リポジトリのみで、RDP 用キットと OCI イメージの同梱対象外。

2026-12-28。[RDP コントロールの比較](../tests/rdp-activex.ps1) は自作 MIT の試験コード。Windows PowerShell 5.1 と同梱の .NET Framework 4.x の [AxHost.GetOcx](https://learn.microsoft.com/en-us/dotnet/api/system.windows.forms.axhost.getocx?view=netframework-4.8.1)、[COM イベント登録](https://learn.microsoft.com/en-us/dotnet/api/system.runtime.interopservices.comeventshelper.combine)、[型情報](https://learn.microsoft.com/en-us/windows/win32/api/oaidl/nf-oaidl-itypeinfo-getidsofnames) を使用する。Windows の利用条件に従い、許諾済みの比較機内でのみ自作 C# を一時コンパイルする。OS の DLL、型ライブラリ、相互運用アセンブリ、生成物は収集も再配布もしない。Linux 実行環境と Windows 用配布キットには追加しない。

2026-12-28。`tools/certtable-probe` は監査済み LLVM 18.1.3 とビルド用の Bash、GNU coreutils を使用する。自作 PE に RFC 5652 の公開形式から作った署名者のない試験データを付け、構成と ISA ごとに 1 回だけハッシュを確定する。第三者の署名や鍵、証明書、OS から取得した実行ファイルは使用しない。ローダー、生成器、試験コード、試験用 PE は MIT。ランタイムには追加ライブラリも試験用データも含めない。

2026-12-28。`tests/msideps` の Check.dll は自作の Win32 宣言と C を監査済みの LLVM 18.1.3 で CRT なしでリンクした。ADVAPI32、KERNEL32、MSI のインポート用定義は自作。サービス依存関係を確認する MSI には、既存の自作 job.exe、Actions.dll とこの DLL を使う。公式製品のコードや資材を含まない。配布対象は MIT のリポジトリと試験用 PE。比較環境の DLL は取り込まない。

2026-12-28。`tests/msiui` と `tools/msiui-probe` は自作 MIT。自作の MSI、C、DLL 宣言を既に確認した LLVM 18.1.3、Bash と GNU coreutils で処理する。両 CPU の PE は試験専用で CRT、Microsoft のヘッダー、外部のオブジェクトは含まない。参照機では同機の Windows Installer に動的に接続する。製品イメージに Windows の部品を移さない。

2026-12-28。`tests/msistart` は MIT の自作 C、既存の自作 ServiceMain、独自の宣言から作る。サービス制御表の試験データは Windows Installer の公開形式に従った。`tools/author-msi --start-service` と `tools/msistart-probe` は確認済み LLVM 18.1.3 と既存のビルド用ツールのみ使用。生成した PE と MSI は試験専用。Tailscale のファイルや DLL の断片は収録しない。

2026-12-28。`tools/author-msi --flow` は既存の自作 DLL、サービス、制御表を一つの試験媒体にする。`tools/msitext-probe` は自作の宣言と C を使用する。いずれも本体と同じ MIT で、監査済みの LLVM 18.1.3 を使用し、第三者の部品は追加していない。生成した MSI と PE は試験専用。

2026-12-28。`tests/msilink`、`tests/msiord`、`tests/peinventory.c` は自作 MIT の診断と試験。既存の LLVM 18.1.3 と既存のビルドツール、公開 API の独自宣言を使用。参照側の Windows Installer と KERNEL32 は正規 Windows にあるシステム DLL をその場で利用する。診断対象の MSI、DLL、証明書やメモリーイメージは配布しない。アプリの依存関係の検査はそのアプリの利用、ホスティングや再配布の許諾を兼ねない。

2026-12-28。`src/chartype.h`、`src/wordorder.h`、`tests/strprofile`、`tests/msishape` は自作 MIT。公開 Win32 API の定数と独自の範囲判定を使い、Windows の照合表、DLL、ヘッダーを複製しない。既存 LLVM 18.1.3 と自作 DEF、既存の自作 MSI 試料だけで両 PE を生成。ホストのロケールや外部 CRT、追加のリンク先、再配布する第三者素材はない。

2026-12-28。`src/fls.h`、`src/console.h`、`tests/fls`、`tests/screenio`、`tests/msitag`、`tests/msislots`、`tests/bxbase/api.h` と再生成した自作 PE は MIT。既存の自作宣言・定数表、CP932 対応表、試験用パッケージを使用。LLVM 18.1.3 の既存構成、CRT なし、配布物に追加する外部の DLL・フォント・実装や依存はない。番号照合は公開 API 名について同一プロセス内で一致を調べ、アドレスを保存しない。

2026-12-28。`src/msiord.h`、`src/msiexports.def`、`src/msimodify.h`、`src/msicost.h`、`tests/{msiimport,msiview,msicost,msimodes}` と生成手順は自作 MIT。照合に使ったのは独自 PE の関数同一性、呼出結果、[公開 SDK の列挙値](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/MsiQuery.h)（確認時の blob `1d9180998602fa5769ed36fba8356cc8748ca3e8`）。SDK ヘッダー、DLL、インポートライブラリは取り込まない。既存の Ubuntu LLVM 18.1.3 で自作 .def と自作 MSI を使い、CRT なしで生成。依存と配布範囲の追加なし。

2026-12-28。`src/olevalues.h`、`src/oleexports.def`、`src/sysord.h`、画面・ファイルの変更と `tests/{olevalues,oleguard,shortseek}`、試験用ヘッダーと生成スクリプトは自作 MIT。公開 API の契約と独自の値・関数同一性試験を使用。Ubuntu LLVM 18.1.3 の既存の組合せで自作 .def から直接リンクし、静的 CRT、SDK コード、Windows バイナリを含めていない。新しい第三者依存なし。

2026-12-28。`src/runtimeapi.h`、`tests/{syslist,listthreads,msicursor,msiphase}` と各生成手順は自作 MIT。公開 [winnt.h](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/winnt.h)（blob `734b9952cf6061ef602d91b9421bccbb2dba8624`）から Win64 のリストヘッダーのフィールド幅を確認。コード、ヘッダーの組込みなし。Ubuntu LLVM 18.1.3 で自作 .def と自作 MSI のみからテスト PE を作成。新規依存なし。

2026-12-28。`src/{atomapi,atomtable,charcase}.h`、自作 PE `atomname` と `atompeer`、検査と生成手順は MIT。自分たちの大小変換の範囲判定を共通ヘッダーへ移した。Ubuntu LLVM 18.1.3、既存の自作 .def と同じ生成方法。新規第三者コード・素材・リンク依存なし。

2026-12-28。`src/tasklist.h`、`src/toolhelp.h`、`tests/taskview`、`tests/task-snapshots` と関連の仲介・生成・単体試験を独自に実装、MIT。生成 PE は従来と同じ Ubuntu LLVM 18.1.3 と自作の .def。追加の依存・再配布物なし。

2026-12-28。MSI の検索・検証・費用計算と制約テストは自作の MIT コード。変更した試験用 `msicost` は手元の Ubuntu LLVM 18.1.3 を使って両 ISA 各 1 回生成。自作 MSI と .def を継続使用し、依存と配布範囲の変更なし。

2026-12-28。`src/processaccess.h` と自作 PE `processview`、`processtime`、操作・生成試験は MIT、Ubuntu LLVM 18.1.3 と独自の .def で生成。Linux v6.8 の [時計 ID](https://github.com/torvalds/linux/blob/v6.8/include/linux/posix-timers_types.h) と [資源使用量の配置](https://github.com/torvalds/linux/blob/v6.8/include/uapi/linux/resource.h) はホストのシステムコール ABI 確認のみ。カーネル側ファイル・関数・マクロの取り込み、リンク、再配布なし。元の seccomp 許可集合を維持した。

2026-12-28。メッセージ表の読出し、書式処理、日本語診断、`tests/messages` の RC・C・.def とテストは独自 MIT。確認済み Ubuntu LLVM 18.1.3 の llvm-rc で外部インクルード・前処理なしに自作データを変換し、既存と同じ手順で CRT なし PE にした。既存 OS から取り出した資源や追加のリンク依存なし。

2026-12-28。サービス設定、永続化、`tests/scdescription` のソース・生成物・検査は既存の自作試験を拡張した MIT コード。確認済み Ubuntu LLVM 18.1.3 と自作 .def のみ。依存追加・外部のサービスバイナリの取り込みなし。

2026-12-28。`src/sid.h`、`tests/sidcheck`、生成・検査は公開された定数とデータ配置に基づく自作 MIT コード。Ubuntu LLVM 18.1.3 と従来の自作 .def 手順を使用。アカウントデータ、認証情報、Windows のヘッダーやライブラリを同梱しない。

2026-12-28。`src/token.h` と `tests/tokenview` は公開された Win32 仕様による自作 MIT コード。既存の Ubuntu LLVM 18.1.3 ビルド専用ツール、独自 .def から生成した CRT なしの試験 PE を使用。第三者コードと実アカウント情報の追加なし。

2026-12-28。`src/acl.h`、`src/security.h`、`tests/sdcheck` および生成手順は自作 MIT。Win32 公開仕様の構造と定数を使用。従来の Ubuntu LLVM 18.1.3 で自作 .def と CRT なしの PE を生成し、外部セキュリティ実装やデータは追加しない。

2026-12-28。`src/trustee.h` と `tests/trustee` は Win32 公開仕様に基づく自作 MIT コード。従来の Ubuntu LLVM 18.1.3 と自作の .def から生成。外部アカウントデータやライブラリの追加なし。

2026-12-28。`tests/syswide` と検査コードは自作 MIT。Ubuntu LLVM 18.1.3 と自作 .def を使用。追加の割当記録は自作 PE の観測値、公開ジョブ番号、PE ハッシュだけで、外部の OS 部品と実データを含まない。

2026-12-28。`src/sddl.h`、`tests/sdstring` は公開仕様に基づく自作 MIT コード。自作 .def から Ubuntu LLVM 18.1.3 で生成。追加のパーサーや外部データ、Windows バイナリを含まない。

2026-12-28。`src/netadmin.h`、モジュール登録、`tests/netlocal` は自作 MIT コード。netapi32.dll は互換環境内の論理名で、Windows DLL を取り込まない。従来の Ubuntu LLVM 18.1.3、自作 .def と CRT なしの試験 PE を使用。

2026-12-28。`src/policybroker.h`、`src/lsa.h`、命令拡張、`tests/policyview`、`tests/policyjob` は自作 MIT。公開仕様に従い、既存の Ubuntu LLVM 18.1.3 と自作 .def で生成。第三者ポリシー、SDK、実ユーザー情報の取り込みなし。

2026-12-28。ウィンドウ送信・列挙の追加と `tests/popupview`、`tests/popupwire` は自作 MIT。Win32 公開仕様と既存の LLVM 18.1.3、自作 .def を使用。外部の USER32 やその他の依存を追加していない。

2026-12-28。`src/comguest.h`、SHLWAPI 連携、`serviceid`、`assocslot`、`sdlength` は自作 MIT。既存の Ubuntu LLVM 18.1.3 と公開識別子、自作 .def だけを使用。参照環境の DLL、スタブ、型ライブラリ、第三者コードを取り込んでいない。

2026-12-28。`src/workstation.h` と `tests/netstation` は公開 Win32 / MS-NRPC に基づく自作 MIT。既存の LLVM 18.1.3 と自作 .def を使用。ディレクトリサービスや新規依存を含めない。

2026-12-28。共有名とローカルファイル解決、`shareview`、`shareedit`、`sdlength` 改訂、既存 API の観測差修正は自作 MIT。ビルド専用 LLVM 18.1.3 と自作 .def を使用。外部 SMB 実装、Windows ライブラリ、実際の共有設定を取得・同梱しない。

2026-12-28。名簿、NetUser、PE 初期スレッド復帰、`usercall`、`useredit`、`entryback` は公開資料による自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作 .def で生成。認証ライブラリや第三者のアカウント実装は組み込まない。

2026-12-28。ローカルグループ、`groupcall`、`groupedit` は Win32 公開契約に基づく自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作 .def を使用し、SAM や AD の部品と外部ライブラリを取り込まない。

2026-12-28。SDDL 出力、SHLWAPI の公開識別子表、`sdlabels` と改訂版 `sdstring` は自作 MIT。公開仕様と比較試験の数値を使用した。既存の Ubuntu LLVM 18.1.3 と自作 .def 以外の追加依存、Windows 由来のコードやバイナリはない。

2026-12-28。COM 識別子、仮想レジストリ照会、`classid` は公開仕様と公開識別子による自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作 .def で生成。OLE のバイナリ、レジストリハイブ、SDK のコードは組み込まない。

2026-12-28。クラスファクトリの管理、`factory` の 2 つの仮想関数表と試験クラスは自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作 .def でビルド。外部サーバー、ホスト COM、Windows 固有部品の組み込みはない。

2026-12-28。COM の分岐、シェルフォルダー、PIDL、`comfolder` は公開 ABI による自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作 .def を使用。`editpaste` の再試行条件は自作 PE の観測値 96 個。第三者のシェル部品、アイコンやコードを同梱しない。

2026-12-28。ADSI、ローダー一覧の拡張、`adscall`、`adsedit` は自作 MIT。公開識別子と自作比較アプリの観測値を使用し、既存の Ubuntu LLVM 18.1.3 と自作 .def で生成。Active Directory のコード、第三者の IDL、activeds.dll や型ライブラリは同梱しない。

2026-12-28。例外処理の拡張、`jumpback` と `legacyjump` は公開 ABI に基づく自作 MIT。既存の Ubuntu LLVM 18.1.3 でアンワインド情報を出力。CRT、Windows の例外処理コード、第三者ライブラリを組み込まない。貼り付けの記録は自作 PE の数値出力。

2026-12-28。通常ファイルのアクセス制御、保存領域の拡張、`fileacl`、`aclcall`、`acledit` は自作 MIT。既存の Ubuntu LLVM 18.1.3、手書きの宣言と .def のみを使用。Windows の SID やアクセス制御リストの実データは同梱しない。

2026-12-28。シェルの組み込みクラス、文字列容量の補正、`shellclass` と `sdrights` は公開 ABI と自作 PE の出力に基づく自作 MIT。既存の Ubuntu LLVM 18.1.3 のビルド構成と自作の .def を使用。依存関係と同梱条件に変更なし。

2026-12-28。プロセス設定、優先度処理と `faultmode` は自作 MIT。Microsoft の Win32 メタデータ 0a23c13af1db90043d98f5824f42802332ff113e は公開定数値の照合のみに使用。ヘッダー、生成コード、ライブラリを取り込まない。既存の Ubuntu LLVM 18.1.3 と自作の .def を使用。

2026-12-28。仮想スレッドの制御、`threadstate`、`unwindbuf` は公開 ABI に基づく自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作の宣言と .def を使用。Microsoft のヘッダーは定数と構造体の照合のみで、配布物に含めない。

2026-12-28。コンソールの制御処理と `ctrlsignal` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で、例外レコードの初期化は読み取り専用定数とし CRT の補助ルーチンを必要としない。第三者コードの追加なし。

2026-12-28。待機可能タイマーと waitalarm、alarmcall、alarmedit は自作 MIT。既存の Linux 単調時計、ppoll と Ubuntu LLVM 18.1.3 を利用。追加の外部コードや配布物なし。

2026-12-28。MSVCRT のゲスト用関数、宣言、試験 PE は自作 MIT。Ubuntu LLVM 18.1.3 の llvm-dlltool で自作の .def から生成したインポート用オブジェクトのみ参照。`-fno-builtin` と `/nodefaultlib` で外部の実装や起動コードを取り込まない。Microsoft の DLL、ライブラリ、ヘッダーは配布しない。Windows 補助比較ではその環境にある DLL を用いる。最初の合計計算 PE の CRT 非依存は維持。

2026-12-28。旧 CRT の標準ストリームとロック、crtlock は独自実装 MIT。自作宣言と Ubuntu LLVM 18.1.3 の既存手順のみ。旧 SDK や MSVCRT の実装・ライブラリは取り込まない。

2026-12-28。CRT の書き出しと crtwrite は自作 MIT。既存の Ubuntu LLVM 18.1.3 のみ。外部のバッファリングや変換ライブラリを追加していない。

2026-12-28。書式処理と crtprint は独自実装 MIT。既存の Ubuntu LLVM 18.1.3 に組み込みの va_start と va_end で対象ゲストの機械語を生成。リンク用の宣言と既存の CP932 対応表以外の外部部品を追加していない。

2026-12-28。unwinddepth は自作 MIT の追加測定。既存の Ubuntu LLVM 18.1.3 と自作の Win64 宣言を使用し、外部の例外処理コードをリンクしない。

2026-12-28。editpastekey の補助記録は既存の自作 MIT 試験から得た数値のみ。外部コードとバイナリの追加なし。

2026-12-28。msitenant のクライアント、Verify.dll、MSI 生成器の追加構成、隔離試験とメモリ管理は自作 MIT。自作の Winsock 宣言を再利用し、集成体の残りの 0 初期化を明示した。Ubuntu LLVM 18.1.3、外部のヘッダー・ライブラリを参照しない既存手順。自作 PE とそのハッシュは試験用にリポジトリに含める。外部の VPN、DLL、ネットワークライブラリは追加していない。

2026-12-28。RtlUnwindEx 作業領域の修正は自作 MIT。editcread の比較用数値は自作 PE の観測値。追加の第三者依存なし。

2026-12-28。filelink、共有の検査報告部、読み取り制限と回帰試験は自作 MIT。msilink と filelink を既存の LLVM 18.1.3 から CRT なしで生成した。既存の非公開の Windows 1.106.6 媒体は参照宣言の照合のみに用い、第三者の実装、コード断片、実行ファイルと素材をソースや配布物に追加していない。

2026-12-28。スレッド優先度と threadrank は自作 MIT。既存 Ubuntu LLVM 18.1.3 で両 ISA を生成。CRT と新規の第三者依存なし。

2026-12-28。省略したゼロ領域へのアクセス処理、zeroimage と msipair の更新は自作 MIT。既存 Ubuntu LLVM 18.1.3 で両 ISA を生成し、MSI は既存の自作ツールで作成。ゼロ配列と初期値は自作で、第三者コード、素材、追加の依存なし。

2026-12-28。ARM64 の巻き戻し処理と自作試験 3 本の期待値を実測に沿って変更。追加依存なし。参照側から持ち込んだコード、DLL、素材なし。

2026-12-28。初期スタックの消去処理と試験は自作 MIT。Linux ABI 参照のみでリンク、同梱、依存の追加なし。

2026-12-28。loadmeta、配置の集計と共有のゼロ領域計算は独自実装 MIT。試験 PE は既存の Ubuntu LLVM 18.1.3、CRT なし。第三者から取り込んだ断片や新しい依存なし。検査対象の配布物、実行コード、パス情報とその複製は同梱しない。

2026-12-28。インポートの割当検査は独自実装 MIT。変形試験は既存の自作 msiimport の作業コピーのみを使用。追加依存なし。

2026-12-28。debugdir のローダー、試験、入力は自作 MIT。[PDB 参照名の指定](https://learn.microsoft.com/en-us/cpp/build/reference/pdbaltpath-use-alternate-pdb-path?view=msvc-170) を参照し、既存 Ubuntu LLVM 18.1.3 で生成。各 2560 バイトの PE の CodeView 内に lld-link が付ける 16 バイトの識別子（末尾に LLD PDB.）、Age、固定名 Fixture.pdb を確認。識別情報にはツールのコードが含まれず、PDB 自体は同梱しない。CRT、追加のライブラリ、第三者のシンボルなし。

2026-12-28。拡張インポート範囲の検査は独自実装 MIT。試験は既存の自作 PE の作業コピーのみ。新しい依存なし。

2026-12-28。制御情報の診断と loadmeta の更新は独自実装 MIT。従来の Ubuntu LLVM 18.1.3、既存 DEF を使用した。第三者コード、追加ライブラリ、検査対象の同梱なし。

2026-12-28。公開枠の割当と exportpool の C、試験、ビルドは独自実装 MIT。Ubuntu LLVM 18.1.3 と既存の自作 DEF を使用。DLL は CRT、外部インポートともなし。元の PE と DLL だけを Windows 比較に使い、作業コピーは同梱しない。

2026-12-28。ロード構成、ワーカーの乱数取得と gscookie、gsunused は自作 MIT。既存の Linux getrandom ABI、Ubuntu LLVM 18.1.3 と自作 DEF を利用。CRT のスタートアップやセキュリティ用ランタイムは組み込まない。追加依存なし。

2026-12-28。CFG 検査、API への接続、cfguard の関数、初期値、表の宣言は自作 MIT。既存 Ubuntu LLVM 18.1.3 の clang -Xclang -cfguard と lld-link /guard:cf が出力する検査呼び出し、表、再配置を自作 OBJ と PE で確認した。未初期化時は停止する自作処理を使用。CRT、Microsoft の保護ライブラリ、第三者製 DLL、外部の実装断片を取り込んでいない。

2026-12-28。デスクトップの初期スタック設定、既存の自作背景の展開処理と境界試験は自作 MIT。新たな素材、ライブラリ、生成ツールは使用していない。

2026-12-28。manyframes の C、DEF、2 ISA のアセンブリ、関数表、試験、生成手順、読み込み検査は自作 MIT。既存 LLVM 18.1.3 の組み込みアセンブラーで自作の繰り返し指定を展開し、lld-link が RVA を解決した。CRT、他者の例外処理ルーチン、Windows のヘッダーや DLL を取り込まず、2 個の PE は適合試験用。

2026-12-28。gspreset、gsother は自作 MIT の C、既存の自作 DEF と Ubuntu LLVM 18.1.3 の `-fstack-protector-strong` を使用。[Clang オプション](https://clang.llvm.org/docs/ClangCommandLineReference.html#cmdoption-clang-fstack-protector-strong) を確認。両 ISA の OBJ でコンパイラーの追加した呼び出し先と変数がこの自作 C 内で解決され、未解決のシンボルは自作 DEF にある 3 API のみと確認した。CRT、外部プロテクター、第三者の実装やライブラリを取り込まない。4 本の PE は試験用。

2026-12-28。MSI 停止理由の診断と試験は自作 MIT。既存の LLVM、シェル、試験用 DLL を使用。アプリの媒体や証明書、追加の依存は配布物に含めない。

2026-12-28。公開関数の番号指定の測定と DEF は自作 MIT。元の自作 DLL を再利用し、監査済み LLVM 18.1.3 で追加の 2 PE のみを生成した。公式 MSI の照合用 PowerShell スクリプトも自作 MIT。既存の Windows 比較機の PowerShell 7.6、.NET 10、Windows の Authenticode サービスを利用。1.106.6 は依頼対象の検査データで、本体からリンクや呼び出しをせず、再配布物に含めない。信頼ストアの変更も行わない。

2026-12-28。ホスト成果物の配置手順は自作 MIT、既存の Ubuntu の coreutils と Bash を使用。埋め込みコード、配布物とその許諾には変更なし。

2026-12-28。largeimage の C、アセンブリと埋め込み用の数値、試験と起動用スクリプト、ローダー拡張は自作 MIT。既存の自作 DEF と監査済み Ubuntu LLVM 18.1.3 のみで PE を 2 個生成し、適合試験用に同梱。CRT、第三者の素材、公式アプリのコードを含まない。

2026-12-28。PE32+ のクッキー初期化と比較処理は自作 MIT。既存の自作 PE とその数値観測のみを利用し、新規依存や配布素材なし。

2026-12-28。ordstatus の C、DEF、試験、ローダーのエラー処理は自作 MIT。従来の LLVM 18.1.3 で CRT なしの PE を 2 本生成し、適合試験に使用。Windows モジュールは参照試験の環境でのみ OS が提供する。外部の DLL や公式 MSI は配布対象に含めない。

2026-12-28。serviceimage の C、DEF、アセンブリ、試験とメモリ配分は自作 MIT。既存の Ubuntu LLVM 18.1.3 で PE 2 本を生成した。データ領域は自作の数値とゼロ埋めのみ。Windows の DLL は配布物や生成用入力に含めない。

2026-12-28。longsvc、MSI の生成と分割転送の試験は自作 MIT。既存の自作サービス、DEF、MSI 作成器、既存の LLVM 18.1.3 を使用した。PE のデータ領域は自作の数値とゼロ列、MSZIP の格納ブロックと追加 FAT は自作。第三者のサービス、Windows の DLL や圧縮ライブラリを使用していない。

2026-12-28。ordgap の C、DEF、DLL、呼び出し元と試験は自作 MIT。既存の自作 report.def と LLVM 18.1.3 を使用し、CRT と外部ライブラリを含めない。適合試験のため 2 ISA の EXE と DLL を格納した。

2026-12-28。fullsvc の非圧縮 PE、CAB の固定符号の作成処理、承認と試験は自作 MIT。既存の LLVM 18.1.3 と自作 longsvc のソース、DEF を使い CRT なしで 2 ISA 各 1 本を生成。追加のコンプレッサーや外部ライブラリはない。公式 MSI の配布と同梱は行わない。

2026-12-28。cfdispatch、msiguard の C、DEF、アセンブリと MSI 作成器は自作 MIT。既存の Ubuntu LLVM 18.1.3 の制御フロー保護付きコンパイルとリンクを使用。各ゲストの EXE と DLL は各 1 本。検査関数の初期値、TLS、DLL の初期化と終了処理は自作。CRT や外部実行ライブラリの取り込みはない。

2026-12-28。再接続の観測とクリップボードの再試験は自作 MIT。追加の数値列は使い捨ての比較用 Windows 上で自作 PE が出力した試験値。実装や配布物への新規依存なし。

2026-12-28。`src/sha256.h`、`src/bcrypt.h`、`tests/hashbytes.c`、`tests/cng`、対応する生成手順と検査は自作 MIT。FIPS 180-4 の計算式と規定定数、公開 Win64 関数名と ABI を使用。サンプルコード、外部暗号実装、SDK、DLL、CRT を取り込まず、既確認 LLVM 18.1.3 と自作 DEF で両 ISA 用の PE を作成した。`sha256sum` は既存のホスト試験専用。Windows の bcrypt.dll は参照環境内のみ。新しい依存や配布物はない。

2026-12-28。MSI の読み取りと検査用の `msidigest`、PowerShell 7 の比較処理は自作 MIT。既存の自作 DEF と確認済み LLVM 18.1.3 を再利用した。公開する公式媒体の検査値はサイズと SHA-256 のみ。配布対象に外部の DLL、MSI、SDK、ライブラリを追加しない。Windows の MSI、CNG、署名検証、ファイアウォールは比較ホスト上の OS 機能。

2026-12-28。`tests/msidigest/ReadOnlyMsi.cs` と `verify.ps1` は自作 MIT。専用の比較環境の [PowerShell 7.6 Add-Type](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.utility/add-type?view=powershell-7.6)、.NET 10 と Windows 同梱の msi.dll を使用する。宣言は公開 ABI に基づき、[ネイティブ参照先の検索](https://learn.microsoft.com/en-us/dotnet/api/system.runtime.interopservices.dllimportsearchpath?view=net-10.0) は System32 に限定した。比較用コードのコンパイルは Windows 内のメモリ上のみ。コンパイラ、参照アセンブリ、DLL、顧客バイナリはランタイムに結合せず配布しない。

2026-12-28。`cfslots` と追加のローダー検査は自作 MIT。Windows SDK 10.0.28000.3231 の公開 ABI の欄名、幅、フラグ値のみを参照。ヘッダー、実装、ライブラリを取り込まず、既存の LLVM 18.1.3、DEF、試験用 CFG 定義を利用した。

2026-12-29。AF_INET6 対応、ブローカーと `tests/net6` は自作 MIT。既存の監査対象 LLVM 18.1.3 と自作 DEF、既存の試験用宣言を使った。WinSock の公開 ABI を再現し、新たな依存、外部ソケット、配布ライブラリを追加していない。

2026-12-29。`tests/msidigest/control.ps1` と `subject.ps1` は自作の参照試験。参照環境にインストールされている PowerShell 7 の実行ファイルと DLL を署名の比較用に読み取り、版、ファイル名と判定を記録する。実体、証明書、コードの複製を配布物とリポジトリに含めない。ランタイムへの依存追加なし。

2026-12-29。`tests/msidigest/image.ps1` は Microsoft 公開仕様に基づく独自の読み取り専用試験。Windows 参照機上の PowerShell 7 付属 .NET の PEReader、AsnReader、SignedCms、IncrementalHash、X509Chain を比較の際だけ利用し、版をログに記録する。外部パッケージ、SDK のヘッダーや実装断片、MSI の構成物、比較用バイナリは取り込まない。

2026-12-29。`src/ipnumber.h` と `tests/iptext` は自作。Win32 API と RFC 4291、5952 の規則を参照。既存の LLVM 18.1.3 で `tools/iptext-probe` から CRT なしの PE を 1 本ずつ生成。自作の wsname のインポート定義を再利用し、他のネットワークライブラリを組み込まない。

2026-12-29。`guest/network` の名前解決、`guest/system` との共通処理、`tests/dns` を自作ソースから LLVM 18.1.3 と既存の自作インポート定義で各 ISA ごとに 1 回生成した。実装と試験の変更に対応するハッシュは各ディレクトリの SHA256SUMS に記録。ネットワークサービス、システムサービスともサーバー試験向けで CRT や外部の DNS 実装には依存しない。

2026-12-29。自作の `tests/wslookup` と追加ケースを含む更新版 `tests/iptext` の PE を LLVM 18.1.3 で各 ISA ごとに 1 回生成した。再生成は `tools/wslookup-probe` と `tools/iptext-probe`。インポート定義も既存の自作定義から作成し、Windows のヘッダー、ライブラリ、CRT は未使用。

2026-12-29。RDP 比較では参照用 Windows に付属する TerminalServer.admx をその環境内で読み取り、定義 3 件に対応する値の有無または整数のみを報告する。テンプレートと実装の断片は持ち出さない。比較用の証明書も従来どおり監査済み Node.js 24.21.0 の標準機能で都度生成する。

2026-12-29。`tests/msidigest/stamp.ps1` は公開仕様と .NET 10 の比較機上の Rfc3161TimestampToken を使う独自の検査。ローカル時計の変更、ルートの追加、外部のサービスやタイムスタンプ発行、比較機の実装の配布は行わない。

2026-12-29。`tests/msiguard/probe.h` 内の RVA 宣言と生成後の表検査は自作。既存の LLVM 18.1.3、Bash と coreutils のみで製作し、自作の DLL と対象 MSI のハッシュを更新。アセンブラーとリンカーの実装断片、外部 DLL、他社の MSI やデータは取り込まない。

2026-12-29。`src/netoptions.h` と `tests/sockopt` のオプション処理と試験は自作。既存の LLVM 18.1.3、インポート定義と `tools/sockopt-probe` で各 ISA 向けの PE を 1 回ずつ生成。外部ネットワークや Linux のソケットライブラリへの依存追加はない。

2026-12-29。`src/netspans.h`、`tests/wsabuf`、`tools/wsabuf-probe` は公開仕様に基づく自作。既存の LLVM 18.1.3 のみで PE を作成した。新たな SDK、ライブラリー、外部通信や配布部品の追加はない。

2026-12-29。重複 I/O は既存の自作のソケット、完了ポート、パイプ用待機処理で仲介する。`src/netasync.h`、`tests/wsaover`、`tools/wsaover-probe`、改訂した `tests/sockopt` とテスト用 API 宣言は自作。既存の LLVM 18.1.3 で各ソース版・各 ISA につき 1 回生成。リンク対象の追加や外部ソースの取り込みはない。

2026-12-29。`tests/rdp-chain.ps1` は参照機の既存の PowerShell 7、.NET 10 用の自作試験コード。既存のテスト用 Node.js 24.21.0 からプロセス内で作った公開証明書のみを渡す。ライブラリー、秘密鍵、第三者の資産の取り込みやサーバー用の依存追加はない。

2026-12-29。`src/netevents.h`、`tests/wsanotify`、`tools/wsanotify-probe` は自作。既存の LLVM 18.1.3 で API のインポート宣言と自作の C から PE を生成。ランタイム、サーバーや配布物の依存は変更なし。

2026-12-29。IPv6 経路に対応した guest/network、guest/system、tests/iphelper は公開 ABI と自作の宣言を使い、既存の LLVM 18.1.3 で各 ISA につき 1 回生成した MIT の自作 PE。既存の配布範囲を維持し、外部コードや追加のライブラリは含めない。

2026-12-29。RDP 管理証明書の読み取り、Windows 用起動スクリプトと [一時的な試験用の証明書発行](../tests/rdp/managed.cjs) は自作 MIT。既存の Node.js 24.21.0 組み込み API と配備先の Windows 標準機能を利用。第三者の証明書、鍵、依存モジュールの追加なし。管理者が用意する鍵と証明書は各配布物・ゲストに含めない。試験用認証局の鍵は試験プロセス内に限る。

2026-12-29。volatile 情報の扱いは自作 MIT。Microsoft と LLVM の宣言でフィールドの幅と位置を照合した。ヘッダーの取り込み、新しい依存・配布物なし。検査対象はリポジトリ内の自作 cfguard と msiguard から試験用に作る一時的なデータのみ。

2026-12-29。[検査 PE](../tests/installstate) と [生成手順](../tools/installstate-probe)、[照合ツール](../tools/tailscale-status)、仲介処理は自作 MIT。既存の確認済み Clang、llvm-dlltool、lld-link 18.1.3 と独自宣言を使用し、CRT、SDK 由来のコードや新たな実行時依存を含まない。SHA-256 は既存の自作実装。公式展開物の測定値のみ記録し、Windows 版 Tailscale のプログラムや私用ボリュームは配布しない。

2026-12-29。[自作サービスの登録用媒体](../tests/msicache)、生成・比較ツール、[試験](../tests/install-cache)、キャッシュ転送の実装は自作 MIT。既存のテスト用 Clang と LLD、GNU coreutils の dd、GNU diffutils の cmp 等を使用。独立した試験用の Linux ELF と媒体は配布物の対象外。既存の両 ISA の自作サービス PE を再利用し、Microsoft のコードや Tailscale のデータは試験媒体に含めない。

2026-12-29。[MSI サービス欄照会](../tests/msisvcfields) と [SCM 設定照会](../tests/svcconfig) のソース、データと検査は自作 MIT。既存の確認済み Clang、llvm-dlltool、lld-link 18.1.3 と独自の宣言を再使用。公開された Windows サービス名を識別する。公式媒体の説明文、資格情報、コードと署名は転用・配布しない。

2026-12-29。保存したサービスの再開、承認照合と試験は自作 MIT。既存の自作 PE のみを起動し、新しい依存物、配布物やツールを追加しない。

2026-12-29。svcroute、msiroute と仲介処理は自作 MIT。既存の宣言ファイルと自作 PE・MSI 生成処理を利用。ビルド専用ツール Clang、llvm-dlltool、lld-link は 18.1.3。システム DLL、第三者ライブラリ、SDK のヘッダーを取り込まない。

2026-12-29。共有サービスへの同時照会の仲介処理、更新した自作サービスとパッケージは MIT。ツールと外部依存の変更なし。

2026-12-29。svclocal と msilocal の PE・MSI、試験、パイプの許可検査は自作 MIT。既存の宣言を組み合わせてビルド専用の import library を作る。Clang、llvm-dlltool、lld-link 18.1.3 を継続使用し、公開報告からコード、画像、識別情報を取り込まない。

2026-12-29。svcasync と msiasync のテスト用 PE、パッケージの生成、仲介処理は自作 MIT。既存の自作クライアント、API 宣言と Clang、llvm-dlltool、lld-link 18.1.3 を使う。外部由来の通信処理を組み込んでいない。

2026-12-29。MSI 内の PE 読み取り検査、仲介ルール、試験は自作 MIT。既存の自作テスト PE、Clang と LLD 18.1.3 のみを使用。Tailscale 1.106.6 は別保管の検査データで、バイナリ、コード、表示素材の取り込みと配布は行わない。

2026-12-29。非アクティブ時の CastGuard 用初期値の検証と試験は自作 MIT。変更して試すバイナリは自作 msiguard のみ。新規のリンク、配布素材、生成ツールはない。

2026-12-29。ARM64 の処理と ctxclear の C、アセンブリ、関数表は自作 MIT。従来の自作出力ルーチンと manyframes の API 宣言を再利用。Clang、llvm-dlltool、LLD 18.1.3 だけでテスト用 PE を生成。OS の例外処理コード、ライブラリ、バイナリの取り込みはない。

2026-12-29。自作 MIT の関数表検査、例外検索、langentry と langcall の試験を追加。公開 ABI を参照し、既存の自作試験ヘッダーと関数宣言、Clang、llvm-dlltool、LLD 18.1.3 を使用。外部 SDK のコード、生成済みバインディング、OS の例外処理コードを取り込んでいない。

2026-12-29。AMD64 の連結情報と ARM64 の命令位置、splitwalk、armframes の処理とテストは自作 MIT。既存の自作宣言と Clang、llvm-dlltool、LLD 18.1.3 のみを使用。公式媒体は別管理の比較データ。ランタイムの追加依存、外部アセンブリやコードの取り込みはない。

2026-12-29。v2 の巻き戻し、インポート範囲の検査、endwalk と記述子の試験は自作 MIT。MSVC の公開資料と LLVM の公開議論を参照した。LLVM のソースやテストは取り込んでいない。既存の自作宣言とビルド専用の Clang、llvm-dlltool、LLD 18.1.3 を継続使用。ランタイムと配布物への第三者部品の追加はない。

2026-12-29。保存先の EXE 読取と検査、境界テストは自作 MIT。従来の公開 PE 仕様と自作ローダーを使用する。非公開の入力媒体とボリュームは配布物やコードに含めない。新規の第三者依存なし。

2026-12-29。IP 経路とアドレスの照会、表の受け渡し、試験用宣言、iproutes と ipaddresses の PE は独自実装 MIT。Microsoft Learn の公開仕様を確認し、Windows SDK のヘッダー、ライブラリ、コード例は取り込んでいない。従来の Clang、LLD、llvm-dlltool 18.1.3 以外にビルド依存やランタイム部品の追加なし。

2026-12-29。msifeatures、msiplanslots と MSI テーブルの検査は自作 MIT。既存の自作宣言とビルド専用の Clang、llvm-dlltool、LLD 18.1.3 を使用する。Tailscale 1.106.6 の私有 MSI に収録された Microsoft.WindowsAppRuntime.Bootstrap.dll、フォント、Wintun、アプリ本体と UI はいずれも配布対象外で、リンク、実行用依存への追加、再許諾は行わない。アプリやドライバーのホスティング権、各ファイルの配布権、受入れ可能な構成は別途確認する。

2026-12-29。msichoice、msichoiceref、msipick、guest/pick と選択処理は本体と同じ自作 MIT。自作 MSI は既存の独自生成器と自作テキストのみ。既存のビルド専用 Clang、LLD、llvm-dlltool 18.1.3 を使用。新規の外部ライブラリ、SDK、CRT、再配布物なし。第三者の MSI やその展開先はテスト配布物、イメージ、Git に含めない。

2026-12-29。直接エクスポートの検査と試験用の表は公開 PE 仕様に基づく自作 MIT。追加依存なし。DLL の実体やコードは保存物、配布物に取り込まない。

2026-12-29。公開 MSI の失効確認には参照 Windows に備わった .NET 10.0 の X509Chain を使う。Windows 向け比較試験だけの変更で、サーバーや配布物に .NET、証明書、失効リスト、Windows の部品を含めない。

2026-12-29。msiscope は本体 MIT の自作 MSI。既存の msitenant、msidll、services の固定 PE を組み合わせ、追加のゲストコンパイルなし。ビルド用の独自生成器と監査済みの Clang、LLD 18.1.3 以外の依存追加なし。

資源上限の読み戻しは独自の Linux システムコール実装を使う。新規ライブラリはない。

2026-12-29。[Tailscale 利用規約](https://tailscale.com/terms) 2.1～2.4、[WiX 6.0.2 の許諾原文](https://github.com/wixtoolset/wix/blob/v6.0.2/LICENSE.TXT)、[同リリースの利用条件](https://github.com/wixtoolset/wix/releases/tag/v6.0.2) を確認。対象の MSI に含まれる個々のバイナリの由来を日付やファイル名から確定しない。比較用 1.106.5 と導入対象 1.106.6 は依頼されたアプリの非公開の入力。WiX のビルドツールやライブラリは採用せず、アップストリームのソース、DLL、NuGet、生成コードをサーバーや配布物に含めない。MS-RL と保守費の適用範囲や商用利用条件が未確定の構成を依存に加えない。

2026-12-29。record-source は本体の CFB 処理と SHA-256 を再利用する独自のホスト向け比較用補助プログラム。MIT、既存の Clang と LLD 18.1.3 で libc なしの静的 ELF をビルドする。既存のビルド専用シェル、sha256sum、cmp と自作 msidigest PE を使う。Linux 配布用ランタイムと Windows クライアントには追加しない。配布元の DLL を成果物や自作 PE に含めない。

msistates は自作の MSI と Windows API 宣言だけを含む MIT の比較用プログラム。既存の Clang、llvm-dlltool、LLD 18.1.3 で CRT なしの PE を生成する。新規依存なし。

2026-12-29。ファイル署名の照合は参照環境にある PowerShell 7.6 と .NET 10.0 の機能だけを使う。公開 MSI の照合専用ファイルは一時入力とし、アーカイブやサーバーに含めない。再許諾とホスティング権はこの試験の対象外。

msinames と MSI の ANSI 経路は本体と同じ MIT の自作コード。既存の比較用 MSI と自作のインポート宣言、Clang、LLD、llvm-dlltool 18.1.3 を使用。Windows のライブラリ、追加依存、CRT は含まない。

Linux v6.12 のシステムコール番号と man-pages の公開 ABI を確認した。権限検査は自作の freestanding コード。ヘッダーの取り込み、外部コマンドの追加、バイナリ同梱なし。

attacherr は自作の C、インポート宣言、MSI 作成処理と自作 DLL。MIT、Clang、llvm-dlltool、LLD 18.1.3、CRT 不使用。エラーの再現に第三者のコードやデータを含めない。

pageperm の C、DLL、API 宣言、プローブと試験は自作の MIT。Clang、LLD、llvm-dlltool 18.1.3 で生成する。Windows の配布物や新規の依存を含まない。

lockpool は自作の MIT 試験プログラムで、Clang、LLD、llvm-dlltool 18.1.3 の既存構成を使用。自作宣言と公開 Win32 API の呼び出しのみ。CRT、新規の依存、第三者の素材を含まない。

failcode と codeparent は自作の MIT 試験 PE。公開命令、独自の C、API 宣言、既存の LLVM 18.1.3 を使用。第三者バイナリ、ランタイム、システムの障害報告画面を含めない。

gsformat と latinclass は既存の gspreset と strprofile と同じビルド条件で作成した MIT の自作試験コード。LLVM 18.1.3。スタック検査の関数も手書きで、外部 CRT、Windows ヘッダー、Windows のデータファイルを取り込まない。

singlejp は MIT の自作試験。既存の LLVM 18.1.3、手書きの API 宣言とインポート定義だけを使う。Windows のコードページファイルや NLS テーブルを取り込まない。

guardload は自作の MIT 試験 PE と DLL。LLVM 18.1.3 のスタック検査命令と自作の検査関数を使う。第三者の CRT、ライブラリやヘッダーは含まない。

latindir は既存の latinclass と同じ、LLVM 18.1.3 を使う自作の MIT 試験 PE。試験に含めるのは公開文字コード、手書きの宣言と計測コードで、外部の分類表を組み込まない。

callret は自作の MIT 試験 PE。LLVM 18.1.3、独自の C とアセンブリ、既存の手書きのインポート宣言だけを使用する。

cpclass は自作の MIT 試験 PE。既存の LLVM 18.1.3 と同じ API 宣言を使い、比較用 Windows の文字表を取り込まない。

[公式 Windows オフライン版](https://pkgs.tailscale.com/stable/#windows) 1.106.6 も個別に依頼された私有クライアント導入に使う照合用入力。既存の [Tailscale 利用規約](https://tailscale.com/terms) と同じ条件を適用し、任意の照合時にだけ取得する。実行ファイル、内包する部品とそのコード、鍵、認証情報を配布物やリポジトリへ含めない。比較専用 Windows の署名判定には既存の PowerShell と標準 API のみを使う。

userlevel は MIT の自作試験 PE。LLVM 18.1.3 のみで生成し、公開仕様の命令と手書きのベクトル例外ハンドラーを使う。

guardruns は LLVM 18.1.3 を使う MIT の自作 PE。guardload の自作 DLL を再利用する。外部の DLL および CRT を取り込まない。

2026-12-29。比較専用の [CAB リーダー](../src/cabinet-source.c)、[LZX 復号](../src/lzx.h)、[媒体比較](../tools/compare-bundle-record) と試験は本体と同じ MIT の独自実装。設計書の MS-CAB、MS-PATCH、FCI の公開仕様を参照。第三者の復号器、SDK ヘッダー、配布物のコード、表、素材の取り込みはない。従来の LLVM 18.1.3 で両 Linux CPU 用にビルドし、外部ライブラリをリンクしない。比較用の Bash と既存のホストコマンドは配布しない。Tailscale 1.106.6 の署名済み媒体、個別 DLL、展開結果は利用者用の非公開入力で、プロジェクトにも OCI にも含めない。顧客向け配布・ホスティングの権利は未確認。

2026-12-29。CS、CurrentEL の命令処理、アクセス違反の診断と [自作の異常終了試験](../tests/denial) は MIT。両 CPU の PE は `tools/denial-probe` で既存の LLVM 18.1.3 を用い CRT なしで生成。参照 Windows では異常終了用 PE を起動しない。ホストや配布物への依存追加なし。

2026-12-29。Thread Stack Size 等の公開文書を基にしたスタック管理と [threadspace](../tests/threadspace) は MIT 自作。`tools/threadspace-probe` は既存 LLVM 18.1.3 のみ、CRT 不使用。新規依存なし。比較に使う自己生成 PE とメモリ検査に他社 OS のコード・データは含まない。

2026-12-29。即時アクションのスレッド制御と [通知順の検査](../tests/msithread/probe.h) は MIT 自作。`tools/msithread-probe` と `tools/author-msi --thread-action` は既存の LLVM 18.1.3 で独立に作成した DLL と MSI を使う。外部の実装、生成物、依存追加なし。

2026-12-29。インストーラーのメモリ再配置と境界・復元試験は既存の MIT 自作ローダーの変更。依存・配布対象の追加なし。

2026-12-29。共有ページの部分実装、`tests/sharedcpu` と `tools/sharedcpu-probe` は MIT 自作。既存の LLVM 18.1.3 で CRT なし、Windows の共有ページやヘッダーを収録しない。新規依存なし。

2026-12-29。`src/guestentropy.h`、乱数 API と `tests/randomapi` は自作 MIT。既存の Linux システムコールを起動時に使用。LLVM 18.1.3 で自作定義からインポート表を生成する。OS 付属の DLL、外部乱数ライブラリや新規の依存は組み込んでいない。

2026-12-29。PRFM / PRFUM の命令判定と境界試験は Arm 公開仕様を参照した自作 MIT。独立した自作アセンブリ入力の確認に既存の LLVM 18.1.3 を使用。外部の実装と新規依存なし。

2026-12-29。`tests/procfault`、`tests/ntlookup`、診断と検査は MIT 自作。公開 API 名と自作の定義のみ使用。CRT なし、既存の LLVM 18.1.3。第三者のモジュールやエクスポート表を取り込んでいない。

2026-12-29。未解決名の診断拡張、MSI 公開プロパティの照合、`tests/msioption` と `guest/option` は MIT 自作。`tools/msioption-probe`、`tools/option-host` は既存の自作定義と LLVM 18.1.3 で CRT なしの PE を生成。既存のサービス PE を置換していない。新規依存なし。

2026-12-29。TEB 参照、`tests/currentpeb` と `tests/waitpacket` は自作 MIT。既存の LLVM 18.1.3 で CRT なしの Windows PE を生成。Windows のヘッダー、ライブラリとその他の第三者コードの収録なし。

2026-12-29。例外の復帰診断と `tests/resumefault` は自作 MIT。既存の LLVM 18.1.3 で CRT なしの PE を作成。外部の実装、バイナリと新規依存の収録なし。

2026-12-29。共有時刻、API と `tests/sharedtime` は自作 MIT。LLVM 18.1.3 で自作定義から CRT なし PE を 2 種生成。新しい依存、Windows のソース・ライブラリや実行時素材の収録なし。

2026-12-29。大きな仮想予約と `tests/widereserve`、`tests/sharedtime` の動的照会は自作 MIT。既存 LLVM 18.1.3 で各試験構成を CPU 別に 1 回生成。追加の依存なし。

2026-12-29。NT 待機完了通知、IPC、ブローカーと検証は公開 API 定義と独立した実測に基づく自作 MIT。比較に既存 `tests/waitpacket` の同一 PE を使用し、新たな依存はない。

2026-12-29。初回アクセスでの割当、区間操作、モデル試験と `tests/lazycommit` は自作 MIT。既存 LLVM 18.1.3 で CRT なし PE の両 CPU 版を各 1 回生成。新規依存なし。

2026-12-29。サービス待機の通信形式と検査は自作 MIT。外部の実装と新規依存なし。

2026-12-29。NT/RTL の時計、プロセッサー番号と公開先照合、`tests/ntclock` は公開仕様と独自の試験に基づく自作 MIT。既存の LLVM 18.1.3 を使い CRT なしの試験 PE を 2 種生成。新規依存なし。

2026-12-29。PSHUFLW・PSHUFHW と境界テストは Intel 公開仕様に基づく自作 MIT。自作アセンブリ 3 例の符号を既存 LLVM 18.1.3 の llvm-mc で独立に確認。外部アプリの命令列や実装を転載していない。新規依存なし。

2026-12-29。ゲスト内のスレッドハンドル複製と `tests/threadcopy` は Win32 公開仕様に基づく自作 MIT。既存の LLVM 18.1.3 から CRT を含まない試験 PE を AMD64、ARM64 各 1 個生成。新規依存なし。

2026-12-29。無名の通知の権限変換と比較用 `tests/packetaccess` は Win32 の公開 API と自作試験に基づく MIT。引き続き LLVM 18.1.3 で CRT なしの AMD64 と ARM64 の PE を 1 回ずつ生成。新規依存なし。

2026-12-29。アドレス待機と `tests/rtladdress` は公開 API、関数宣言の情報と自作の試験に基づく MIT。外部のヘッダー、実装の取り込みなし。既存の LLVM 18.1.3 を用い、CRT なしの各 CPU の PE を 1 回ずつ生成。新規依存なし。

2026-12-29。専用ディスパッチャーと試験、`guest/installer` は自作 MIT。既存の LLVM 18.1.3、`tools/installer-host` で AMD64、ARM64 の各 1 個を生成。CRT なし。ゲストへ渡す PE のインポートは自作の KERNEL32、ADVAPI32、IBSERVICE、MSI、OLE32。Windows の部品および外部通信機能の追加なし。

2026-12-29。登録表の接続と自作 `tests/rtlvectors` は本体と同じ MIT。既存の LLVM 18.1.3 による両 CPU の CRT なし PE を含む。新規依存なし。

2026-12-29。プロセス間の待機要求の形式と `tests/manywait` は自作 MIT。既存の LLVM 18.1.3 による AMD64、ARM64 ごとの CRT なし試験 PE を含む。新規依存なし。

2026-12-29。デバッグ API の接続と自作 `tests/debugout` は本体と同じ MIT。既存の LLVM 18.1.3 と自作の宣言から両ゲストを生成、CRT と新しい依存なし。

2026-12-29。独自の NT 取り出し処理と `tests/ntdequeue` は MIT。自作宣言と LLVM 18.1.3 で両 CPU 分を生成した。新規依存なし。

2026-12-29。専用インストーラーの処理枠、待機最適化、`tests/msislice` と計測は独自実装、MIT。自作 DLL は LLVM 18.1.3 の既存のビルド用構成、CRT なし。自作 MSI 作成器へ渡し、同じ列の DLL とパッケージのハッシュを両ホストで検査する。第三者の配布物、ライブラリ、ホスト呼び出し許可の追加なし。

2026-12-29。`tests/msiresident` のクライアントと DLL、合成 MSI の作成器、モードと検査は独自の MIT コード。既存の LLVM 18.1.3 による両 ISA の CRT なし PE。外部の実行環境・製品ファイル・ライブラリの追加なし。

2026-12-29。`src/installcatalog.h`、管理要求の仲介、`tests/msiscmview` は MIT 自作。`tools/msiscmview-probe` で審査済みの LLVM 18.1.3 により自作 C と .def から CRT なし AMD64・ARM64 DLL を各 1 回生成。`tools/author-msi --catalog` で既存の自作サービス PE、先行 DLL とともに試験用 MSI へ格納。各 DLL は同ディレクトリの SHA256SUMS、各 MSI は PACKAGES.sha256 に固定。テストリポジトリに自作 DLL を保持し MSI は試験時のみ生成する。サーバー・顧客へテスト DLL や外部製品を同梱しない。新規の第三者依存はない。

2026-12-29。`src/msipid.h` と `tests/msipid` は自作 MIT。既存の審査済み LLVM 18.1.3 と `tools/msipid-probe` で AMD64 と ARM64 の試験 PE を各 1 回リンク。CRT なし。埋め込んだ小さな MSI データは `tests/msipkg` の自作生成器によるもので、公開サンプルの流用なし。MSI と PE の SHA-256 を固定し、試験用に限って同梱。外部依存、提供サービスの配布物の追加はない。

2026-12-29。共有サービスの追加照会、計測、`tests/scscalar`、`tools/scscalar-probe` は自作 MIT。両 CPU 分の CRT なし試験 PE は既存審査済みの LLVM 18.1.3 と自作の宣言・インポート定義で生成、ハッシュは同梱の SHA256SUMS。外部コードや顧客用依存の追加なし。

2026-12-29。CPU とスレッドの処理経路、停止未報告の `tests/scearly` と `tools/scearly-probe` は独自実装 MIT。審査済み LLVM 18.1.3 と既存の自作 services 用定義で CRT なしの PE を両 CPU 分作成。配布物に外部要素の追加なし。

2026-12-29。通知処理、`tools/msialert-probe` と `tests/msialert` は自作 MIT。既存の独自 MSI、宣言、審査済み LLVM 18.1.3 で両 CPU 用の CRT なし試験 PE を生成。日本語と英語の書式は公開仕様に沿う。外部のメッセージ資源の取得・同梱なし。

2026-12-29。パッケージ割り当て、`tests/msicode`、`tests/msilaunch`、`tests/msiassigned` と作成・試験ツールは自作 MIT。承認済み LLVM 18.1.3 と自作定義で各 PE・DLL を生成。合成 MSI の作成は既存の自作生成器、版固定は各 SHA256SUMS と PACKAGES.sha256。私有媒体の表・DLL・インストール状態を同梱しない。

2026-12-29。システム表、`tests/msitablelist`、`tests/msimask`、同名の作成ツールは自作 MIT。審査済み LLVM 18.1.3 と自作宣言で両 CPU 用 PE を生成し、SHA256SUMS を同梱。埋め込む MSI、識別子と短いマスクの入力は自作。私有の第三者データは同梱しない。

`tools/author-msi --cost-phase` は既存の自作 MIT 生成器で人工の条件式、型 51、Upgrade 行を組み立てる。`tests/msicostphase/PACKAGES.sha256` に自作 MSI を固定。既存の自作サービス PE を使い、外部素材や依存の追加なし。

`tests/msifilepath` と `tools/msifilepath-probe` は自作 MIT。既存の LLVM 18.1.3、`tests/msicost` の自作定義と `tests/msipkg` の自作サンプルを使用。導入物の追加なし。

`msiactionform`、`msialertfield`、`msimaskfield` は自作 MIT。各 SHA256SUMS で両 CPU 用を固定。既存の自作定義と自作合成パッケージ、承認済み LLVM 18.1.3 のみ使用。参照用の入力はすべて人工値。

`tools/author-msi --quiet-script`、`tests/msiquiet`、`tests/install-quiet` は自作 MIT の試験。自己作成の条件式、無効な遅延操作、別の UI と管理用シーケンスで構成し、既存の自作サービス PE を使用。外部コードと素材の追加なし。

`tests/msiclientslots` は自作の公開 API 名一覧と既存の `tests/msislots` の自作比較 PE を使用。既存の LLVM 18.1.3、独自の import 定義、MIT。Windows のコードやエクスポート表の複製は含めない。

`tests/msirowplan` は既存のフリースタンディング PE の仕組みと自作定義で生成。既存の LLVM 18.1.3、MIT。インストーラーのデータは同梱しない。

製品登録の拡張、`tools/author-msi` の追加モード、`tests/msiclients`、`tests/msifresh`、`tests/msiselectclient`、対応する生成ツールと自動試験は本体と同じ自作 MIT。既存のレビュー済み LLVM 18.1.3 のビルド専用構成と自作の定義・試験 PE を使用。追加した API 番号の根拠は自作照会の数値。Windows の DLL や製品 MSI のデータを試験用配布物に含めない。

シェルリンクの出力コード、`tests/shelllink.*`、拡張した `tests/msirowplan` は自作 MIT。`.hex` は自作コードが架空のローカルパスと日本語文字列から生成したバイト列。公開仕様からのコードや実アイコンの取り込みはない。WScript.Shell は正規 Windows 上の比較環境だけで使用し、配布・リンクしない。

`tests/linkcheck` は自作 MIT の比較用 PE。`tools/linkcheck-probe` は既存の LLVM ツールと sed で自作の 355 バイトを数値列に変換して組み込む。Windows の Shell、COM と SHCreateMemStream は正規 Windows で比較時にインポートするだけで配布しない。対象ファイルの探索指示や実行を行わない。

`tools/author-msi --shortcuts`、`tests/msishortcut`、`tests/install-shortcuts` と対応するコードは自作 MIT。試験の ICO は自作 1 ピクセルの構造体。第三者の画像やアイコンはコミットにも配布物にも含めない。ユーザー指定媒体の Icon ストリームは当該セッションの私有データとしてのみ取り扱う。

2026-12-29。`tests/msishortcut` の両検査 PE は追加ブロックの検査を含め LLVM 18.1.3 で更新。`tests/shelltarget.hex` は自作の固定データから自作 C コードで生成した検査入力。Windows からの抽出物、シェルライブラリや新しい依存は含めない。従来と同じテスト専用、MIT。

2026-12-29。`tests/msiregwrite` は自作の MSI 表と読み取り専用の自作両 ISA 検査 PE。`tools/author-msi --registry-values` は既存の自作サービス PE を使用し、`tools/msiregwrite-probe` は LLVM 18.1.3 とリポジトリ内の DLL 名・API 名の宣言だけを使用。新しい依存、DLL、SDK 断片はなし。MIT の試験用成果物。

2026-12-29。`tests/msiexecform` は LLVM 18.1.3 で作る自作の宣言照会専用 PE、MIT。比較専用の PowerShell 7 と独自 C# 検査は Windows Server 2025 / Windows 11 ARM64 のシステム API を参照環境内でのみ呼ぶ。MSI 5.0、SetupAPI、署名検査はホスト・配布物に組み込まない。公開定数と構造体配置のみを参照し、SDK や第三者のソースは取り込まない。`tests/msidigest/programs.txt` は 1.106.6 の照合値だけを保持。対象モジュールと媒体の私有・非配布条件を維持する。

2026-12-29。`tests/rxspan` と `tests/pagedimage` の C、アセンブリ、定義ファイル、両 ISA の PE、MSI 生成データは自作、MIT。既存の監査済み LLVM 18.1.3 で `tools/rxspan-probe`、`tools/pagedimage-probe`、`tools/author-msi --paged-image` の順に再現する。CRT、SDK のヘッダーやライブラリ、外部の関数本体、製品のコードや素材は含まない。第三者の依存追加なし。

2026-12-29。`--paged-exe` と `tests/run-paged` は自作 MIT。新たな外部依存なし。試験では自作 PE の非公開の一時複製をワークスペース内に置いて異常系を生成する。

2026-12-29。`tests/appsettings` は独自の C、宣言、XML、リソース定義から既存の LLVM 18.1.3 と `llvm-rc /no-preprocess /X` で作成した MIT の試験用 PE。共通コントロールの公開識別子のみ使用。Microsoft の DLL、リソース、SDK は同梱しない。NLS 比較は既存のビルド専用ツールで自作ソースの一時複製だけを変更する。

2026-12-29。宣言検証、DPI 照会、DLL 版照会は自作 MIT。`tests/appsettings` の宣言と既存の比較手順を使用した。Windows の共通コントロール DLL・テーマ資産・ベンダーの PE は取り込んでいない。依存変更なし。

2026-12-29。遅延アクション、プロセス間通信、許可検証、MSI 生成と試験は自作 MIT。組み込みの SHA-256 と既存の自作 PE を使用する。第三者 MSI や実行可能ファイルをリポジトリ、ビルド成果物、配布物には追加しない。新規依存なし。

2026-12-29。`tests/gueststack` は独自の C とアセンブリ、宣言ファイルから既存の LLVM 18.1.3 で両 PE を生成した。スタック境界の処理と試験は MIT。CRT、SDK の断片、外部依存の追加なし。

2026-12-29。環境更新の処理と `tests/msienvpath` は自作 MIT。テスト MSI は既存の自作サービスと独自生成器を再使用し、試験用 PE は既存の LLVM 18.1.3 で作成した。外部依存の変更なし。

2026-12-29。起動時の命令数管理と `tests/slicework` は自作 MIT。既存の LLVM 18.1.3 で自作のアセンブリと C から CRT なしの PE を生成した。第三者部品・配布対象の変更なし。

2026-12-29。外部 MSI の格納領域管理と境界試験は自作 MIT。新たな依存や第三者の素材の取り込みなし。

2026-12-29。PE リソースの区間検査と破損試験は自作 MIT。既存の自作データだけを使用した。

2026-12-29。起動専用のメモリ分割と `tests/startuppages` は自作 MIT。既存の LLVM 18.1.3、自作の定義ファイル、CRT なしの PE のみ。外部依存の更新なし。

2026-12-29。MSI の遅延 DLL 実行と `tests/msischeduled` は自作 MIT。既存の LLVM 18.1.3 と自作定義ファイルで CRT なしの DLL を作成した。MSI は既存の自作生成器と自作 PE から生成する。Windows の DLL や配布元のインストーラーは含めない。新規の外部依存なし。

2026-12-29。ファイルフラグとページ診断、`tests/filehints` は自作 MIT。試験用 PE は既存の LLVM 18.1.3 で CRT なし。外部依存の変更なし。

2026-12-29。公開順序処理と `tests/msipublish` の試験は自作 MIT。自作生成器と既存のサービス用 PE を再利用。依存と配布対象に変更なし。

2026-12-29。`tests/splitpair` と `tests/openattrs` の自作ソース、生成 PE と実装は MIT。既存の審査済み LLVM 18.1.3 を同じ CRT なしの構成で使用。追加のライブラリ、純正 DLL、顧客向け配布物なし。

2026-12-29。`guest/option` と `guest/installer` の自作サービス、条件式処理、`tests/msipublish` の新しい合成 MSI も MIT。既存の監査済み LLVM 18.1.3 と自作生成器で作成し、追加リンクと新しい配布依存はない。

2026-12-29。`tests/sspicatalog` は自作の SSPI 情報照会 PE。公開 ABI に必要な関数名のみ自作 DEF に記述し、既存 LLVM 18.1.3 の同一ツールと設定で生成。CRT、認証コード、配布元の DLL を含まない。Windows 比較は参照環境の DLL に動的リンクし、パッケージ名、版、RPC ID、トークン長の上限、機能ビット、未知名の状態値のみを出力する。

2026-12-29。サービスの同時起動、仲介専用キュー、`tests/msistartpeers` は自作 MIT。自作 MSI の既存の作成系だけを使用。両 ISA とも追加依存、外部コード片、配布素材の追加なし。

2026-12-29。`src/sspi.h` と `tests/sspiproviders` は自作 MIT。Win64 ABI と参照環境で自作プログラムが出力した数値を利用。両 ISA で既存 LLVM のみを使用し、外部 DLL、認証プロバイダー、パスワード、認証トークンの取得・同梱なし。

2026-12-29。`tests/msirights`、`tests/msiprotect` と MSI 作成・検査の追加は自作 MIT。既存 LLVM、既存の自作インポート宣言と自作サービス PE のみ使用。試験用の権限指定も自作。外部素材と依存の追加なし。

2026-12-29。大型 PE の検証、受け渡し、`tests/install-coupled` と `tests/msicoupled` は自作 MIT。既存の自作 PE と作成ツールを使用。追加依存、第三者コード、公式配布ファイルの同梱なし。

2026-12-29。アクセス制御、階層指定、`tests/msiguards`、`tools/msiguards-probe`、`tests/install-permissions` は自作 MIT。従来と同じ LLVM 18.1.3、独自の型とインポート定義、CRT なし。追加依存、SDK、第三者バイナリの取り込みなし。

2026-12-29。ボリュームの項目数拡張、サービス登録の転送、`tests/msitree`、自作 MSI 作成用の mini FAT 追加と検査は自作 MIT。既存の自作ゲストと 1 ピクセルの自作アイコンを使い、新たな依存や外部素材なし。

2026-12-29。製品登録、Win32 レジストリの読み取り、日付変換の共用、`tests/msiarp`、`tests/applist`、`tests/msilisted` と作成ツールは自作 MIT。既存の LLVM 18.1.3、独自の宣言とアイコンのみ。追加依存はない。外部 MSI に含まれるアイコンやファイルは公開成果物や試験パッケージに含めない。

2026-12-29。MSI 権限の制御語。公開仕様に基づく自作 C と検査用 PE。既存の自作 `tests/sdstring` の DEF を再利用し、従来と同じ監査済み Clang、llvm-dlltool、LLD 18.1.3、CRT なしで生成。検査用 MSI の入力は自作素材だけ。新規依存、外部サービスとの接続、第三者媒体の同梱はない。

2026-12-29。MSI 失敗時の段階別表示は既存の自作の十進変換と診断経路を使用。新規ライブラリ、配布素材、外部バイナリはない。

2026-12-29。大容量 MSI の作成、CRC 集計、転送、専用フィルター、診断はすべて自作 C とシェル。Linux の既存のシステムコールとプロジェクト内の型だけを使用。既存の Clang / LLD 18.1.3 と CRT なしの自作 PE の組合せを維持。MS-CFB と Linux の公開資料は仕様参照だけ。大きな MSI は手元または CI で生成し、リポジトリには作成コードと生成物のハッシュだけを追加する。実製品の媒体、鍵、顧客データの追加や新規の外部依存はない。

2026-12-29。MSI の読み取り配送と要求回数の集計は自作の C と既存の共有領域、メッセージ、プロセス時計を再使用した。新しいライブラリ、バイナリ、生成断片、外部素材の追加なし。

2026-12-29。新しい展開データの受け渡し、MSZIP の非圧縮部分、ホストの `--profile` 試験はいずれも自作。Linux の匿名共有領域、既存のバイト操作と自作の固定符号生成を使用。圧縮ライブラリ、外部のデータ列、生成物や素材の追加なし。

2026-12-29。待機タグと再照会の判断、Mini FAT の範囲結合、メニュー用配列の移動と各試験は自作で既存のビルド手順を使用。外部部品や配布範囲の変更なし。

2026-12-29。MSI 文字列プールの範囲読み取りと試験入力は自作。新しい外部依存、ツール、第三者の生成物の取り込みはない。

2026-12-29。待機パケットの符号化と実パイプ試験は既存の Linux システムコールと自作コードのみを使用。配布範囲の変更なし。

2026-12-29。展開を担当するプロセス、通信、試験用の固定符号と圧縮データは自作。本体と同じ ELF から生成し、ホスト Linux の既存のシステムコールを利用。新しい圧縮ライブラリ、第三者のソース、外部の配布物なし。

### Universal CRT の互換実装と照合

2026-12-30。MIT の独自 C 実装、独自宣言、DEF を使用。[生成手順](../tools/ucrt-probe) は既存の版・原文を照合した Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1）を使う。SDK ヘッダー、CRT の起動オブジェクトや静的ライブラリは使用しない。各 DEF から生成したインポート用ライブラリをビルド時だけ使い、PE の参照先を両 ISA で比較した。

| 自作試験 | 対象 | 各 PE の静的インポート数 |
|---|---|---:|
| [DLL と契約名](../tests/ucrtdll) | KERNEL32 | 6 |
| [ヒープとスレッド](../tests/ucrtheap) | KERNEL32、UCRTBASE、heap・runtime API セット | 24 |
| [文字列と領域端](../tests/ucrttext) | KERNEL32、MSVCRT、string API セット | 36 |

各組 x64 と ARM64 の 2 本を試験用に配布する。本体は Linux 上で各関数を独自に仲介する。純正 DLL は分離した正規 Windows 上での比較に限り利用し、リポジトリ・サーバーイメージ・顧客向け成果物には含めない。追加の第三者依存なし。

[起動引数](../tests/ucrtargs) と [環境](../tests/ucrtenv) を同じ MIT の C/DEF と LLVM 18.1.3 で生成。前者の各 PE は KERNEL32、UCRTBASE の 12 名、後者は KERNEL32、UCRTBASE、environment API セットの 27 名。自作テスト引数と PE 4 本だけが追加の試験データ。ホスト側・顧客向けの新規依存なし。

[UCRT 標準入出力](../tests/ucrtio) も独自の MIT の C/DEF と同じ LLVM 18.1.3。両 PE のインポートは KERNEL32 の 4 名と stdio API セットの 26 名。可変長引数の読み出しは Clang の組み込み機能。外部 CRT、サポートライブラリ、SDK のコードをリンクしていない。試験用 PE とそのソースを配布し、本体には自作の処理だけを組み込む。

[ファイル操作](../tests/ucrtfile) も上記と同じ独自 MIT の C/DEF、LLVM 18.1.3。各ゲスト PE のインポートは KERNEL32 が 8 名、ucrtbase が 44 名、filesystem API セットが 4 名。ディスク仲介と CRT からの変換も独自実装。配布する [Server の観測値](../tests/ucrtdll/observed.txt) は自作 PE が問い合わせた関数の有無と転送先の分類。Windows のコード、アドレス、素材を含まない。

- [ucrtseek](../tests/ucrtseek) は独自 MIT の C/DEF、LLVM 18.1.3。各 PE のインポートは KERNEL32 3 名と ucrtbase 16 名。従来の生成処理を [tools/abi-probe](../tools/abi-probe) に移し、既存 PE のハッシュは維持する。
- [参照メモリ計測](../tests/reference-memory.ps1) は既存の比較用 PowerShell 7 と .NET に組み込まれた Add-Type を使う独自の MIT の PowerShell と C#。分離した参照機のプロセス内でのみコンパイルし、その Windows の Kernel32 を呼ぶ。追加の外部パッケージ、SDK ヘッダー、生成したアセンブリ、Windows の部品を配布しない。Linux 本体、コンテナ、顧客配布物、ゲスト PE への組み込みはない。

- [dlgname](../tests/dlgname) と [fileselect](../tests/fileselect) は独自 MIT の C、DEF、LLVM 18.1.3 で生成する x64 と ARM64 の試験 PE。各 ISA で前者のインポートは KERNEL32 3 名、COMDLG32 5 名。後者は KERNEL32 8 名、COMDLG32 5 名、USER32 13 名、ucrtbase 5 名。どちらも CRT 起動処理や SDK 部品を含めない。Linux では自作の関数と既存の IB16 フォントで描画する。配布する画面の照合情報は独自に生成した P6 の SHA-256 のみ。Windows 側の自動照合はファイル操作を行わない dlgname に限定。新しい第三者の依存はない。

2026-12-30 の終了処理とスレッド用 PE も同じ独自 MIT の C/DEF と監査済み LLVM 18.1.3。生成した x64 と ARM64 を試験用に配布。各 PE について `llvm-readobj --coff-imports` でライブラリ名と全関数名を DEF と照合した。表の数は各 ISA に共通。

| ソース | KERNEL32 | ucrtbase | msvcrt |
|---|---:|---:|---:|
| [終了処理](../tests/ucrtexit) | 6 | 12 | 0 |
| [スレッド](../tests/ucrtworker) | 16 | 6 | 0 |
| [二つの CRT](../tests/crtlegacy) | 14 | 15 | 10 |

MSVCRT、UCRT の DLL 本体や SDK のスタートアップコードを配布物に含めない。両参照機で同じ結果になった [関数の有無の記録](../tests/ucrtdll/observed.txt) にゲストのコードは含まれない。

[所有者付きダイアログ](../tests/ownerbox) は独自の MIT の C/DEF を同じ LLVM 18.1.3 で生成した試験用 x64、ARM64 PE。`tools/abi-probe ownerbox` で再現する。両 PE のインポートは KERNEL32 5 名と USER32 25 名で DEF と照合した。CRT、SDK 起動コード、Windows の画像、色設定、フォントを含めない。アプリの描画試験には既存の IB16 とその OFL 表示を使う。配布する画面検査用の記録は自作シーンのハッシュのみ。

[共有メモ](../tests/ownerfile) は同じ独自 MIT の C と DEF、既存の自作宣言 [editor/windows.h](../tests/editor/windows.h)、LLVM 18.1.3。再現は `tools/abi-probe ownerfile`。x64 と ARM64 の試験用 PE の各インポートは KERNEL32 11 名、USER32 19 名、COMDLG32 3 名で、両 ISA とも宣言の全件と一致した。CRT、SDK、他のライブラリ本体、追加の素材を取り込まない。コンソールの実測 TSV は自作の試験結果のみ。

[所有者のフォーカス](../tests/ownfocus) は同じ LLVM 18.1.3 で独自 MIT の C/DEF から生成した x64 と ARM64 の試験用 PE。`tools/abi-probe ownfocus` で再現する。両 ISA の取り込み名は KERNEL32 6 名と USER32 13 名。参照記録は数値とハンドルの一致関係だけを保存する。

整数変換とブラシの試験用 x64、ARM64 PE も同一の LLVM 18.1.3 で生成。`tools/abi-probe` に表の試験名を渡す。自作 MIT の C/DEF と共通の [記録用宣言](../tests/ucrtdll/api.h) のみで、両 ISA のインポート一覧を DEF と照合した。参照用 DLL 名と関数名が PE に入る。CRT のコード、SDK、Windows の色設定やテーマは含めない。計測 TSV と観測値は自作試験の数値記録。新たな依存はない。

|試験|KERNEL32|その他のインポート|
|---|---:|---|
|ucrtnum|3|ucrtbase 21|
|msnum|3|msvcrt 15|
|ucrtfmt|3|ucrtbase 20|
|msfmt|3|msvcrt 10|
|ucrtbad|6|ucrtbase 9|
|classcolor|4|USER32 10、GDI32 9|

[表示後の入力先](../tests/ownshown) は試験専用の自作 MIT の C/DEF、[共通宣言](../tests/ownerbox/dialog.h)、既存の LLVM 18.1.3。`tools/abi-probe ownshown` を使う。両 ISA の PE のインポートは KERNEL32 5 名、USER32 22 名で両 DEF と一致。以前の ownerbox の宣言を共有し、配布済みの試験 PE とハッシュを保持した。新しい画面の記録は既存の自作アプリと IB16 を使った実行時のハッシュのみ。

サイズ制限、継続位置、変換範囲の各試験は自作 MIT の C、DEF と [api.h](../tests/ucrtdll/api.h) を既存 LLVM 18.1.3 でビルドした試験専用 PE。`tools/abi-probe` に個別名を渡す。両 ISA で次のインポートを DEF と全数照合した。システム DLL は名前だけを参照し、ライブラリ本体、実装コード、追加の配布素材を含めない。

|試験|KERNEL32|ucrtbase|msvcrt|
|---|---:|---:|---:|
|ucrtcopy|3|13|0|
|mscopy|3|0|11|
|ucrtcase|6|10|0|
|mscase|6|0|8|
|ucrtclear|3|14|0|
|ucrtedge|3|9|0|
|msedge|3|0|9|

比較関数、ヒープ、終了時通知、数字の試験も自作 MIT の C/DEF のみを LLVM 18.1.3 でビルドした x64 と ARM64 の試験専用 PE。生成方法は `tools/abi-probe`。比較、整列、文字分類は独自実装で、外部のアルゴリズムのコードや文字データファイルの取り込みはない。両 ISA で宣言と一致したインポート数は次の通り。

|試験|KERNEL32|ucrtbase|msvcrt|
|---|---:|---:|---:|
|ucrtorder|3|5|0|
|msorder|3|0|5|
|ucrtcmp|3|8|0|
|ucrtsize|6|10|0|
|mssize|6|0|10|
|ucrtdtor|3|6|0|
|ucrtdigit|3|1|0|
|msdigit|3|0|1|

### 複数行編集（2026-12-30）

`src/edit*.h`、`tests/{multiline,editbreak,editmove,editpage,editheight}` の C、宣言用 DEF、照合記録と試験手順は自作 MIT。仕様の参照先は設計書の複数行 EDIT 節。既審査の Ubuntu LLVM 18.1.3 で両 ISA の PE を各一度生成した。10 個ともインポートを点検し KERNEL32 4 名、USER32 7 名と各 DEF が一致。CRT、SDK の起動コード、外部 DLL や素材の取り込みはない。参照用 PE は試験のみ。ランタイムの依存と配布条件は変わらない。

### 共有日記と追加の動作観測（2026-12-30）

自作 MIT の C とインポート名のみの DEF、既審査の Ubuntu LLVM 18.1.3 を使用。`tools/abi-probe journal editlf editpoint editmutate editwatch ucrtpivot mspivot` で生成する PE は各 ISA につき各 1 個。両 ISA で実際のインポートを照合。共有日記は KERNEL32 11、USER32 19、COMDLG32 3 名で Linux 側 RDP 配布物にも同梱する。編集の追加 4 試験は KERNEL32 4、USER32 7 名、比較の 2 試験は KERNEL32 3、対応する CRT 2 名で試験用のみ。過去の ownerfile の PE とハッシュは維持した。Windows 側には自作の起動補助と接続設定を配り、既存のクライアントを利用する。ホスト補助の Node.js とサーバー同梱の IB16 は既存の版、表示、許諾文、配布範囲を維持する。OS のネイティブ DLL や UI 資産は取り込まない。

整数変換に使う数字の範囲と空白文字の差は自作の wcstoul 入力・出力試験から得た。NT と EDIT、CRT の観測も自作 PE による数値出力のみ。外部の分類表や実装コード、追加ライブラリは使っていない。

### 折り返しと置換の観測、CRT 比較順（2026-12-30）

編集、タブ、複数行の通知と取り消し、CRT 配列の処理は自作 MIT。既存の公開仕様と自作 PE の比較対象の添字・値の記録だけを使った。`tools/abi-probe edittabs editformat editrange editcascade ucrtfold msfold` の追加 6 種は既審査の Ubuntu LLVM 18.1.3 で生成した試験専用 PE。両 ISA について DEF と実際の参照を照合し、編集 4 種は KERNEL32 4、USER32 7 名、比較 2 種は KERNEL32 3、対応する CRT 8 名を参照する。起動用 CRT、標準ヘッダー、外部 DLL のバイト列の取り込みはない。サーバー、接続用成果物とも依存は変わらない。

### MSI 照会と複数行の追加観測（2026-12-30）

`tools/abi-probe editquota editreflow msiidentity msiverlang msiverify`。自己作成の C、宣言、DEF、RC、既存の自作 2 表から生成する PE は MIT。翻訳に含める数字・文字列も自作。既に確認済みの Ubuntu LLVM 18.1.3 の llvm-rc を前処理なし・インクルード探索なしで使い、両 CPU で同じ res をリンクした。各 PE のインポートは DEF と照合し SDK、CRT 起動コード、第三者のリソースは入れない。MSI.dll の検査は参照機の中で公開関数名と番号の対応を照合し数値のみを記録する。既存の監査対象ツール、配布先と許諾表示に変更なし。

### 文字列比較の追加試験（2026-12-30）

`tools/abi-probe ucrtlex mslex` は自作の文字列、C とライブラリの宣言のみ。比較の結果は補助 Windows の自作 PE の出力。既存の LLVM 18.1.3 と /nodefaultlib のみで、両 CPU のインポート一覧を照合した。自作 MIT の対象。追加の依存・同梱物なし。

### 仮想ファイルの版情報（2026-12-30）

`tools/abi-probe vervolume` の Win64 PE、[自作データ](../tests/vervolume/image.h)、ゲストとホストの検査、ランタイム内のデータ読取り処理はいずれも MIT。自作の PE32 と PE32+ の資源だけをテスト中に組み立て、実行コードや第三者のバイナリは格納しない。既存 LLVM 18.1.3 で 2 列を一度ずつ作成し、両方の静的なインポート名 14 件と元の DEF を照合した。追加ライブラリなし。

### MSI の版・再検査（2026-12-30）

`tools/abi-probe msivolume msireuse msireplace` で作成する AMD64 と ARM64 の PE は自作 MIT の C、DEF と既存の自作テストデータを使う。Ubuntu LLVM 18.1.3 の既存のツールだけで各列を 1 回生成し、インポートを両列とも各 8、16、10 件の宣言と照合した。テスト中に資源のみのファイルと 2 表の複合ファイルを作成して削除する。第三者の製品・配布物や新たな依存は含まない。

### レコード、列の診断、編集の通知試験（2026-12-30）

`tools/abi-probe msiclear msirules editscope editmarks editoffset` は自作 MIT の C、定義ファイルと既存の試験用ヘッダーのみ。検査規則付きの表もテスト中に自作データから生成する。既存 Ubuntu LLVM 18.1.3 を使用し、両 CPU ともインポート 26、19、11、11、11 件が各宣言と一致。外部のランタイム、DLL、素材の追加なし。

### 製品登録とファイル情報の試験（2026-12-30）

`tools/abi-probe msilinks msilookup msifileparts` は自作 MIT の C、宣言、DEF だけを使用した。既存の Ubuntu LLVM 18.1.3 で ISA ごとに一度生成し、各 22、19、8 件のインポートを照合した。`msilinks` は自作の製品を導入した Linux の仮想ボリューム専用。Windows 比較側の `msilookup` は自作の ID だけを指定し、`msifileparts` は自分で書いたバイト列だけを照会する。新規依存や第三者の配布物はない。

### 追加の照会、行と比較長の試験（2026-12-30）

`src/msifilehash.h` はプロジェクト独自の MIT 実装。数式は [RFC 1321（1992 年 4 月）第 3 節](https://www.rfc-editor.org/rfc/rfc1321#section-3) に基づき、64 定数を `floor(2^32 × abs(sin(i+1)))`（i は 0〜63）で数値化した。付録のソース、ライブラリ、外部バイナリは取り込んでいない。ホスト用ランタイムに含む。`tools/abi-probe msicolumns msiposition msipages msichunks editwrap editmetrics ucrtcnt mscnt` は各 ISA に対し既採用の Ubuntu LLVM 18.1.3 で生成し、各 DEF とインポートを照合した。自作 C、元からある自作の表データと宣言、PE は MIT の試験資材。Windows の DLL は名前で参照し、コード、CRT 起動部、SDK ライブラリを同梱しない。ビルド用の新規依存と配布時の第三者表示の変更はない。

### 通常ファイルの範囲ロック（2026-12-30）

本体、`tests/byteranges.h`、`tests/file-ranges` と `tools/abi-probe bytelock sharedlock ntbyte lockowner lockpeer` のソース・宣言・DEF は自作 MIT。上記の PE は Ubuntu LLVM 18.1.3 で設定ごとに 1 回ずつ生成し、インポートを両 ISA と DEF で突き合わせた。Kernel32 と ntdll への呼出しは名前だけを記録した。Microsoft の実装や Windows の起動コードは含まない。ランタイムの追加部分はサーバー側、試験 PE はリポジトリで配布する。依存の追加・更新はない。

### 複数行の境界観測（2026-12-30）

`tools/abi-probe editsplits editdelim editinset` で自作の C と DEF を Ubuntu LLVM 18.1.3 に渡した。生成した 6 PE は各設定、各 ISA につき 1 回。KERNEL32 と USER32 の 11 個の名前付きインポートを両 ISA で照合した。既存の自作ヘッダーだけで宣言し、SDK、CRT、Windows のライブラリや画像は取り込んでいない。試験用のソースと PE は MIT。共有日記の画像照合表は自作の描画結果の SHA-256。依存、配布条件、サーバーと接続用アーカイブの同梱範囲に変更なし。

### 待機する範囲ロック（2026-12-30）

`src/rangelock.h`、仲介処理、試験と宣言は自作 MIT。`tools/abi-probe rangeevents rangeasync rangethread rangezero rangeport rangent rangewriter rangereader` が Ubuntu LLVM 18.1.3 で各 PE を生成する。試験修正後の同一ソース・同一設定から各 ISA で 1 回ずつ生成し、各組で 11〜16 個の名前付きインポートを DEF と照合した。参照 DLL 名は KERNEL32、ntdll。Windows 由来の DLL やヘッダー、CRT、外部の非同期 I/O 実装は含まない。試験 PE は検証用で、サーバーと接続用配布物の依存に追加なし。

### 折り返し位置と文字送り（2026-12-30）

`tools/abi-probe editcontrol editpunct editchars editwords` の C、宣言、文字列、DEF は自作 MIT。Ubuntu LLVM 18.1.3 で各 ISA につき 1 回ずつ生成。全 8 PE で同じ 11 個の KERNEL32 と USER32 のインポートを照合した。出力はゲスト API による位置、長さ等の数値だけで字形や SDK の断片を含まない。ランタイムの配布物と依存一覧には変更なし。

### MSI の登録範囲の列挙（2026-12-30）

`src/msienum.h`、公開名と番号の対応、`tools/abi-probe msienumex msipublished` の C、宣言と DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で試験 PE を各 ISA につき各 1 回生成した。名前付きインポートはそれぞれ 7 個と 11 個で自己作成の宣言と両 ISA で一致。MSI と KERNEL32 の DLL は取り込まない。公開名と番号は補助機の自作 PE が記録した数値で照合する。新たな第三者部品、推移依存、配布物への試験 PE の追加なし。

- 2026-12-30。`tests/rangepoint` と `tests/rangeflags` の C、宣言、DEF と通知処理は自作 MIT。既存の Ubuntu LLVM 18.1.3 で各 ISA に 1 回ずつ生成。`llvm-readobj --coff-imports` で宣言どおり KERNEL32 の 11 関数と 17 関数だけを確認。CRT、他社の DLL やライブラリを含まない。PE は比較試験と Linux 側の試験専用で顧客向け配布に含めない。

### 複数行の文字位置と描画（2026-12-30）

`src/editpitch.h`、履歴、描画命令と単体試験は自作 MIT。文字の送りは API の戻り値から計算した。Windows のフォント、グリフや実行コードの取得はない。既存の `IB16.ibf` とその表示・許諾条件は変更していない。`tools/abi-probe editdigit editbracket editundoformat edithitthreshold` の C、宣言、DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で ISA ごとに 1 回生成し、各 PE のインポートが宣言した KERNEL32 と USER32 の計 11 関数に一致することを確認。CRT、SDK コード、新たな依存や顧客向けの同梱物はない。

### 列挙で省略できる引数（2026-12-30）

`tests/msiexargs`、`tests/msiindexes` の C、宣言、DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で ISA ごとに 1 回生成。各 PE に宣言どおり MSI の 4 関数と KERNEL32 の 3 関数だけをインポートした。顧客配布には含めず、参照環境の実装やデータを取り込まない。

### 比較する長さとバイト位置（2026-12-30）

`tools/abi-probe ucrtbytes msbytes ucrtlimits mslimits ucrtends msends` の C、宣言、DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で各 ISA に 1 回ずつ生成した。`llvm-readobj --coff-imports` で KERNEL32 の 3 関数と ucrtbase または msvcrt の `strncmp` だけを確認。参照機でのみ正規の OS 付属 DLL を利用する。Linux では独自実装に接続する。各 PE は試験専用。ランタイムや入力合計 PE に CRT を追加していない。

### 完了ポートの関連付けと一括回収（2026-12-30）

通知の変更、単体試験、`tests/rangeattach`、`tests/rangedrain` の C、DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で各 ISA に 1 回生成し、各 PE のインポートが KERNEL32 の 16 関数の宣言と一致することを確認。自作試験に限り、CRT や純正 DLL の同梱、配布依存の追加はない。

### 製品ハンドルと読み取り試験（2026-12-30）

製品照会の実装と `tools/abi-probe msiabsent msiopenid` の C、共有宣言、DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で各 ISA ごとに 1 回生成。両 ISA で KERNEL32、OLE32、MSI の関数名が宣言と一致した（各 11、20 件）。CRT や DLL 本体は含めない。既存の自作 MSI を使い、第三者依存、生成コードの取り込み、顧客配布の範囲に変更なし。

### 複数行の境界試験（2026-12-30）

折り返し、クリック、単体試験と比較スクリプトは自作 MIT。各 expected.txt と `tests/editpaste/fourth-repeated.txt` は、既存の自作 PE が返した公開 API の数値を比較用に記録した。フォントの画像や Windows の DLL、参照機のクリップボードの元の内容は取り込まない。配布範囲と依存に変更なし。

### 通常ファイルの初回待機（2026-12-30）

状態の変更、単体試験、`tools/abi-probe rangeinitial` の C と DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 で各 ISA につき 1 回生成。各 PE の 13 インポートは宣言した KERNEL32 の関数名と一致。新規の実行時依存、第三者配布物、CRT はない。

### 登録済みキャッシュと製品コード（2026-12-30）

`src/msicached.h`、既存の自作複合文書読取の拡張、`tools/abi-probe msicachedopen msicodelen` のソース、宣言、DEF、試験は自作 MIT。既存 Ubuntu LLVM 18.1.3 で各アーキテクチャにつき 1 回ずつ生成。各 PE は KERNEL32、MSI、OLE32 の 14 件または 8 件のインポートが宣言と一致。既存の自作サービスと自作 MSI だけを使用。第三者ライブラリ、ツール起動コード、Windows 由来のバイナリ、顧客向け配布物への追加なし。

### ファイルの即時完了と NT の転送結果（2026-12-30）

状態遷移の変更、単体試験、`tools/abi-probe ntconflict rangefast` の C と DEF は自作 MIT。既存 Ubuntu LLVM 18.1.3 で各 ISA につき 1 回生成。前者の KERNEL32 と ntdll の計 17 件、後者の KERNEL32 の 14 件がインポート宣言と一致。CRT、第三者の DLL、追加の配布物はない。

### 定義された不正命令の試験（2026-12-30）

命令デコーダー、単体試験、`tests/udfault` の C、インラインアセンブリ、DEF は自作 MIT。既存の Ubuntu LLVM 18.1.3 と `tools/abi-probe udfault` で ISA ごとに 1 回生成。両 PE は KERNEL32 の宣言 8 件だけをインポートし、CRT、SDK ライブラリ、第三者の例外処理コードを含まない。試験用で顧客配布には追加しない。

### Unicode 正規化データ 17.0.0（2026-12-30）

導入前に Unicode, Inc. の [利用条件](https://www.unicode.org/copyright.html)、[Unicode License v3 原文](https://www.unicode.org/license.txt)、[UCD 17.0.0 の版表示](https://www.unicode.org/Public/17.0.0/ucd/ReadMe.txt) と各ファイルの表示を確認した。`/Public/` 配下の当該データに別個の制限は見当たらない。複製・改変・配布の許諾と、複製または付属文書に著作権表示と許諾文を残す条件を確認した。権利者名を販促に使わない。自作コードのライセンスを変える条項はない。数値表は元の Unicode-3.0 で保持し、自作部分を MIT で公開する。

| 入力 | SHA-256 | 利用・配布先 |
|---|---|---|
| [ReadMe.txt](https://www.unicode.org/Public/17.0.0/ucd/ReadMe.txt) | `9fe1a90bd32659d7953616283dc2bffaa165518aae9ace026040c42c559ba606` | 版、著作権、商標表示の確認と抜粋 |
| [UnicodeData.txt](https://www.unicode.org/Public/17.0.0/ucd/UnicodeData.txt) | `2e1efc1dcb59c575eedf5ccae60f95229f706ee6d031835247d843c11d96470c` | 結合クラス、分解規則、合成ペア |
| [DerivedNormalizationProps.txt](https://www.unicode.org/Public/17.0.0/ucd/DerivedNormalizationProps.txt) | `71fd6a206a2c0cdd41feb6b7f656aa31091db45e9cedc926985d718397f9e488` | 合成除外集合を表の生成時だけ使用 |
| [NormalizationTest.txt](https://www.unicode.org/Public/17.0.0/ucd/NormalizationTest.txt) | `5019ffd530751a741900c849c0e010332f142a3612234639bd200b82138a87db` | ローカルの適合試験入力のみ。同梱なし |
| [license.txt](https://www.unicode.org/license.txt) | `e7a93b009565cfce55919a381437ac4db883e9da2126fa28b91d12732bc53d96` | [当時の許諾文と表示](../licenses/Unicode-3.0.txt)を両 CPU のサーバー配布物に収録 |

[生成表](../src/unicode17.h) はコードを含まない数値データを自作の配列定義で包み、x64 と ARM64 の静的 ELF に組み込む。ソース、`tools/host` の出力、両 OCI と接続用 Linux サーバーのアーカイブに [THIRD_PARTY_NOTICES](../THIRD_PARTY_NOTICES) を含める。Windows クライアント用 RDP 設定・スクリプト、Windows 試験 PE に表は入らない。静的・動的な外部ライブラリ、オプション機能、推移依存は追加しない。[変換器](../tools/unicode-tables.cjs)、[正規化](../src/uninorm.h)、[API](../src/normaliz.h)、適合試験と 9 種の自作 PE は MIT。既存の監査済み LLVM 18.1.3 でビルドし、SDK、CRT、ICU のコードは使わない。

再生成時だけ既存の審査済み Node.js 24.21.0 を使う。標準のファイル操作とパス処理だけを使い、ホスト組込みの正規化関数は呼ばない。上の 5 ファイルを同じディレクトリに置き `tools/unicode-source /path/to/ucd17` で再生成する。上流 URL の内容変更時は各原文と由来の再審査が必要。通常ビルド・CI で上流へのアクセスは不要。`tools/audit sources` は審査済みファイル一覧・ダイジェストに加え、WHATWG と Unicode の表示原本 2 件のハッシュ、連結結果と配布用表示のバイト一致を確認する。

### クリップボードの形式・通知（2026-12-30）

`src/clipboard.h` と関連する処理、`tests/clip*` の今回の追加分は独自実装の MIT。既存の審査済み CP932 表と日本語の変換処理を用いる。新規の第三者部品なし。ゲスト PE は LLVM 18.1.3 と手書き宣言・DEF による既存の生成方法を使った。SDK・CRT は組み込まず、インポート表を DEF と照合した。試験用 PE と名前・データはリポジトリ用で、通常の OCI や接続クライアントに追加しない。配布物の既存の許諾文・表示を維持する。

### サービス名の変換（2026-12-30）

`src/scnames.h`、`src/scstrings.h`、`tests/scansi` は本体と同じ MIT の自作コード。CP932 は審査済みの既存の対応表を使用。`tools/abi-probe scansi` は LLVM 18.1.3 で自作宣言・DEF から生成し、Kernel32・Advapi32 のインポート計 21 関数と照合した。SDK、ランタイムライブラリ、サービス製品のバイナリの取り込みはない。リポジトリで配布する試験用 PE であり、Windows 参照機での自動実行や通常用 OCI・接続クライアントへの同梱は行わない。

### 正規化・通知の追加試験（2026-12-30）

`normastral`、`normreorder`、`clipnotice` の自作 C・DEF と PE は MIT。`tools/abi-probe` で審査済み LLVM 18.1.3 を使用。各 7、7、21 関数のインポートを宣言と照合した。SDK・CRT・外部素材なし。通常の OCI と接続端末向け配布物には含めない。参照機と Linux の測定 TSV は本プロジェクトの自作試験の出力である。

### 同期転送の追加試験（2026-12-30）

`ntcoldclose`、`ntzerofast`、`ntgrow`、`ntmode`、`ntduppos` の C、API 宣言、DEF と生成 PE は自作の MIT。審査済み LLVM 18.1.3 のビルド専用構成を継続使用した。インポートは順に 13、14、14、15、16 関数で、両 ISA とも手書きの一覧と一致。Windows のヘッダー、DLL や CRT の取り込みなし。リポジトリ内の自作試験に限定し、通常用 OCI と接続クライアントに追加しない。

### サービス列挙と追加の観測（2026-12-30）

`src/scenum.h`、`src/scnames.h` の追加処理と `tests/scenum`、`clipcount`、`normreplace`、`normblock` は自作 MIT。既存の審査済み CP932 表と LLVM 18.1.3 を利用した。新規外部依存なし。両 PE の 13、22、7、7 関数を自作の DEF と照合した。SDK、CRT、サービス製品や素材の取り込みなし。試験 PE はリポジトリにのみ含める。列挙の試験 PE は Windows 参照機で実行しない。

### ANSI サービスの起動（2026-12-30）

自作 MIT の `tests/scmaina`、`tests/scctrljp`、`tests/scgroupa` と実装の変更。手書きの宣言・DEF と審査済みの LLVM 18.1.3 で各 ISA の PE を 1 回生成し、インポート 13、13、15 関数を照合した。別名での実行時もバイト一致を確認する。外部依存の追加、SDK・CRT の取り込みはなく、各 PE はリポジトリ内の互換環境向け試験専用。

### サービスの起動引数（2026-12-30）

`src/scargs.h` と `tests/scargctl`、`tests/scargw`、`tests/scarga` は本体と同じ MIT の自作コード。既存の審査済み CP932 対応表・LLVM 18.1.3 と手書き DEF を使用した。各 ISA の PE で 13、10、10 関数のインポートを照合した。SDK・CRT・Windows 部品や外部ライブラリの追加なし。自作 PE はリポジトリ用。通常 OCI・接続クライアントに追加せず、参照機のサービスも起動しない。

### 正規化の短い出力と通知の追加観測（2026-12-30）

`tests/normstack`、`tests/normshift`、`tests/cliplate` は自作 MIT の比較用 PE。既存の自作宣言、DEF、審査済みの LLVM 18.1.3 を使い、両形式でインポートが各 7、7、22 関数に限られることを確認した。SDK、CRT、ライブラリ、生成表の新規取り込みなし。Windows で測定する値は自作試験の数値出力だけ。PE と観測結果はリポジトリ用。

### サービスの一時停止と再開（2026-12-30）

`tests/scpausectl`、`tests/scpause`、`tests/scpauses` と仲介側の変更は自作 MIT。既存の審査済み LLVM 18.1.3 で各形式を 1 回生成してインポート各 17、12、12 関数を手書き DEF と照合した。CRT、Windows SDK、外部依存や素材の追加なし。PE は互換環境内のセッション試験専用。通常の配布用 OCI と接続クライアントには含めない。

### 設定通知と独自制御（2026-12-30）

改訂した自作 MIT の `tests/scpausectl`、`tests/scpause`、`tests/scpauses` は、それぞれ仮想レジストリ操作を含めてインポート 21、13、13 関数。手書き DEF と照合した。各形式の改訂版 PE を既存の LLVM 18.1.3 で一度ずつ生成し、すべての組み合わせで同じファイルを使用した。リポジトリの試験用で、依存追加なし。

### イベントログ（2026-12-30）

`src/eventstore.h`、`src/eventapi.h`、`tests/eventlog.c`、`tests/logwrite`、`tests/logread`、`tests/loglocal`、`tests/logsid` は自作 MIT。構造体は公開仕様から記述した。既存の手書き DEF と同じ方式で必要な関数名だけを宣言した。LLVM 18.1.3 で自作 PE を形式ごとに一度ずつ生成し、インポートは順に 14、17、11、9 関数を照合した。SDK、システム DLL、実際のイベントログ、外部ライブラリの取り込みなし。試験 PE はリポジトリ用。

`tests/normtight`、`tests/normspare`、`tests/normchain` も同じ審査済みツールチェーンで生成した自作 MIT の比較試験。各形式で 7 関数のインポートを照合した。配布範囲はリポジトリ内。

`src/screason.h`、`tests/screason`、関連する制御と試験は自作 MIT。上記の既存の Ubuntu LLVM 18.1.3 のみで x64 と ARM64 の試験用 PE を生成。自作 DEF で 2 DLL の 17 シンボルを検査した。SDK、CRT、イベントのメッセージ DLL や第三者サービスは含めない。追加依存なし。

`PulseEvent`、`NotifyChangeEventLog` の実装、`tests/pulse`、`tests/logsource`、`tests/lognotify` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で生成した両形式の試験 PE は、それぞれ自作 DEF の 11、9、18 シンボルだけをインポートする。Windows のサンプルコード、SDK やログは配布物に含まない。追加依存なし。

`normspill` と `normlate` は自作 MIT の比較用 PE。既存の審査済み Ubuntu LLVM 18.1.3 で x64 と ARM64 を各 1 回生成し、自作の KERNEL32 と Normaliz の DEF から計 7 インポートを照合。比較した数値は自作プログラムの出力。Unicode 表や依存の更新はない。

`ChangeServiceConfigA/W` の追加、`tests/scchange` と `tests/service-settings` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で x64、ARM64 の各 1 本を生成し、両方のインポートは自作 KERNEL32 と ADVAPI32 の DEF の 19 項目と一致した。ホスト上のサービスや追加のライブラリは使用しない。

`EnumDependentServicesA/W` と `tests/scdepend` は自作 MIT。既存の自作 MSI と仮想サービスのみ使用。`tests/txsqueeze`、`tests/txblankwrap`、`tests/txtailwrap` も自作 MIT で、参照環境からのフォントや画面の取り込みなし。既存の Ubuntu LLVM 18.1.3 により両アーキテクチャの試験用 PE を生成。自作 DEF のインポートは列挙 11、描画各 12 項目。依存物と配布形態は変わらない。

`tests/worklog` のコード、配色、記号、文例、フレーム検査値は本プロジェクトの自作 MIT。Ubuntu LLVM 18.1.3 で CRT なしの両 PE を生成し、4 個の自作 DEF と全 56 インポートを両方で照合した。自作 PE は試験と Linux 用 RDP 配布物に含む。フォントは既存の IB16 を同じ表示・許諾条件で使用。Windows 用の変更は起動補助の選択肢と説明。新しい外部コード、素材、ライブラリなし。

ファイル終端を観測する `tests/ioeofstate` と文字幅を観測する `tests/txleadwrap`、`tests/txpadwrap`、`tests/txmaxwrap` は自作 MIT の試験 PE。既存の Ubuntu LLVM 18.1.3、CRT なし、自作 DEF のみ。両 ISA の実インポートは順に 17、12、12、12 個。Windows からは自作試験の数値出力だけを記録。依存の追加なし。

サービス購読の仲介、ゲスト側 APC 接続、検査用 `tests/scnotice` は独自の MIT 実装。既存の Ubuntu LLVM 18.1.3 で作成した両 PE の全 20 インポートを自作 DEF と照合した。実行するサービスは既存の自作 `scpause` と `scpauses`。`tests/ioeofstate` は同じツールチェーンで完了関数の整列条件を指定し直した。既存の LLVM ツール `llvm-nm` でビルド時に確認する。新たな配布部品や外部依存はない。

管理ハンドルの通知処理、`tests/scdirectory` と `tests/scsetupnotice`、共通の通知構造体は自作 MIT。既存の Ubuntu LLVM 18.1.3 で CRT なしの PE を生成し、両 CPU でそれぞれ 15 と 13 インポートを自作 DEF に照合した。試験媒体、制御用 PE、サービスはプロジェクト内の閉じた試験専用。新たな第三者のソース、配布物、実行時依存はない。

待機可能タイマーの完了関数、`tests/timerdispatch`、`tests/timerhost`、`tests/timerquota` は自作 MIT。Ubuntu LLVM 18.1.3 で CRT なしの両 PE を生成し、各 16、17、12 インポートを自作 DEF と照合した。`timerhost` は既存の自作試験サービスを利用する。Windows 比較で使う `timerdispatch` は無名の同期オブジェクトと自プロセスのスレッドのみを使用。追加の第三者コード、実行用ライブラリ、素材はない。

既定のスレッドプールと `tests/poolwork`、`tests/poolqueue` は公開された Win32 の呼出し仕様を参照した自作 MIT。既存の Ubuntu LLVM 18.1.3 で CRT なしの PE を生成、x64、ARM64 でそれぞれ 27、17 インポートを自作 DEF と照合した。`poolwork` の自プロセス内の検査だけを Windows 比較に使う。外部のスレッドライブラリや実装コードは追加していない。

スレッドプールの時計待機と `tests/pooltimer`、`tests/pooltiming` は自作 MIT。既存の Ubuntu LLVM 18.1.3、CRT なし。両 ISA でそれぞれ 17 インポートを自作 DEF に照合した。Windows 比較には無名イベントと自プロセスのタイマーだけを扱う `pooltimer` を使う。第三者ソース、タイマーライブラリ、生成物への外部コードの追加はない。

スレッドプール待機と `tests/poolwait`、`tests/poolpeer`、`tests/poolcancel` は自作 MIT。Ubuntu LLVM 18.1.3 で CRT なしの PE を生成し、両 ISA でそれぞれ 17、21、16 インポートを自作 DEF と照合した。Windows 参照側は自プロセス内の無名オブジェクトだけを扱う。サービスと組み合わせる `poolpeer` は本ランタイム用。追加の依存や第三者素材はない。

作業記録の計測と保存内容の検査は既存の自作 MIT の Linux 側試験コードを拡張した。自作の `tests/worklog` の PE と既存の表示用フォントをそのまま使用。試験専用の Linux プログラムは顧客向け成果物に含めない。新規依存なし。

従来の待機登録と `tests/regwait`、`tests/regwaitlife` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で CRT なしの PE を生成。x64 と ARM64 の 13、17 インポートを自作 DEF に照合した。Windows 比較は自プロセス内で作る無名イベントだけを対象とし、枠数を仮定する `regwaitlife` は Linux 側の回帰試験に限る。第三者部品の追加なし。

機能の選択と `tests/msilevel`、`tests/msirank` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で CRT なしの PE を作り、両 CPU で各 21、17 インポートを自作 DEF に照合。`tools/author-msi` が組み立てる自作の表、文字列、媒体のみを使う。`msilevel` は従来の小型パッケージを埋め込み Windows 参照側で導入を要求せずに照会、`msirank` の共有部品入り媒体は Linux 用。既存の自作サービスと呼び出し側で選択付きの導入を検査する。新規の第三者依存なし。

選択用の即時実行 DLL、`tests/msicacheguard` と改訂した `tests/msirank`、MSI の表と試験用データは本体と同じ自作 MIT。既存の Ubuntu LLVM 18.1.3 の clang、llvm-dlltool、lld-link で CRT なしの x64、ARM64 を作成。各 7、14、17 件のインポートを自作 DEF と照合した。`tools/author-msi --selection-dll` が組み込むのは自作 DLL と既存の自作サービス PE、メモの文字列だけ。追加の第三者部品はない。試験用の配布範囲はリポジトリと試験環境。

機能情報の照会と `tests/msifeaturetext`、`tests/msiattrinfo`、`tests/msilabels` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で CRT なしの PE を生成し、両 CPU で各 16、13、12 インポートが自作 DEF と合うことを確認した。前 2 件は既存の自作媒体と新しい機能名入りの自作媒体をそれぞれ埋め込み、Windows 比較では照会だけを行う。登録と再読込は Linux 用。第三者の実行ファイルや新しい依存はない。

タイマーキューと `tests/timerqueue`、`tests/timerqueuelife`、`tests/timercadence` は自作 MIT。既存の Ubuntu LLVM 18.1.3 で CRT なしの x64 と ARM64 を作成。各 15、18、12 件のインポートを自作 DEF と照合した。主に自作の無名イベントとセマフォを利用する。実装固有の枠数と拒否条件を含む `timerqueuelife` は Linux 限定。新規依存なし。

機能情報比較用の自作 PE 2 種を既存の LLVM 18.1.3 で更新し、`GetLastError` を追加した。x64、ARM64 とも `msifeaturetext` は 17、`msiattrinfo` は 14 インポートを自作 DEF と照合。起動処理と比較スクリプトも本体 MIT で、追加依存はない。

`src/icon.h` と `tests/iconmono`、`tests/iconcolor`、`tests/iconlife` は独自実装 MIT。図柄は自作の数値配列で、OS 由来の素材は含まない。Ubuntu LLVM 18.1.3 で生成した CRT なしの両形式とも、順に 19、17、11 個のインポートを自作 DEF と照合した。ランタイム側に新しい依存はない。

比較用の自作 MIT 媒体 `tests/msiattrbase` は 6,144 バイトで、外部バイナリやサービスを含まない。`tools/msiattrbase-probe`、`tools/msiattrinfo-probe`、`tools/msifeaturetext-probe` は既存の LLVM 18.1.3 で CRT なしの両 CPU 用 PE を作る。各 13、13、16 インポートを自作 DEF と照合した。比較用の削除処理は参照側の既存 PowerShell に移した。新規依存なし。

プロセス別の ELF セクション、起動スタック上のページサイズの読み取り、画素領域の管理と試験は本体の MIT 実装。既存の Ubuntu Clang / LLD 18.1.3 でゼロ初期化領域の配置を指定した。追加のリンカースクリプト、ライブラリ、Linux ヘッダー、配布素材はない。

`tests/msipkg/author.c` の行の並べ替え、`tests/msiattrbase`、`tests/msiattrinfo`、`tests/msilabels` の改訂は自作 MIT。媒体内のサービスも既存の自作 PE。Ubuntu LLVM 18.1.3 で生成し、両 ISA の実インポートは順に 20、20、12 件を宣言と突合した。追加の依存、Windows 部品の取り込み、配布範囲の変更はない。

`tests/iconplanes` と `tests/iconcoverage` の元画像、マスク、C ソースと DEF は自作 MIT。Ubuntu LLVM 18.1.3 で x64、ARM64 の CRT なし PE を生成し、実インポート 17、16 件を各宣言と照合。`tools/nls-bss` は既存のビルド用 Bash、awk、LLVM で動く独自の計測処理。追加の依存と再配布素材はない。

`Shell_NotifyIconA/W`、`Shell_NotifyIconGetRect`、通知領域の描画、`tests/iconarea` の 2 図柄、2 窓のコードと RDP 試験は独自 MIT 実装。既存の Ubuntu LLVM 18.1.3 で両 ISA に CRT なしの PE を生成し、各 33 インポートを自作 DEF と照合。配布用 Linux キットにこの 2 本を加える。Windows 起動補助の変更は選択可能なアプリ名 1 件の追加。文字描画は既存の IB16 を使い、OFL 原文を引き続き添付する。新しい素材やライブラリの取り込みはない。

アイコンの転送と MSI 属性の変更、`tests/icontransfer`、`tests/msipooltext`、`tests/msilabels` の改訂は自作 MIT。追加の MSI は既存の独自生成器で作ったデータだけを含む。既存の Ubuntu LLVM 18.1.3 で生成した x64、ARM64 の CRT なし PE は各組の実インポートを DEF と突き合わせた。順に 19、20、12 件。いずれもリポジトリでの試験用。配布するランタイムや接続用キットに第三者コード、素材、サービスは追加しない。

通知領域のフォーカス、RDP とブラウザーでの操作、`tests/iconarea` の改訂、画面照合は自作 MIT。既存の Ubuntu LLVM 18.1.3 で作った x64 と ARM64 の試験 PE は CRT を使わず、各 33 インポートを DEF と照合。Linux 用キットに含める通知領域 PE を更新。新たな依存や素材はない。

MSI 読み出し時の長さ、DDB の形式判定、`tests/msilabels` と `tests/icontransfer` の試験変更は独自 MIT。比較には自作 PE の呼び出し結果の数値のみを使用した。既存の Ubuntu LLVM 18.1.3 を使い、各 ISA の再生成後に 12、19 件のインポートを照合。テスト専用で配布依存の変更はない。

仮想装置のイベント処理、`tests/irp.c`、`tests/buffered/client.c` は自作 MIT。既存 Ubuntu LLVM 18.1.3 で変更した呼び出し側だけを最終ソースから生成し、両 ISA の 23 インポートを照合。共用 DEF の `GetStdHandle` はこの PE では未使用。自作 SYS 2 本は既存の SHA-256 と一致し、差し替えなし。全て開発試験用で、ホストへのドライバー導入、第三者ライブラリの追加はない。

`CopyIcon` の変換と `tests/scaled.c` の追加例は自作 MIT。`icontransfer` は同じ自作 PE の数値記録のみ更新。追加の配布物や依存はない。

システム DLL の索引と `tests/systems.c` の全公開先照合は自作 MIT。既存のサービス宣言から実行時に索引を作り、他社の DLL、関数本体、索引生成ツールを加えない。ホストの両構成とも依存と配布範囲は従来どおり。

`tests/validate-product` の失敗時の記録は自作の MIT の試験コード。対象は自作の固定 MSI とそのテスト用 PE に限定し、配布物、実行時依存、ツールチェーンの変更はない。

通知の表示、寿命管理、`tests/iconarea` の変更、画面試験は自作 MIT。種別の印は自作の図形と既存の IB16 で描く。自作 PE 2 本を従来の Ubuntu LLVM 18.1.3、CRT なしで各 1 回更新し、既存の 33 インポートを両方で照合した。新しいフォント、Windows の画像、音源、バイナリ依存はない。RDP の Linux サーバー用アーカイブに両 PE を含む。

MSI の関数分割、`tools/msi-stack.awk`、メモリ制限別の比較試験は自作 MIT。Ubuntu LLVM 18.1.3 のビルド用の既存機能と既存のホスト awk を使用。`.su` は一時ディレクトリで検査後に破棄し、配布しない。スタックの報告を付けた x64 実行ファイルと付けない同一ソース版を比較し、バイト一致を確認した。生成コードへのツールのリンクはない。

2026-12-30。[lanewidth](../tests/lanewidth) の演算、検査、入力データ、インタープリターは自作 MIT。試験専用の両 PE は既存の [自作入出力](../tests/lanes/client.c) と [DEF](../tests/kernel32.def)、自作アセンブリから、確認済み Ubuntu LLVM 18.1.3 の [生成手順](../tools/lanes-probe) で各 1 回作成。両方のインポートは KERNEL32 の GetStdHandle、ReadFile、WriteFile、ExitProcess。CRT、組み込み関数ライブラリ、第三者由来の命令実装やベクトルは含まない。試験用 awk はホスト限定。ランタイムの依存追加なし。

2026-12-30。要素の転送と [lanemove](../tests/lanemove) は自作 MIT。前節と同じ確認済み自作 C、DEF、Ubuntu LLVM 18.1.3 を使い `tools/lanes-probe lanemove` の手順で各 1 回生成した。両 PE のインポートは KERNEL32 の既存の 4 関数に限定。試験以外には PE や検査用スクリプトを配布せず、命令の説明、擬似コード、外部データを取り込まない。

2026-12-30。`tests/negative` の SIMD 拒否例は自作 MIT。既存の試験用 PE の複製にその場で書く短い命令列であり、新規の配布バイナリや依存はない。

2026-12-30。MSI の起動引数の処理、検査、[自作サービス](../tests/msiargs) は MIT。`tools/services-probe --control-arguments` は既存の [自作 C と DEF](../tests/services) と追加の引数照合を、既確認の Ubuntu LLVM 18.1.3 で CRT なしの x64 と ARM64 の PE に各 1 回変換した。両方とも参照する DLL 名と関数が既存の自作サービスと一致した。`tools/author-msi --start-arguments` は既存の自作ホスト用生成器でこの PE を格納し、生成物ごとに SHA-256 を固定した。試験専用で、ランタイムの第三者依存、配布するフォント、Windows 由来のバイナリに追加はない。

2026-12-30。サービス設定の展開、[設定照会](../tests/msilocalized)、[依存サービス照会](../tests/scjpdepend)、MSI のプロパティと入力は自作 MIT。既確認の Ubuntu LLVM 18.1.3 で `tools/svcconfig-probe --localized` と `tools/abi-probe scjpdepend` の手順により 2 種の照会 PE を各 CPU 向けに 1 回ずつ生成した。CRT なし、両形式で KERNEL32 と ADVAPI32 の 17 件と 11 件のインポートをそれぞれ確認した。`tools/author-msi --service-labels` が格納するサービス本体は [既存の試験 PE](../tests/msiargs/SHA256SUMS) を共用する。自作の組み立て用ホストツールだけで生成し、試験以外に MSI、照会 PE、サービスを配布しない。依存追加なし。

2026-12-30。`tools/console-summary` と検査の追加部分は自作 MIT。既存のホスト用 Bash、awk、coreutils を使い、ランタイムにはリンクしない。保存した TSV は本プロジェクトの自作 PE の測定値のみで、参照 OS や外部ライブラリのコードは含まない。

2026-12-30。サービス引数、[コマンドライン照合](../tests/msicommand)、[構成照会](../tests/msiline)、MSI の作成と検査は自作 MIT。`tools/services-probe --service-command` と `tools/svcconfig-probe --service-command` は既確認の Ubuntu LLVM 18.1.3 と自作 C、DEF を使う。CRT なしの x64 / ARM64 各組でインポートがそれぞれ 13 件と 17 件で一致し、KERNEL32 と ADVAPI32 の自作宣言の範囲内。`tools/author-msi --service-command` が両 PE のうちサービスだけを自作 MSI に収録する。いずれも試験専用で通常配布物に追加しない。外部の DLL やコード、新しい依存はない。

2026-12-30。メモリストリーム本体、[複製と入出力](../tests/memstream)、[位置と転送](../tests/memseek)、[容量とスレッド](../tests/memcaps) は自作 MIT。`tools/abi-probe memstream memseek memcaps` と既確認の Ubuntu LLVM 18.1.3 で自作 C と DEF から CRT なしで生成。各 PE のインポートは両 ISA 共通で 6、4、8 件、KERNEL32 と SHLWAPI の自作宣言に一致した。いずれも試験用。Windows SDK、シェルや COM の実装コード、実行バイナリの取り込みはない。依存の変更なし。

2026-12-30。シェルリンクの読み取り、COM による編集、[編集と再読込](../tests/linkedit)、[容量と失敗時の確認](../tests/linklimit) は自作 MIT。`tools/abi-probe linkedit linklimit` は既確認の Ubuntu LLVM 18.1.3 と自作の宣言を使用した。CRT なしの自作 PE の KERNEL32、OLE32、SHLWAPI に対するインポートは両 ISA とも順に計 8、7 件で宣言と照合した。既存の `tests/linkcheck` の PE は変更せず両環境で共用する。テスト専用で Windows の COM 実装と DLL は同梱しない。依存の追加なし。

2026-12-30。ファイルからのリンクの読込、ANSI 処理と [linkfile](../tests/linkfile) は自作 MIT。既確認の Ubuntu LLVM 18.1.3 と `tools/abi-probe linkfile` で自作 C と DEF から x64 / ARM64 の CRT なしの PE を生成。KERNEL32 と OLE32 の 9 件を両形式で照合した。自作 MSI を扱う試験用に限る。新規の第三者部品はない。

2026-12-30。`memcaps` に自作の部分転送試験を追加し、同じ Ubuntu LLVM 18.1.3 と C、DEF から各形式を生成し直した。インポート 8 件と試験用途は従来どおり。`memseek` の回帰値は同じ自作 PE の観測値のみで、PE、ツール、依存物は変更していない。

2026-12-30。初期内容付きファイル作成、リンク保存、[linksave](../tests/linksave) の試験は自作 MIT。既確認の Ubuntu LLVM 18.1.3 と `tools/abi-probe linksave` で自作 C と DEF から各 ISA に 1 回ずつ CRT なしの PE を生成。両 ISA のインポートは KERNEL32 と OLE32 の 10 件に限定し照合した。試験専用で新規依存、第三者のショートカット、実行対象アプリの追加はない。

2026-12-30。シェルからのリンク読込・起動と [linklaunch](../tests/linklaunch) は自作 MIT。自作 C と DEF、既確認の Ubuntu LLVM 18.1.3、`tools/abi-probe linklaunch` を使用。CRT なし、インポートは両 ISA とも KERNEL32、OLE32、SHELL32 の合計 22 件を照合。試験専用で、子 PE は生成済みの自作 PE のファイル名を変えた同一バイト列。依存と再配布の変更はない。

2026-12-30。永続ボリューム内の作業領域の変更、配置比較、RDP 表示名の試験も自作 MIT。既存のファイル形式、自作 CRC 処理、既確認のビルド、比較、RDP の各ツールを使用した。依存の追加・更新なし。

2026-12-30。CP932 でのリンク保存と読込、[linkkanji](../tests/linkkanji) は自作 MIT。既確認の変換処理を nls.h から sjis.h に移動した。jis.h の表の由来、BSD-3-Clause の表示と許諾、THIRD_PARTY_NOTICES の同梱は従来通り。自作ソースと 3 個の DEF を既確認の Ubuntu LLVM 18.1.3 でビルドし、試験専用の各 PE の 22 インポートと DEF を照合した。新しい依存や外部のリンクファイルは含まない。

2026-12-30。サービスなしのマシン単位の導入、製品登録済みファイルの起動、[アプリ PE](../tests/msilinkapp) と [試験用 MSI の生成](../tests/msipkg/author.c) は自作 MIT。試験用 PE は自作 C と DEF を既確認の Ubuntu LLVM 18.1.3 で各 1 回生成し、2 DLL の 15 インポートを照合した。自作の CFB、MSZIP、アイコンと上記の PE で媒体を作り、試験時に生成する。第三者の PE、MSI、SDK、追加のランタイムは含まない。

2026-12-30。メモ帳の配置試験は既存の自作 [notedesk](../tests/notedesk/SHA256SUMS) をそのまま使用。[起動ウィンドウ](../tests/msipaper)、自作の DLL インポート定義、CP932 の表示データ、ARM64 で 112 バイトの構造体コピーに使う [copy.c](../tests/msipaper/copy.c) は自作 MIT。既確認の Ubuntu LLVM 18.1.3 を使用し、生成した PE は x64 / ARM64 とも 6 DLL・45 インポート。CRT は含まない。変更した容量パーサーと中継オプションも自作。既存のフォントとライセンスは従来どおり。

2026-12-30。RDP 用 `paper` に選択した [起動元](../tests/msipaper)、[メモ帳](../tests/notedesk)、[セットアップ](../tests/msisetup)、[システム試験 PE](../guest/system)、2 個の MSI は既審査の自作 MIT。Linux 配布物には対応する両 ISA のバイナリと照合値を収録。Windows 接続用には既存の自作 PowerShell の選択肢を追加した。新しい外部パッケージ、OS ファイル、クライアント本体の同梱はない。既存の Node.js、IB16、ホストツールの扱いは不変。

2026-12-30。`/seat prepare-msi`、[パスを開く処理](../src/privatefd.h)、Pod 定義、[投影の試験](../tests/pod-paper) は自作 MIT。SHA-256 は [既存の自作実装](../src/sha256.h) を再利用。自作の PE、MSI はテスト時の ConfigMap で提供し、通常用 OCI には含めない。ホスト側の YAML 生成と検査には既存の Bash、awk、GNU coreutils、RDP 検査には既審査の Node.js を使用。Kubernetes のソース、SDK、追加パッケージは取り込んでいない。

2026-12-30。加算アプリの [EXE と DLL](../tests/dll)、[親 PE とインポート定義](../tests/msimath)、媒体作成の変更、登録と転送の検査は自作 MIT。親のコンパイルは既確認の Ubuntu LLVM 18.1.3。ARM64 の構造体コピーには既存の [copy.c](../tests/msipaper/copy.c) をリンクした。通常のインポート表は親が 2 DLL、8 関数。CRT や追加の第三者コードは含まない。PE は自己試験用、MSI はテスト時に生成。通常用 OCI の内容にゲスト部品は加えない。

2026-12-30。ファイル検索と [longfile](../tests/longfile)、[findpaths](../tests/findpaths)、[findjp](../tests/findjp) の C、宣言、DEF、テスト PE は自作 MIT。既審査の LLVM 18.1.3 による CRT なしの試験生成のみ。仕様から引数と挙動を確認し、SDK や第三者コードは取り込んでいない。新規依存なし。配布用ランタイムには検索処理のみを含める。

2026-12-30。新たな [Path 経由の試験](../tests/msimathpath) は自作 MIT。既審査の自作 MSI 作成器で既存の加算 EXE と DLL を同梱する。試験用起動元は自作宣言と既存の出力処理を使い、ビルド専用 LLVM 18.1.3 で生成。新規ライブラリ、サービス、顧客向け同梱物なし。`editpaste` の再試行判定は自作 PE が出力した数値のみ。

2026-12-31。[pathslots](../tests/pathslots) と [shlparts](../tests/shlparts) は自作 MIT の C と公開 API 名による独自宣言。既審査の LLVM 18.1.3 でビルドする比較用 PE だけを追加。ライセンス済み比較機内のシステム DLL は同機上での API 比較に限り、ファイルやコードの転用は行わない。第三者依存の変更なし。

2026-12-31。[シェルのパス処理](../src/shellpath.h)、[単体試験](../tests/shlunit.c)、shltext、shljoin、shldirs、shlcp は自作 MIT。ビルド専用の既審査 LLVM 18.1.3 と独自宣言から CRT なしの試験 PE を生成。64 個の名前に対応する公開番号と試験結果は [自作の比較 PE](../tests/pathslots) による数値の記録。比較機のライブラリ、コード、素材は同梱しない。依存の追加なし。

2026-12-31。[PathCch](../src/pathcch.h) と [cchfile](../tests/cchfile)、[cchroot](../tests/cchroot) は自作 MIT。Microsoft 公開文書の契約名と関数名を使用し、DEF と ABI 宣言を自作。既審査の LLVM 18.1.3 で比較用 PE を生成。Pathcch.lib、SDK、システム DLL の取り込みなし。新規依存なし。

2026-12-31。[連結と正規化](../src/cchcompose.h)、自作試験 [cchjoin](../tests/cchjoin) と [cchalloc](../tests/cchalloc) は MIT。既審査の LLVM 18.1.3 をビルド時に使用。独自宣言と名前だけの DEF から CRT なしの PE を生成し、両 ISA の実インポートを照合した。SDK、Pathcch.lib、Windows の DLL は取り込まない。追加の依存、配布物の条件変更なし。

2026-12-31。cchrange と msimaint は独自の比較試験で MIT。既審査の LLVM 18.1.3 と自作宣言を使い、各 ISA の実インポートを照合。Windows 上のモジュールから取り込むコードや素材はなく、新しい配布依存なし。

2026-12-31。製品の所有記録と削除、msiremove、removeunit、msimaintapp の MSI 生成部分は自作 MIT。[既存の自作 PE](../tests/msilinkapp) を再コンパイルせずに同梱した。既審査の LLVM 18.1.3 と独自の宣言・DEF で削除元をビルドし、CRT の生成断片や追加の SDK ライブラリを使用していない。公開番号は自作の msimaint の測定値。依存追加なし。試験用 MSI と削除元を運用向け OCI には追加していない。

2026-12-31。cchforms の両 ISA の自作 PE、cchrange で観測した数値、オフライン RDP 試験の計測は MIT。既審査の LLVM 18.1.3 と自作宣言を使い PE のインポートを照合した。Windows の PowerShell と .NET の既設機能は試験先で利用し、配布物には追加しない。参照 OS のコードとファイルは採取しない。

2026-12-31。仮想バスと PnP 処理、CFGMGR32、ページ属性表、[自作アプリと SYS](../tests/pnp)、[空の一覧を測るアプリ](../tests/cfglists) は MIT。宣言、構造体、インポート用の定義は公開仕様に基づく自作。既審査の LLVM 18.1.3 で CRT なしの PE を生成し、[生成手順](../tools/pnp-probe) は実インポートを宣言と照合する。WDK、SDK、Windows のバイナリは取り込まない。SYS と装置利用アプリはリポジトリの隔離試験専用。比較先では自作クラスだけを照会し、機器名や識別子を出力しない。

2026-12-31。cchsteps の PE 2 個と cchforms の単体試験は MIT の自作。既審査の LLVM 18.1.3 と自作定義で生成し、実インポートを照合した。比較記録は固定した自作入力の変換結果と数値だけで配布物への新規依存はない。

2026-12-31。SetupAPI と構成マネージャー、[仮想装置用 PE](../tests/setupdev)、[空一覧の比較用 PE](../tests/setupnone) は公開仕様を参照した自作 MIT。既審査の LLVM 18.1.3 と自作宣言だけを使用し、両 ISA の実インポートを照合済み。Windows 比較ジョブは自作の識別子で検索し、数値だけを保存する。実機の SYS、装置名、アプリのコードの採取は行わない。

2026-12-31。ドライブ相対表記の処理と境界試験は自作 MIT。`tests/cchsteps/server.txt` と `docs/console-e00e0693-*.tsv` は既存の自作 PE による観測値。Windows のコード、SDK、配布物の追加はない。

2026-12-31。仮想バスの属性、[アプリ](../tests/devprops)、[試験用ドライバー](../tests/propdriver)、[生成手順](../tools/propdriver-probe) は自作 MIT。既存の自作 WDM 試験ソースを再利用し、公開宣言は定数と ABI の照合に使用した。LLVM 18.1.3 の既審査構成でアプリ 10、SYS 11 のインポート名を検査。CRT、SDK、WDK、実機用ドライバーは組み込まない。CP932 は既存の変換表を利用する。試験 PE と SYS はソースリポジトリ内の自作試験用で、配布用の実行環境には追加しない。

2026-12-31。`tests/msibadge` の C ソース、独自の 2 サイズの図柄、RC 宣言、アイコン用 PE、MSI 作成処理、検査処理、`tests/msibadgelink` と装置の集計は自作 MIT。[生成手順](../tools/msibadge-probe) は既審査の LLVM 18.1.3 で自作の画像だけをリソース化し、`/noentry /nodefaultlib` で結合した。両ファイルともインポート、入力ライブラリ、CRT、実行コードなし。SDK 標準画像や外部素材は含まない。ソースと試験 PE はリポジトリ、MSI は試験時の生成物に限定し、運用用の配布物への追加はない。既存サービス PE、リンク読取用 PE の宣言と入力の SHA-256 も検査する。`docs/devices-91f9a158.tsv` は自作プログラムの実測値。

2026-12-31。`src/extracticon.h`、`tests/iconextract`、`tests/iconlimit` は自作 MIT。既審査の LLVM 18.1.3 と手書きのインポート宣言だけで CRT なしの比較用 PE を生成した。画像は既存の自作 MSI 用入力をそのまま利用する。試験プログラムはリポジトリ限定。外部の画像、変換ライブラリ、DLL、SDK のコードは追加していない。

2026-12-31。`tests/msiiconapp`、`tests/msiiconremove`、`tests/iconslots` と計測検査は自作 MIT。既審査の LLVM 18.1.3 で自作宣言と自作の ARM64 用コピー処理を使用した。両 ISA の実インポートは起動元 48、削除処理 16、配列の比較用 9。外部ライブラリ、SDK、CRT は組み込まない。MSI 内の画像とメモ帳は既存の自作成果物。これらの MSI は試験時にのみ生成する。比較用 PE とハッシュはリポジトリに収録した。`tests/iconextract/windows.txt` と `docs/badge-98020334.tsv` は自作 PE の観測値。

2026-12-31。RDP の `notebook` 用に、Linux 向け試験配布物に [起動元の PE](../tests/msiiconapp/SHA256SUMS) と [MSI 2 件](../tests/msiiconapp/PACKAGES.sha256) を追加した。両方の Linux 配布物に同じ x64、ARM64 用ファイルを収録する。中身は既存の自作メモ帳、データ専用の自作画像、独自の MSI 作成処理による表で、全て本体の MIT 条件で配布する。Windows 接続用の配布物で変更するのは自作スクリプトと手順のみ。計測は既確認のホスト用 Node.js の組み込み機能を使い、配布物に Node.js は含めない。新しい依存はない。

`tests/iconbatch` と共通ヘッダーは自作 MIT。[比較用 PE](../tests/iconbatch/SHA256SUMS) は既審査の LLVM 18.1.3 による CRT なしの構成で両 ISA とも 17 インポート。単体試験と Windows での比較専用で配布物に含めない。`tests/iconslots/windows.txt` は自作の比較用 PE の観測値。

2026-12-31。`src/devpropkey.h`、`tests/devkeys`、`tests/keydriver`、`tests/keynone` は自作 MIT。公開宣言は型、定数、呼出規約の確認に限り、Windows ヘッダーを組み込まない。既審査の LLVM 18.1.3 で CRT なしの試験アプリ、SYS、空の情報集合の照会用 PE を各 ISA ごとに作成し、インポート 11、11、9 個をそれぞれ確認した。リポジトリの試験専用で、運用用の配布物には追加しない。`docs/notebook-fb73f293-local.tsv` は既存の自作 PE と RDP 試験による手元の観測値。

2026-12-31。アイコンの一括取得・作成中断・出力配列の比較は自作 MIT。[枠数の比較](../tests/iconruns/SHA256SUMS) と [失敗時の後始末](../tests/icontransaction/SHA256SUMS) は既存の Ubuntu LLVM 18.1.3 で CRT なしに生成した。各 CPU のインポートを自作 def と照合した。寸法と色の数値は自作 PE の実測で、OS の画像データを配布しない。新しい依存はない。

2026-12-31。`tests/msisvcpair` は自作のサービス、照会プログラム、データ専用 PE と自作の表から組み立てる試験専用 MSI。[両パッケージの SHA-256](../tests/msisvcpair/PACKAGES.sha256) を固定した。[ショートカットの確認用 PE](../tests/pairlinks/SHA256SUMS) は既存の自作 C と宣言を同じ Ubuntu LLVM 18.1.3 で CRT なしに生成し、両 CPU の 9 個のインポートを確認した。全て自作 MIT。外部依存、配布フォント、サーバーのリンク対象を変更しない。

2026-12-31。[サービス](../tests/scbeacon/SHA256SUMS)、[操作画面](../tests/scpanel/SHA256SUMS)、[待機比較](../tests/wndwait/SHA256SUMS)、[試験 MSI](../tests/msipanel/PACKAGES.sha256) は自作 MIT。既存の Ubuntu LLVM 18.1.3、手書きの宣言と def のみで生成した。CRT なし。両 CPU で 9・34・22 インポートを照合した。既存の自作画像と表示用の IB16 を再利用した。フォントの OFL 表示、サーバーと接続用ツールの依存関係は従来どおり。

- 2026-12-31。`iconruns/windows.txt` と `service-client-932b503f.tsv` は自作試験から得た数値、識別子、ハッシュと自作 PE の出力。検算処理も自作 MIT。既存ランタイムと同じビルドで、外部コード、画像、配布用依存の追加なし。

- 2026-12-31。RDP 試験配布物の Linux x64 と ARM64 に、自作 MIT の `scpanel`、`scbeacon` の審査済み 2 形式（各 1 本）と、それらを格納した `msipanel` の MSI 2 本を共通で含める。出所は各 `tests` ディレクトリの C と `tests/msipkg`、照合値は `SHA256SUMS` と `PACKAGES.sha256`。Windows 接続用は自作スクリプトの選択肢を増やした。検査専用の `scquery` は配布物に含めない。追加依存なし。

- 2026-12-31。RDP のサービス応答計測は既存の検査用 Node.js、既存の配布対象フォントの数字と空白、検証済みの自作画面を使用。自作 MIT の計測コードは試験専用で、追加依存および配布物の変更なし。

- 2026-12-31。オフラインの Pod 設定と検査コードは自作 MIT。`msipanel` と `msiiconapp` の PE と MSI は既存の自作試験成果物。ConfigMap として別配布し、OCI に追加しない。`tests/msiiconapp/pod.sha256` は自作の画面を計測したハッシュのみ。外部バイナリ、ライブラリ、素材の追加なし。

- 2026-12-31。表示処理、画素単位の参照処理、生成した入力と計測スクリプトはリポジトリの自作 MIT。サーバーには処理本体だけを含める。既存の Clang/LLD 18.1.3 を使い、固定長のメモリ操作とベクトル比較をホストの命令にコンパイルした。両 CPU 用の `seat` について外部の未定義シンボル、動的依存、追加ライブラリがないことを検査。外部の画像や第三者のコードは追加していない。

- 2026-12-31。`ifacekeys` と `ifacenone` のコード、宣言、インポート定義は自作 MIT。[設計に記載した公開資料](design.md#デバイスインターフェイスの属性) は互換に必要な定数と呼出規約の参照のみ。自作 PE は既存の Clang と LLD で `tools/abi-probe ifacekeys ifacenone` により各 ISA につき 1 回生成した。12 と 11 のインポートを宣言と両 PE で照合。SDK ライブラリ、CRT、外部の SYS やデータの追加なし。性能記録の TSV は独自試験の測定結果。

- 2026-12-31。仮想カーネルの列挙とメモリ処理、共有した属性の宣言、`tests/ifacedriver` は自作 MIT。試験専用の SYS は既存の Ubuntu Clang、llvm-dlltool、LLD 18.1.3 で `tools/propdriver-probe --interface` を使い、両 ISA で 1 回ずつ生成した。インポートは自作の宣言どおり各 13 件。既存のアプリ PE のハッシュは維持した。外部ライブラリ、WDK、Windows のバイナリの追加なし。

- 2026-12-31。ドライバーのタグ付き領域と `tests/pooldriver` は本プロジェクトの自作 MIT。`tools/propdriver-probe --pool` で既存の Ubuntu LLVM 18.1.3 を使い、自作の仮想デバイス試験用 SYS を各 ISA につき 1 回生成した。宣言と各 SYS のインポート 13 件の一致を確認。SYS は試験専用でサーバーの実行ファイルと利用者向け配布物に含めない。新しい第三者の部品はない。

- 2026-12-31。仮想バスの属性通知、試験用の独自キー、日本語の試験文字列と照会プログラムは本プロジェクトの MIT。既存の Ubuntu LLVM 18.1.3 を使い、`tools/propdriver-probe --live` で `livedriver`、`tools/abi-probe ifacelive ifacesize` で自作アプリを各 ISA につき 1 回生成した。宣言と各 PE のインポートは順に 12、15、5 件で一致した。Windows 比較用は `ifacesize` のみ。SDK、CRT、第三者のドライバーは不使用。画面転送の TSV は自身の計測記録。

- 2026-12-31。操作画面、図形で描いた数字、起動オプション、試験と計測データは自作 MIT。`tools/abi-probe devmeter` で既存の Ubuntu LLVM 18.1.3 から 2 本を各 1 回生成した。書き起こした 37 件のインポートと各 PE を照合した。`livedriver` は同一の自作 SYS を使用する。画面試験は既存の `IB16.ibf` と自作素材を使い、試験用のハッシュだけを記録した。外部のフォントやアイコン、ドライバーを追加していない。

- 2026-12-31。RDP 接続のプロファイル、操作スクリプト、検査コードは自作 MIT。Linux 用の RDP 試験配布物に `tests/devmeter` の EXE と `tests/livedriver` の SYS を両 ISA 分、各 SHA256SUMS とともに追加した。いずれも本プロジェクトの自作試験用 PE。Windows 接続用は既存の設定、MIT 許諾文、手順書、自作の PowerShell とハッシュのみ。既存の Node.js の導入方法と配布範囲に変更はない。

- 2026-12-31。RDP の操作時間計測、専用ファイルの検算、CI の入力と出力の検査は自作 MIT。`tests/devmeter/steps.sha256` は既存の自作 EXE、SYS と既存の試験用フォントで得たフレームのハッシュ 32 件。計測コードと記録は開発側のみで使用する。外部部品の追加・更新なし。

- 2026-12-31。`meter` の Pod 生成、2 セッションの表示・保存・RDP 試験、PowerShell の検査は自作 MIT。`tests/devmeter/resume.sha256` は既存の自作アプリ、SYS、フォントから得た再開直後の画面 8 枚のハッシュ。設定と試験は管理・開発側のみ。配布する Windows 接続スクリプトとその検査用ハッシュを照合する。外部部品の追加・更新なし。

- 2026-12-31。`e0d717c1` で分離した [試験用の画面ハッシュ読取処理](../tests/rdp/meter.cjs) は既存の自作試験に由来する MIT のコード。ファイル読取とアサーションは検査済みの Node.js 標準機能だけを使う。`tests/rdp/pair.cjs` と `tests/rdp/profile.cjs` からの固定パスのみを許可。配布物に入らない。計測結果は自作の試験で得た数値。外部部品の追加・更新なし。

- 2026-12-31。RDP 矩形の切り出し、合成した色パターン、検査は自作 MIT。[MS-RDPBCGR の公開仕様](design.md#rdp-の部分描画で転送する矩形) を参照。サーバーに含む変更は `rdp/screen.cjs` のみ。画像比較は自作の試験用フレームを使い、開発環境でのみ実行する。新しいライブラリ、素材、生成コードの取り込みなし。

### デバイスインスタンスの値と再起動（2026-12-31）

[アプリ](../tests/nodefields)、[仮想ドライバー](../tests/nodedriver)、[保存形式](../src/pnpstate.h)、[試験](../tests/pnp-volume) は独自 C・DEF・シェル、MIT。設計書の Microsoft DDI と WDF 2.15 は仕様、定数の確認のみ。SDK、WDK、第三者のソースやオブジェクトは取り込まない。既確認の LLVM 18.1.3 で `tools/abi-probe nodefields` と `tools/propdriver-probe --node` が各 ISA 用に PE と SYS を 1 本ずつ生成。llvm-readobj で独自 DEF のインポートと照合。CRT なし。試験専用の 4 本と SHA-256 はリポジトリに置き、サーバー本体へのリンク、通常 OCI や顧客への同梱、ホスト OS への SYS 登録は行わない。追加依存なし。

### 一覧内のデバイスの操作（2026-12-31）

[SetupAPI 実装](../src/setupdi.h)、[仮想バスの確認](../tests/setupedit)、[空の一覧の比較](../tests/setupopen) は独自 C と独自宣言・DEF、MIT。Microsoft Learn と win32metadata 0a23c13 は意味、定数、配置の参照のみ。既確認の LLVM 18.1.3 と `tools/abi-probe setupedit setupopen` で両 ISA の PE 各 2 本を生成し、インポート 22 / 15 件を独自 DEF と照合した。SDK、CRT、第三者の実装は含まない。生成物はリポジトリでの試験用。Windows で比較するのは setupopen のみ。通常の配布イメージと接続用キットには追加しない。新規依存なし。

### 構成マネージャーの ID 一覧と記録（2026-12-31）

[仮想ツリーの選択](../src/cmlists.h)、[ツリーの照合](../tests/cfgids)、[空の一覧](../tests/cfgempty)、[実測の検査](../tests/node-records) は独自 C、DEF、シェル、awk、MIT。[GUID の読取](../src/guidparse.h) は既存の独自 COM 実装から分離した。Microsoft Learn と win32metadata 0a23c13 は仕様と定数だけを参照した。`tools/abi-probe cfgids cfgempty` で既確認の LLVM 18.1.3 を使用。各 2 ISA の試験 PE のインポート 20 / 7 件を独自 DEF と照合した。CRT、SDK のコード、外部 CPU ライブラリ、配布用の別依存はない。試験 PE と試験記録はリポジトリだけに置く。

### デバイス管理画面と RDP 配布の追加（2026-12-31）

[管理画面](../tests/inventory)、[試験](../tests/device-inventory)、既存の [nodedriver](../tests/nodedriver)、変更した Linux / Windows 起動処理、RDP 検査は本体と同じ独自実装、MIT。`tools/abi-probe inventory` で既確認の LLVM 18.1.3 を使い、CRT なしの PE を ISA ごとに 1 本生成。47 インポートを独自 DEF と照合した。画面は自前の矩形描画と、既存の IB16 フォントを使う。フォントの OFL 表示は維持した。新規の外部依存・画像・ツールはない。

この版の Linux 試験用 RDP キットに限り、両 CPU の管理用 PE と既存の nodedriver SYS およびハッシュ一覧を同梱する。従来のリポジトリ内試験用から配布範囲を拡張した。通常 OCI と Windows 接続用キットには 4 本とも入れない。Windows 起動用 PowerShell の許可名を更新し、検査用の固定 SHA-256 も両方更新した。既存の Node.js は管理側で別途準備する。

2026-12-31。`tools/tenant-plan` の inventory で、既に審査した自作 MIT の管理アプリと nodedriver を両 ISA ごとにサーバー側の試験用 ConfigMap に収録する。OCI 本体への組み込みはない。画面の照合値は自作の PE とフォントによる描画から生成。設定出力、検査と計測に使うシェル、awk、C、Node.js の追加コードも自作 MIT。実行・配布に新しい第三者部品はない。

2026-12-31。ROUNDPS・ROUNDPD・ROUNDSS・ROUNDSD の実装、`tests/laneround` の両アセンブリ、awk の検査と固定データは自作 MIT。既存の `tests/lanes/client.c` と審査済みの LLVM 18.1.3 の clang、llvm-dlltool、lld-link で生成した。CRT なし。両 PE のインポートは KERNEL32 の ExitProcess、GetStdHandle、ReadFile、WriteFile だけ。試験用のリポジトリ成果物と CI で使用する。手引書や命令表のコードの取り込み、同梱物や依存の追加はない。

2026-12-31。レーン選択、差の和、通常メモリの読み取りと `tests/laneselect` は自作 MIT。既存の自作 C エントリー、両 ISA 用の自作アセンブリ、審査済み LLVM 18.1.3 でビルドした。両 PE のインポートは KERNEL32 の ExitProcess、GetStdHandle、ReadFile、WriteFile の 4 件のみ。サーバー本体と接続キットへの試験 PE の追加なし。RDP の TSV は自作試験の実測値。第三者の配布物や追加の依存はない。

2026-12-31。内積・横方向の演算・読み取り命令の実装と `tests/lanemath` は自作 MIT。共通の自作 C 部分と本試験のアセンブリを、審査済み LLVM 18.1.3 で PE に変換した。両版のインポートを照合し、KERNEL32 の GetStdHandle、ReadFile、WriteFile、ExitProcess のみ。固定ベクトル・検査用の awk も自作。試験データはソース配布と CI のみ。新しい依存はない。

2026-12-31。CRC32 命令の処理・機能照会、`tests/lanecrc`、`tests/vector-records` は自作 MIT。検査用の多項式計算は自作 awk。定数テーブルや外部の CRC ライブラリは追加していない。審査済み LLVM 18.1.3 による試験 PE は自作部分のみで、KERNEL32 の ExitProcess・GetStdHandle・ReadFile・WriteFile をインポートする。記録は自作試験の値のみ。試験用リポジトリと CI 以外の配布対象に追加なし。

2026-12-31。`src/sse42.h`、両 ISA の `tests/lanestring` と照合処理は自作 MIT。審査済み LLVM 18.1.3 で自作アセンブリの x64 版、自作 C の ARM64 版を Windows PE に変換し、KERNEL32 の GetStdHandle、ReadFile、WriteFile、ExitProcess だけがインポートされた。ネイティブ命令との比較用コードは Linux x64 の単体試験専用。既存のツールによる生成で追加依存はない。

2026-12-31。`src/terminal.h`、セッション識別・照会処理、`tests/{wtsself,wtsnames,wtschild}` は自作 MIT。公開仕様を参照して宣言と .def を自作した。既存の LLVM 18.1.3 で CRT をリンクせず、各 2 種の PE のインポート先とシンボルを .def と照合した。WTSAPI32.dll はランタイム内の自作 API 名で、純正 DLL・SDK コード・外部ライブラリの追加や同梱はない。

2026-12-31。接続通知、`tests/wtswatch`、`tests/rdp/session.cjs` は自作 MIT。プロジェクト内の宣言とフォントを再利用し、両 PE で 27 個のインポートと .def を照合した。試験専用の Node は既存の監査済み 24.21.0 と標準組み込み機能のみ。配布範囲や第三者依存に変更はない。

2026-12-31。サービス通知処理、`tests/scstation`、`tests/service-sessions`、MSI 生成の追加部分は自作 MIT。審査済みの LLVM 18.1.3 で CRT なしの 2 種のサービス PE を生成し、13 個のインポートを自作 .def と照合した。試験 MSI は自作サービス、反対の ISA の既存の自作 scpanel と自作の Badge.exe を既存の自作ツールで格納する。ローカル試験と CI 用で、通常の提供イメージへは追加しない。RDP 試験の依存に変更なし。

2026-12-31。セッション列挙・端末判定と `tests/{wtsremote,wtslist}` は自作 MIT。既存 LLVM 18.1.3 で自作 C と .def から両 ISA の PE を生成し、各 11 個・19 個のインポートを照合した。外部コンポーネント、配布範囲、ビルド専用ツールに変更なし。

2026-12-31。32 ビット色の交渉、平面別の RLE、試験側の復号器と画素列は公開仕様を読んで作成した自作 MIT。サーバーは既存の `rdp/*.cjs`、試験側は `tests/rdp` のみ。ホストの既存の Node.js 24.21.0 を用いる。第三者の実装、サンプル画像、圧縮データ、依存関係、配布素材の追加なし。

2026-12-31。表示設定、GDI、`tests/modeshape`、`tests/modetest` は自作 MIT。公開仕様を参照してゲストの宣言と構造体を定義。既存の LLVM 18.1.3 で CRT なしに生成し、両 ISA で各 13、14 個のインポートと自作 .def の一致を確認。SDK ヘッダー、ディスプレイドライバー、追加のライブラリは取り込んでいない。

2026-12-31。画像の行転送、`tests/dibrows` と `tests/dibcopy` は自作 MIT。画素は自作の数式、列パターンと単色マスク。既存 LLVM 18.1.3 による両 ISA の CRT なしの PE を確認し、インポートは自作の 10、12 個の宣言と一致した。外部画像、ライブラリ、SDK 断片の追加なし。

2026-12-31。画像配列の描画と `tests/{dibscale,dibpanel,modebytes}` は自作 MIT。既存の自作宣言と描画処理を再利用し、試験入力は独自の走査行、色と幾何パターン。LLVM 18.1.3 で作成した自作 PE の両 ISA のインポートが各 12、22、9 件であることを自作 .def と照合した。配布する第三者コードの変更なし。

2026-12-31。仮想画面の DC と `tests/{dcself,dcguard,dibband}` は自作 MIT。API の宣言、インポート名と 5 行の試験画像は自作。既存の確認済み LLVM 18.1.3 で CRT と SDK をリンクせず両 ISA の試験 PE を生成。実装はホスト側、PE は試験用で、Windows の画像・機器情報を素材として含めない。文字寸法の試験は既存の IB16 を使い配布条件に変更なし。新規の依存なし。

2026-12-31。仮想インターフェイス統計と `tests/{ifmeter,ifshape,dibcut,modesize}` は自作 MIT。Microsoft Learn の公開レイアウトを基に整数幅とオフセットを独自に指定。SDK ソース、ヘッダー、ライブラリ、データを同梱しない。既存の確認済み LLVM 18.1.3 と自作インポート名で CRT なしの試験 PE を生成。仲介・変換部分はサーバー用。外部依存と顧客配布物の変更なし。

2026-12-31。IP ファミリー別設定、機器名の変換、`tests/{ipfamily,ipdefaults,ifname,ifbounds}` は自作 MIT。Win64 の公開 ABI・関数名と独自宣言を使う。ホスト側の自作実装と試験用 PE を分離し、既存の許可済み LLVM 18.1.3 で生成。SDK、CRT、ネットワークライブラリを組み込まない。新たな依存物、素材、顧客配布物の追加なし。

2026-12-31。`tests/traffic` は自作の Win32 試験アプリ。日本語の表示と図形はソースで作成し、既存の IB16 を使用。`tests/ipinit` は初期化処理を確認する自作 PE。どちらも MIT。既存の審査済み LLVM 18.1.3、ABI の自作宣言と DLL 名を用い、追加ライブラリはない。両 ISA の traffic は Linux 側の試験用 RDP 配布物にも搭載する。Windows 用の接続設定、フォントの原許諾、第三者表示はそのまま。

2026-12-31。`tests/dibedge` と更新した `tests/modetest` は自作 MIT。既存の LLVM 18.1.3 による両 CPU 用の CRT なし試験 PE と定義ファイルを使用。表示設定と画像描画の比較用の整数列は自作 PE の標準出力。新しい依存、フォント、画像の同梱はない。

2026-12-31。IP 設定の初期値と通信モニターの Pod 生成・検査は自作 MIT。既存の試験 PE を同一ハッシュで再利用し、両ホストのランタイムと配布用ツールに追加の依存はない。初期値の比較表は自作試験の出力。

2026-12-31。通信試験の 32 枚の画面ハッシュは自作の `tests/traffic` と IB16 によるもの。計測と照合は既存の Node.js 組み込みモジュールと自作の RDP 試験クライアント、シェルで行う。新規の外部コードはない。

2026-12-31。UDP 状態の仲介・変換と `tests/{udpstate,udpfields,dibgap}` は自作 MIT。既存の LLVM 18.1.3 で両 ISA の試験 PE を作り、各定義ファイルと実際のインポートの全件を照合した。比較用 Windows への追加試験は統計 API による書き込みの範囲と自作画像の転送に限る。追加の依存、Windows 由来のコードや素材はない。

2026-12-31。`src/msiduplicate.h`、複製用の展開処理、`tests/install-duplicates` と `tests/msicopies/tables.h` は自作 MIT。既存の自作 MSI 作成器と LLVM 18.1.3 を用い、検証済みの自作 `msilinkapp` PE をそのまま格納した。`tests/{msicopies,msiclash}/PACKAGES.sha256` に両 ISA の試験専用媒体を固定。生成器、MSI、計測用 TSV はランタイムへの組み込みなし。Microsoft Learn は仕様参照のみ。新規依存、生成コード断片、外部素材、追加の配布条件なし。

2026-12-31。`src/cabselect.h` と `tests/cabselect.h` は本体の CAB 選択処理の分離と自作の小さい MSZIP テストデータ生成処理。`tests/udpaf` と `tests/dibjoin` の C・エクスポート定義・検査は自作 MIT。既存の LLVM 18.1.3 を使い、両 CPU の PE の実インポートは定義と一致（5 / 10 件）。各 PE と応答の数値記録は試験用。Windows のバイナリやヘッダーは同梱せず、配布・リンク依存の変更なし。

2026-12-31。`src/msitarget.h`、`tests/msitarget`、`tests/msitargetdll`、`tests/install-target` は自作 MIT。既存の LLVM 18.1.3 で CRT なしの PE・DLL を生成。両 ISA で定義と実インポートの組を比較し、PE は 26 件、DLL は MSI のみ 5 件。エクスポートは自作の SelectFolder。既存の自作 MSI 作成器・サービス・CP932 変換を共用し、媒体内の DLL と実行時に明示した DLL を照合する。生成物は試験用で、各 SHA256SUMS と PACKAGES.sha256 で固定。公開番号は独自試験の整数値だけを使用。追加依存とランタイム配布条件の変更なし。

同日。UDP の追加照合は既存の自作 `tests/udpstate/client.c` の変更に対して各 ISA の自作 PE を 1 回生成し、既存と同じ 17 インポートおよびハッシュを確認。試験用のみ。新規依存なし。

2026-12-31。`src/msicomponent.h`、`src/msifeaturecost.h`、`tests/msicomponent` と `tests/installer-components` は本体の MIT。既存の自作 MSI を埋め込み、または検算して読み取り専用で渡す。LLVM 18.1.3 による両 ISA 各 1 個の PE は 25 件のインポートを定義と照合済み。参照 Windows では自己作成したデータベースを照会し、数値だけを出力する。新たな外部コード、依存、配布物の変更なし。

2026-12-31。部品選択の試験 `tests/msipartdll` と再照会用 `tests/msisplit` は本体の MIT。自作 C と定義から LLVM 18.1.3 で各 ISA の DLL と PE を各 1 個生成。DLL は 7 インポートと公開関数 SelectNotes、照会用 PE は 8 インポートを確認。既存の自作サービスとこの DLL を自作ツールで 3 条件の媒体に格納し、計 6 個のハッシュを固定した。生成 MSI は試験用で配布に含めない。外部依存の変更なし。

2026-12-31。RDP の行ごとの比較範囲と送信内容の比較試験は既存の自作 JavaScript による本体 MIT。既存のホスト用 Node 24.21.0 の組み込み機能のみ。参照した MS-RDPBCGR の資料や第三者コードの取り込みはなく、配布範囲も変わらない。

2026-12-31。機能属性の実装、`tests/msiattrset`、`tests/msidiskreq` は本体の MIT。両 ISA で試験ごとに 1 個ずつ既存の自作 MSI を含む PE を LLVM 18.1.3 で生成し、定義とそれぞれ 21、16 件のインポートを照合した。参照時に出力するのは自作ゲストの数値のみ。新しい外部依存、素材、同梱物はない。

2026-12-31。単独の容量検証、`tests/msispacelimit`、機能属性の記録、部品除外の試験 DLL の修正は自作 MIT。既存の LLVM 18.1.3 で変更した試験ごとに両 ISA を各 1 回生成し、容量試験の 20 件、属性試験の 21 件、DLL の 7 件のインポートと公開名を確認。DLL の変更に合わせ自作 MSI の PackageCode と 6 媒体のハッシュを更新した。新規の第三者依存や配布範囲の変更なし。

2026-12-31。`tests/msispaceapi`、`tests/msifault`、`tests/msipkg/probedone.h` と後片付けの区別は本体 MIT。各自作試験の確定版から両 ISA の PE を 1 個ずつ生成。LLVM 18.1.3 の出力について、容量列挙 20、エラー記録 33、属性 23、検証前後の照会 18 の静的インポートを照合。追加の動的照会先は MSI.dll の公開 API 4 件。外部の DLL や生成用の第三者コードを同梱しない。

2026-12-31。再生比較、CI の追加試験、属性試験の親側の後処理は自作 MIT。既存のホスト用 Node 24.21.0 組み込みモジュールとシェル、比較側の PowerShell のみ。`msiattrset` は既存の自作 MSI を含め LLVM 18.1.3 で両 ISA 各 1 個を再生成、両方の 23 インポートと定義を照合。観測値は自作試験の数値だけ。新規の外部依存や同梱物なし。

2026-12-31。部品別容量照会・検証と境界試験は自作 MIT。`msispacelimit` の確定版から各 ISA 1 個の CRT 無し PE を既存 LLVM 18.1.3 で生成。両方の 23 インポートと自作定義を照合。参照用の `msispaceapi` と `msidiskreq` は同じ SHA-256 のまま。新規依存なし。

2026-12-31。Installer エラー保持・取得、SQL の診断、`tests/msifaultstate` と単体試験は自作 MIT。エラー番号・引数と数値比較結果を使用し、表示文・DLL・外部 SQL 実装は取り込まない。既存の LLVM 18.1.3 で自作 MSI 内蔵の PE を両 ISA 各 1 個生成。両方の 30 インポートと自作定義を照合。外部依存の変更なし。

2026-12-31。`tests/msiattrphase` と比較スクリプトは自作 MIT。自作 MSI を含む CRT なしの PE を既存の LLVM 18.1.3 で CPU ごとに 1 個生成し、両方の 26 インポートを定義と照合。10 条件は同じ PE に引数で渡す。既存の PowerShell、シェルと標準コマンドの範囲で新規依存なし。

2026-12-31。画素列の復号、既存 RLE の RGB 直接入力、比較記録の検証は本体 MIT。既存の自作 JavaScript、ホスト用 Node 24.21.0 の組み込み機能、試験専用のシェルと awk を使用。数値とハッシュは自作の試験画面に由来。コーデックや外部依存の追加・更新なし。

2026-12-31。WinRT の 17 エクスポート、文字列管理、API セット、単体試験、`tests/winstring` の C 宣言とインポート定義、起動用 PE は自作 MIT。公開された Microsoft Learn の関数仕様を参照し、ヘッダー、実装、純正 DLL、インポートライブラリの取り込みはない。既存のビルド専用 LLVM 18.1.3 で CRT なしに生成した 64 ビット 2 種の PE のインポート 25 名を自作定義と照合した。比較用のクリップボード記録は自作試験の数値のみ。追加依存と配布条件の変更なし。

2026-12-31。機能選択の照会、`tests/msivalid`、測定結果の再検査は自作 MIT。LLVM 18.1.3 で生成した両 PE は自作の MSI を含み、インポート 23 名を自作の定義と照合。純正 Windows の比較結果として保存するのは数値とジョブ識別子だけ。RDP 測定値は自作の画面とテスト入力による。新規依存なし。

`winstring` の境界値の記録に自作の出力補助を再利用し、`GetStdHandle` と `WriteFile` を含む 27 個のインポートを照合した。追加の第三者コードはない。

2026-12-31。WinRT の両端処理と置換、既存の自作 KMP 検索の共通化、検査処理、`winreplace` は自作 MIT。既存 LLVM 18.1.3 による CRT なしの PE 2 個のインポート 10 名を照合した。API セット名と引数は公開仕様を参照。新規依存なし。

2026-12-31。WinRT の Buffer、IInspectable、ファクトリの呼び出し、`tests/winbuffer` は自作 MIT。Microsoft Learn と Microsoft の公開メタデータを ABI の数値、名前、引数順の照合に使用。SDK の IDL、ヘッダー、生成バインディング、DLL、実装断片は組み込んでいない。既存のビルド専用 LLVM 18.1.3 で作成した CRT なしの 2 PE は 18 個のインポートを定義と照合した。ホスト・サーバー・顧客向けの新規依存なし。

2026-12-31。COM のページ登録、Installer の照会順序、文字列の境界処理、`tests/winempty` と期待値の検査は自作 MIT。既存のビルド専用 LLVM 18.1.3 で CRT なしの自作 PE を生成、インポート 12 名を照合。補助 Windows 環境から採用するのは自作 PE が書いた数値だけ。追加依存なし。

2026-12-31。WinRT の共通管理、PropertyValue、比較用の `winproperty` と `winmeta` は自作 MIT。公開 IDL で確認したのは ABI の識別子、型、メソッド順だけで、SDK のヘッダー、生成コードや DLL は収録しない。既存のビルド専用 LLVM 18.1.3 から CRT なしの 2 種の PE を各 CPU ごとに作成し、インポート 11 個と 12 個を自作宣言と突き合わせた。新たな依存・第三者表示・顧客向け同梱物はない。

2026-12-31。配列の複製と解放、ヒープ管理、文字列の戻り値、`winarray` と追加の単体試験は自作 MIT。WinRT 26100 の記載と公開 IDL から配列の型と引数の順を確認した。既存 LLVM 18.1.3 で CRT なしの x64 と ARM64 版を生成し、自作宣言の 14 インポートと照合。Windows 参照は自作 PE の数値出力だけを記録する。新たな外部コード、配布する第三者部品、依存の変更はない。

2026-12-31。WinRT の型別の参照、数値比較、`winref` と `winnum` は自作 MIT。Microsoft の公開資料と投影では型の署名、IID、メソッドの ABI を確認した。Rust の実装や生成ヘッダーを取り込んでいない。`tools/winrt-iids.cjs` は既に監査した Node.js 24.21.0 と内蔵 node:crypto を開発側の UUID 生成と CI 照合にだけ使う。`src/winids.inc` に残るのは数値定数。ランタイムや顧客配布物への Node.js、OpenSSL の追加はない。既存 LLVM 18.1.3 で生成した両 ISA の自作 PE は CRT なし、インポートはそれぞれ自作宣言の 12 個と 11 個のみ。

2026-12-31。MemoryBuffer、弱い参照、数値の変換、`tests/numberbox.c`、`winmemory` と `winweak` は自作 MIT。公開 IDL とヘッダーは識別子・型・引数順の確認だけに使用。ソース、宣言の断片、Windows 本体のコードは収録しない。自作の浮動小数点演算とヒープを再使用した。確認済みのビルド専用 LLVM 18.1.3 で各 PE を生成し、x64 と ARM64 のインポートは両試験とも 11 個、容量試験を更新した `winbuffer` は 18 個。CRT、依存追加、外部配布範囲の変更はない。

2026-12-31。WinRT の通知処理、`winmemory/api.h`、`winclose`、`winrevoke` は自作 MIT。公開仕様から確認した引数の並びと型識別子に基づき、試験側も独立した C の宣言を使用。既存の LLVM 18.1.3 による CRT なしの試験 PE 2 組で、両 CPU とも通知試験のインポート 12 件、実装上限の試験 10 件を .def と照合した。SDK、外部ライブラリ、配布用資産の追加なし。

2026-12-31。スレッド名、メモリの終了状態と参照試験の一時ファイル処理、`threadnames` と `winagain` は自作 MIT。既存ビルド用 LLVM 18.1.3 で両 CPU の PE を生成した。CRT なし、インポートは各 16 件と 11 件で宣言と一致。試験用の PowerShell と .NET は従来どおり Windows 参照環境だけで使う。新しいライブラリ、外部ソースや配布対象の第三者部品はない。

2026-12-31。スレッドを ID で開く処理、通知の順序、名前の戻り値、`threadopen`、`winrevoke` 更新は自作 MIT。既存ビルド用 LLVM 18.1.3 でテストのみの PE を各 ISA につき 1 本ずつ生成し、20 件と 10 件のインポートを確認。公開資料の関数と定数は照合に限り、外部の実装は取り込まない。記録した TSV は自作 PE と検査処理で得た計測値。公開物の外部依存に変更なし。

2026-12-31。スレッドの保証領域と復帰、ハンドルの検査、数値の変換、stackrequest、stacktrap、winround は自作 MIT。既存のビルド専用 LLVM 18.1.3 で各 ISA につき 1 本ずつ生成し、インポート 11、12、11 件を確認。stacktrap は自前の _resetstkoflw 宣言から名前で参照し、CRT 本体は組み込まない。テストの共通出力処理は自作 winnum から移動。追加依存、配布物への外部コード追加はない。

2026-12-31。仮想スレッドの時刻・CPU 使用量と threadtime、threadburn は自作 MIT。既存のビルド専用 LLVM 18.1.3 で各 ISA 向けに 1 本ずつ生成し、13 件と 8 件のインポートを照合した。外部 SDK、CRT、追加依存なし。プロセス計測は既存のホスト Linux との境界を維持する。

2026-12-31。非アクティブ画面の更新、スクロール、保証量取得の修正、screenarea と screenshift は自作 MIT。既存のビルド専用 LLVM 18.1.3 で各 ISA 向けに 1 本ずつ生成し、インポート 19 件と 12 件を照合した。関数の引数と構造体は Microsoft の公開仕様に合わせて独自宣言。Windows の SDK、端末のフォント、CRT は含まない。外部依存と配布範囲の変更なし。

2026-12-31。コードページの選択、画面とタイトル、screenbytes、consoletitle、screenedge は自作 MIT。既存のビルド専用 LLVM 18.1.3 で両 ISA ごとに 1 回ずつ生成し、インポート 19、14、10 件を照合。既存の符号変換を再利用し、新規の変換表、文字素材、SDK、CRT、第三者実装は含まない。配布範囲と外部依存に変更なし。

2026-12-31。GUI のキャレット、表示の検査、caret、caretframe は自作 MIT。ビルド専用 LLVM 18.1.3 でテスト用 PE を各 ISA ごとに 1 回生成、インポート 20、22 件を照合。ホストの検査プログラムは既存の自作 RGB 差分復号処理を使用。Windows の SDK、CRT、画像素材、第三者ソースの追加なし。配布対象の外部依存は変わらない。

2026-12-31。キャレットの子への対応、画面の読み出し境界、caretchild、screenrange は自作 MIT。既存のビルド専用 LLVM 18.1.3 で両 ISA の PE を各 1 回生成してインポート 23、13 件を確認。参照記録は自作プログラムによる数値の観測。新規の第三者依存や配布対象の変更なし。

2026-12-31。配列、キー変換とキャレットの状態、keyconvert、keywhere、keyround は自作 MIT。公開資料を参照し、配列用 DLL や画像、Windows のコードは含めない。既存のビルド専用 LLVM 18.1.3 で自作 PE を両 ISA 各 1 回生成し、インポート 14、9、31 件を確認。接続試験の起動と入力の診断は既存のテスト専用 Node.js を使用。第三者依存、配布範囲の変更なし。

2026-12-31。日本語 106 キー配置、コンソールの境界処理、keypairs、RDP との照合は自作 MIT。既存の LLVM 18.1.3 をビルド専用に使用し、両 ISA の CRT なし PE を各 1 回生成、インポート 7 件を確認。図版、他社の配列表や実装は取り込まない。参照結果は自作試験の数値。配布対象と依存に変更なし。

2026-12-31。EDIT でのキャレット、文字変換の出力長、editcaret、editbeam、keyextent は自作 MIT。既存のビルド専用 LLVM 18.1.3 で両 ISA 各 1 回生成しインポート 17、20、9 件を確認。描画試験は既存の IB16（SIL OFL 1.1）を外部データとして使用。第三者依存の追加や配布条件の変更なし。

2026-12-31。IME の文字列設定、ANSI・Unicode 通知、imwrite、imappend、imlimit、imcharacter、imansi は自作 MIT。既存の LLVM 18.1.3 で自作 PE を ISA ごとに各 1 回生成し、インポート 22、15、20、11、21 件を確認。imcharacter の初回リンクは標準出力用の宣言が足りず PE 生成前に終了した。既存の自作かな処理と既存の確認済み文字コード表、IB16（SIL OFL 1.1）を使用。Microsoft IME 本体、辞書、利用者データ、外部サービスを追加しない。

2026-12-31。IME の属性と文節、キー変換の余白処理、imclause、editorigin、更新した keyround は自作 MIT。既存のビルド専用 LLVM 18.1.3 で各ソース・ISA ごとに CRT なしの PE を 1 回生成。インポートを順に 17、15、32 件確認した。keyextent の観測値は自作 PE の出力。外部コードの追加や配布範囲の変更はない。

2026-12-31。自作 IME の情報、位置、候補表示、投稿枠、試験の変更は自作 MIT。公開 API と Windows SDK の定数を照合し、SDK ヘッダーや実装は取り込まない。既存のビルド専用 LLVM 18.1.3 により imfull、imform、impaint、改訂した imansi、editpadbox の CRT なし PE をソースと ISA ごとに 1 回生成。各 15、20、23、21、9 インポートを両 ISA で照合。描画は既存の IB16 を使用。追加依存なし。

2026-12-31。単一行 EDIT、試験用の描画位置判定、editascii は自作 MIT。既存のビルド専用 LLVM 18.1.3 で CRT なし PE を各 ISA 1 回生成し、インポート各 9 件を照合。記録した値は自作 PE による API 観測と自作ランタイム・IB16 での描画の SHA-256。Windows 由来のフォント、画面素材、コードの取り込みはなく、依存と配布範囲は変わらない。

2026-12-31。キー名・コード変換、試験 PE、観測値の検査を自作 MIT で追加。Microsoft Learn のビット定義・スキャン位置と自作 PE の結果を参照。キーボード DLL・SDK ヘッダー・表示用リソースは取り込まない。ビルド専用 LLVM 18.1.3 で keylabels、keycaps、keyextra、改訂した keyround の CRT なし PE をソースと ISA ごとに 1 回生成し、インポート各 5、7、9、34 件を両 ISA で照合。新しい第三者依存・配布対象はない。

2026-12-31。ホスト最適化設定、比較スクリプト、文字位置とキー名、自己試験と測定表は自作 MIT。既存のビルド専用 LLVM 18.1.3 で keycaps と keyround を各 ISA 1 回生成し、各 7、34 件のインポートを照合。ホスト ELF は引き続き freestanding の静的リンクで、CRT や組み込み関数ライブラリの追加なし。英語版で実行した自作 PE の数値のみ参照し、第三者のバイナリや素材を追加しない。

2026-12-31。スレッド別・ウィンドウ別の入力状態、関連付け、imlinks、imcontexts、imroutes は自作 MIT。公開仕様とフラグ値だけを照合。既存のビルド専用 LLVM 18.1.3 で CRT なし PE を各 ISA 1 回生成し、各 14、27、22 件のインポートを照合した。IME 本体、辞書、SDK ヘッダー、インポートライブラリを外部から取得・同梱しない。既存の配布範囲に変更なし。

2026-12-31。入力コンテキストの列挙、無効化、Print Screen の変換と検査を自作 MIT で実装。既存のビルド専用 LLVM 18.1.3 で imenum、imthread、imdisable、imactive を各 ISA 1 回生成。各 16、21、20、11 件のインポートを照合。参照した公開文書から API やフラグの動作を確認し、ヘッダーや関数の実装は取り込まない。新規依存、外部のフォントやキーボード資産の追加なし。

### IME 列挙範囲と処理中の再入試験（2027-01-01）

[imscope](../tests/imscope) と [imredirect](../tests/imredirect) は自作 C、型宣言、DEF と既存の自作出力処理から [abi-probe](../tools/abi-probe) で生成した MIT の試験 PE 各 2 本。Ubuntu LLVM 18.1.3（1:18.1.3-1ubuntu1、[台帳](tools.tsv)）を再使用。生成前にツール本体とライブラリの許諾原文のハッシュを台帳と照合。生成後は両 ISA のインポートを各 DEF と照合し、それぞれ 22 名と 10 名が一致。CRT、SDK の実装、外部素材は含まない。比較値は自作 PE が出力した数値。配布対象はソースと試験一式で、サーバー本体と接続クライアントに試験 PE は追加しない。

### ホストのメモリ操作と大型導入の計測（2027-01-01）

[バイト操作](../src/bytes.h)、[境界試験](../tests/bytecopy.c)、読み取り専用の受け渡しと計測は自作 MIT。既存の Ubuntu LLVM 18.1.3 の組み込み命令と [measure](../tests/measure.c) を使用。新しい依存はない。両 CPU の ELF に追加の動的リンク、未解決シンボルはない。試験支援用のプログラムや計測記録はランタイムに含めない。

### BMI と AdvSIMD 可変シフト（2027-01-01）

[整数操作](../src/bmi.h)、[ARM64 演算](../src/neonint.h)、単体試験のインラインアセンブリー、[lanebmi](../tests/lanebmi) と [laneshift](../tests/laneshift) の C・アセンブリー・AWK・固定入出力は自作 MIT。仕様書からコードの取り込みなし。ビルド専用の既存 Ubuntu LLVM 18.1.3 で [共通 C](../tests/lanes/client.c) と演算部を [各設定の各 ISA で 1 回](../tools/lanes-probe) リンク。計 4 本は試験専用 PE。各 PE のインポートが自作 DEF に宣言した KERNEL32.dll の GetStdHandle、ReadFile、WriteFile、ExitProcess のみであることを照合した。CRT、外部 CPU ライブラリ、追加のコンパイラー補助関数、同梱する第三者部品の追加なし。

### IME のスレッド・ウィンドウ寿命の試験（2027-01-01）

[imlife](../tests/imlife)、[imdrop](../tests/imdrop)、更新した [imthread](../tests/imthread) は自作 MIT。既存の Ubuntu LLVM 18.1.3 と [abi-probe](../tools/abi-probe) を使用し、各設定で x64・ARM64 の試験専用 PE を各 1 回生成。実際のインポートは各 ISA とも自作 DEF の 20、10、22 項目にそれぞれ一致。CRT、SDK ライブラリ、入力辞書、参照 OS の部品を配布物に加えていない。観測ファイルは自作 PE でコールバックと API の結果を相対番号に変換した値。

### 計測記録の照合（2027-01-01）

[大型導入](../tests/coupled-records) と [演算](../tests/vector-records) の照合は自作 MIT の試験専用シェルと AWK。TSV は自作試験の計測と識別情報に限定。既存の検査ツールを使用し、ランタイムや OCI の依存・同梱物の追加なし。

### 入力と読み取りの追加観測（2027-01-01）

imlife、imdrop、exerrors の追加値は既存の自作 MIT 試験が記録した相対識別子、件数、戻り値等。PE の再生成、依存の変更、参照環境の部品の取り込みはない。

### 論理フォント（2027-01-01）

[fontapi](../tests/fontapi)、[fontpaint](../tests/fontpaint)、[fontmap](../tests/fontmap)、[fontwindow](../tests/fontwindow) は自作 MIT 試験。既存の Ubuntu LLVM 18.1.3 と `tools/abi-probe` で各設定から各 ISA の PE を 1 回ずつ生成、各 22、27、27、21 インポートを自作 DEF と照合。CRT と SDK 由来のライブラリなし。IB16 とその既存の表示・配布条件は変更なし。参照環境から書体、字形、描画画像を持ち込んでいない。ランタイムの外部依存追加なし。

### 変換中のフォントの検査（2027-01-01）

[imfont](../tests/imfont)、[imfontjp](../tests/imfontjp)、[imfontedit](../tests/imfontedit) は自作 MIT。各設定で各 ISA の PE を 1 回生成、既存の Ubuntu LLVM 18.1.3 のツールでインポート各 19、17、27 件と自作 DEF を照合。ARM64 の imfontjp の構造体代入が参照する memcpy は既存の [自作のコピー処理](../tests/msipaper/copy.c) を静的に結合。CRT、SDK ヘッダー、参照環境のフォント情報、外部 IME や辞書の追加なし。

### テキストの計測（2027-01-01）

[fontfit](../tests/fontfit)、[fontfitjp](../tests/fontfitjp)、[fontwidth](../tests/fontwidth) は自作の MIT 試験。既存の Ubuntu LLVM 18.1.3 で各 ISA の PE を各設定 1 回だけ生成。宣言と実インポートはそれぞれ 13、11、15 件。取得したシステム書体やメトリック表を同梱しない。参照用には試験文字列の収容数と API 間の整合性を数値化した結果を使う。外部依存と配布条件は変更なし。

[fontface](../tests/fontface) も同じ条件の試験専用 PE。各 ISA とも 7 インポートを照合し、出力は長さの比較、NUL の有無、バッファーの番兵の検査に限定した。

### 描画先の復元と境界の検査（2027-01-01）

[dcsave](../tests/dcsave)、[dcstack](../tests/dcstack)、[dcpaint](../tests/dcpaint) は自作 MIT。既存の Ubuntu LLVM 18.1.3 から各設定で x64 と ARM64 用 PE を 1 回ずつ生成し、自作 DEF と実インポート 26、18、25 件を各 ISA で照合。CRT なし。描画試験は自作ウィンドウと自作の配色だけを使う。外部依存と同梱物の変更なし。

### 作業日誌の集計（2027-01-01）

[抽出](../tools/profile-log)、[検証](../tools/verify-records)、[試験](../tests/profile-records) の変更は自作 MIT。既存の試験用シェルと awk のみで、依存と配布バイナリの追加なし。

### 書体初期値の試験（2027-01-01）

[imfontinit](../tests/imfontinit) は自作 MIT。既存の Ubuntu LLVM 18.1.3 で各 ISA につき 1 回生成し、CRT なし、自作 DEF の 15 項目と実インポートを照合。比較記録は自作アプリの数値のみで、OS の書体名と描画データは保存しない。依存追加なし。

### 文字位置の試験（2027-01-01）

[textorigin](../tests/textorigin)、[textplace](../tests/textplace)、[textedge](../tests/textedge) は自作 MIT。Ubuntu LLVM 18.1.3 と自作の宣言を使い、既存の IB16 を参照。CRT なしで各 ISA・設定ごとに 1 回生成。自作 DEF と PE の実インポートをそれぞれ 15、25、14 項目照合。依存追加なし。

### 移動量配列と文字描画の試験（2027-01-01）

[textspace](../tests/textspace)、[textgap](../tests/textgap)、[textrun](../tests/textrun) は自作 MIT。CRT なし、Ubuntu LLVM 18.1.3、両 ISA につき各 1 回生成、自作 DEF と実インポート 17、16、20 件を照合。背景色、アプリ自身が指定した座標との差を比較し、OS の字形は持ち出さない。依存追加なし。

### コントロールと入力コンテキストの書体（2027-01-01）

[ctrlfont](../tests/ctrlfont)、[ctrltype](../tests/ctrltype)、[ctrlpaint](../tests/ctrlpaint) と変更した [imfontjp](../tests/imfontjp) は自作 MIT。Ubuntu LLVM 18.1.3 で各 ISA ごとに 1 回ずつ生成し、14、19、11、17 項目の実インポートを自作 DEF と照合。補助比較は真偽値だけを保存し、システムの字形・書体名・ハンドル値は含めない。新規依存なし。

### 一覧の書体と行位置（2027-01-01）

[rowfont](../tests/rowfont)、[rowhit](../tests/rowhit)、[rowpaint](../tests/rowpaint) は自作 MIT。Ubuntu LLVM 18.1.3 で x64 と ARM64 ごとに各 1 回、CRT なしで生成し、自作 DEF と実インポート 17、14、11 件を確認した。比較には真偽値と既存の IB16 のみを使い、Windows の素材は取得しない。新規依存なし。

### 編集欄と変換確定（2027-01-01）

[editfont](../tests/editfont)、[editfit](../tests/editfit)、[editpaint](../tests/editpaint)、[editcompose](../tests/editcompose) は自作 MIT。Ubuntu LLVM 18.1.3 で両 ISA 各 1 回、CRT なしで生成。自作 DEF と実インポートを 17、11、11、27 件照合した。画素の検査は既存の IB16 を使用し、外部のフォント・IME 辞書・新規依存なし。

### インストール済み機能の利用履歴（2027-01-01）

[msiuse](../tests/msiuse)、[msiusage](../tests/msiusage)、[msiuseinit](../tests/msiuseinit) は自作 MIT。Ubuntu LLVM 18.1.3、CRT なし、各 ISA 1 回生成。実インポートは自作 DEF と 7、7、5 件一致。msiuseinit だけが補助比較対象で、自作の未登録 ID を照会する。公開 SDK 宣言は引数・定数の確認に限り、ヘッダーや実装は取り込んでいない。既存の自作 msiclients 媒体を再使用し、新規依存なし。

### MSI の機能と構成要素、書体の解除試験（2027-01-01）

[msiprovide](../tests/msiprovide)、[msiprovidelive](../tests/msiprovidelive)、[editreset](../tests/editreset) は自作 MIT。Ubuntu LLVM 18.1.3 で各 ISA の最終ソースから 1 回ずつ生成、CRT なし。実インポートはそれぞれ自作 DEF の 9、6、17 件と一致。公開仕様と既存の自作 PE が取得した番号のみを利用する。Windows の DLL、書体、外部の実装は取り込んでいない。既存の自作 MSI を再使用し、追加依存なし。

### 文書の上書きと復元（2027-01-01）

[filechange](../tests/filechange) と [filevisit](../tests/filevisit) は公開仕様から書いた自作 MIT。Ubuntu LLVM 18.1.3、CRT なし、各 ISA 1 回生成。両方とも KERNEL32 の実インポート 12 件が各自作 DEF と一致。比較側は自作のテストファイルだけを使い、外部からのフォント、DLL、文書の同梱はない。追加依存なし。

### 登録区分の照会（2027-01-01）

[msimanaged](../tests/msimanaged) と [msimanagedinit](../tests/msimanagedinit) は自作 MIT、Ubuntu LLVM 18.1.3、CRT なし。両ホストに同じ PE を配布する。環境の再起動で未保存の初回成果物を失ったため同じツールで再生成し、前回の記録と実インポート 10、7 件を自作 DEF と照合した。番号 214 と 215 は既存の [msiidentity](../tests/msiidentity/observed.txt) による観測値。公開 SDK の定数名だけを確認。補助 Windows では未登録の自作 ID に限り照会する。依存追加なし。

### 文書の世代と余白の計測（2027-01-01）

[streamsave](../tests/streamsave)、[streamview](../tests/streamview)、[editfontmargins](../tests/editfontmargins) は自作 MIT。Ubuntu LLVM 18.1.3、CRT なし。各 ISA で 1 回生成し、各自作 DEF と実インポートの一致を 14、10、17 件で確認した。既存の filechange は同じ PE を使用し、戻り値の記録だけを更新した。試験用の乱数は実行時にホスト側で用意。Windows の書体やファイルを取り込む処理と追加依存なし。

### ゲストの浮動小数点状態（2027-01-01）

[fpimage](../tests/fpimage) は自作 MIT。既存の Ubuntu LLVM 18.1.3 と自作 DEF、CRT なし。実インポートは両 PE とも KERNEL32 の 7 件で、宣言と照合済み。ゲスト用インラインアセンブリも自作で、公開仕様の表、SDK、外部の CPU エンジンは同梱しない。Linux 配布ランタイムへの外部リンク、第三者の生成コード、依存の追加なし。

### 実数の変換と未登録製品の出力値（2027-01-01）

[fpstack](../tests/fpstack) と [msielevated](../tests/msielevated) は自作 MIT、既存の Ubuntu LLVM 18.1.3 を使用。CRT なしの PE を各 ISA に一度ずつ作成し、実インポート 3 件と 5 件を両 ISA で DEF と照合した。x64 の比較用 x87 命令列も自作で、[単体試験](../tests/extended.h) だけに組み込む。新しい依存、第三者ソースの取込み、製品バイナリの配布はない。

### ゲストの四則演算（2027-01-01）

[fparith](../tests/fparith) は自作 MIT。Ubuntu LLVM 18.1.3 による各 ISA の CRT なし PE で、自作 DEF と実際の KERNEL32 インポート 3 件が一致した。演算、比較用命令列、試験入力も独自に記述。第三者コードと外部の算術ライブラリの追加なし。

### GDI の字形幅（2027-01-01）

[fontabc](../tests/fontabc) と [fontabcinit](../tests/fontabcinit) は自作 MIT。Ubuntu LLVM 18.1.3 で各 ISA 向けの CRT なし PE を一度ずつ生成。実インポートはそれぞれ 13、16 件で自作 DEF と一致。検査には既存の IB16 とビルド機の既存の awkを使用する。新たな書体、第三者ソース、配布依存なし。Windows からは比較用に数値だけを取得する。

### コピー進捗の通知（2027-01-01）

[copyflow](../tests/copyflow) と [copybrief](../tests/copybrief) は同じ自作 MIT の C ソースを 12,289 と 8,193 バイトの 2 設定で各 ISA につき 1 回ビルド。Ubuntu LLVM 18.1.3、CRT なし、どちらの設定でも KERNEL32 実インポート 11 件を両 ISA で自作 DEF と照合した。参照 Windows では空の一時ディレクトリ内で自作データだけを扱う。第三者コード、追加依存、Windows 資材の同梱なし。

### 再起動後のコピーの読み出し試験（2027-01-01）

copyjournal と copyreview は自作の C、宣言、DEF とそれぞれの試験 PE。既存の Ubuntu LLVM 18.1.3 で CRT なし、各 ISA 1 回。KERNEL32 の実インポートは各 12 件・8 件、両 ISA で DEF と照合。試験用の入力は Linux でビルド後に生成し保存物に同梱しない。MIT の本体と同じリポジトリ内の試験で追加の外部部品なし。

### CopyFile2（2027-01-01）

[copyevents](../tests/copyevents) は自作の MIT 試験。公開仕様から 64 ビット Windows 用の引数と通知を独自に宣言。Ubuntu LLVM 18.1.3 で CRT なし、x64 と ARM64 を各 1 回生成。KERNEL32 10 件の実インポートを両方で自作 DEF と照合。Windows 参照試験での書き込みは試験専用の一時ディレクトリだけ。新規依存や SDK の配布なし。

### ファイル作成と移動（2027-01-01）

[filehandoff](../tests/filehandoff) と [createedge](../tests/createedge) は自作 MIT。既存 Ubuntu LLVM 18.1.3 で各設定を ISA ごとに 1 回ビルド。KERNEL32 の実インポート 17 件と 8 件を両 ISA で自作 DEF と照合。CRT、追加依存、第三者バイナリなし。Windows 側で動かすのは専用の一時ディレクトリ内で通常の作成と移動を行う filehandoff のみ。

### 整数 ABC 幅の比較（2027-01-01）

[fontabc](../tests/fontabc) の検査内容を改訂し、[fontabcstock](../tests/fontabcstock) を新設。自作 MIT。既存の Ubuntu LLVM 18.1.3 で各版を各 ISA につき 1 回だけ生成し、両試験とも GDI32 と KERNEL32 計 13 インポートを実際の PE と自作 DEF で照合した。比較用の [fontabcinit](../tests/fontabcinit) の PE と自作 IB16 データは変更なし。CRT、第三者書体、新規依存なし。

### 最後のハンドルを閉じる試験（2027-01-01）

[autoremove](../tests/autoremove) と [ntretire](../tests/ntretire) は自作の C、宣言、DEF と PE（MIT）。既存 Ubuntu LLVM 18.1.3 で CRT をリンクせず各 ISA 1 回生成。前者は KERNEL32 14 件、後者は KERNEL32 と ntdll 計 9 件を実インポートと照合。参照 Windows の専用一時ディレクトリ内の自作ファイルだけを使用する。第三者コード、新規依存なし。

### 一時ファイルのプロセス間試験（2027-01-01）

temphold、temppeer、tempcheck は自作の MIT 試験。既存の Ubuntu LLVM 18.1.3 で CRT なし、各 ISA 1 回生成。KERNEL32 の実インポート 12 件、10 件、8 件を自作 DEF と照合。ホストは既存の試験ツールでデータの作成と比較を行う。追加依存なし。試験データ・保存領域は配布しない。

### コピーの異常時の比較（2027-01-01）

copyphases と copystart は自作 MIT。Ubuntu LLVM 18.1.3、CRT なし、各 ISA 1 回ビルド。KERNEL32 の実インポートは各 8 件、11 件で、両 ISA とも自作 DEF と照合した。参照環境では専用の一時ディレクトリ内の自作データのみを使用。copyevents と copybrief は既存の PE のまま、追加の外部部品なし。

### 拡張削除指定の試験（2027-01-01）

[disposefile](../tests/disposefile) は独自の MIT 試験。既存 Ubuntu LLVM 18.1.3 で CRT 不使用、各 ISA 1 回生成。KERNEL32 と ntdll の計 15 インポートを両 ISA の PE と自作 DEF で照合。参照環境では専用の一時ディレクトリ内で自作ファイルの有無と内容を確認する。新規依存なし。

### 共有中のファイル置換の試験（2027-01-01）

[renameopen](../tests/renameopen) と [publishversions](../tests/publishversions) は独自 MIT 試験。既存の Ubuntu LLVM 18.1.3 で各 ISA の PE を 1 回ずつ生成し CRT は使用しない。KERNEL32、ntdll の実インポートを両 ISA と自作 DEF で照合（順に 13、17 件）。Windows 比較用の前者は一時フォルダー内で自作データを生成・削除。後者はセッション内で既存の自作 streamview と通信。新規依存なし。

### 製品登録と未登録時の出力確認（2027-01-01）

[msimanaged](../tests/msimanaged) は自作 MIT 試験。比較後の期待値に合わせて未登録の検査を更新し、既存 Ubuntu LLVM 18.1.3 で各 ISA を 1 回生成。KERNEL32、MSI の 10 インポートを両 PE と自作 DEF で照合し、CRT は使わない。参照用の msimanagedinit と msielevated の PE は変更していない。新規依存なし。

### コピーの失敗と長さの照合（2027-01-01）

[copyphaseedge](../tests/copyphaseedge) は独自 MIT 試験。既存 Ubuntu LLVM 18.1.3、CRT 不使用、各 ISA の PE を 1 回ずつ生成。KERNEL32 の 8 インポートを両 PE と自作 DEF で照合。補助 Windows の一時フォルダーでは自作のデータだけを作成・照合・削除する。copyphases の PE は変更なし。新規依存なし。

### 長いコピーと通知間隔（2027-01-01）

[copyjournal](../tests/copyjournal) と [copyreview](../tests/copyreview) は複数の通知単位をまたぐデータに拡張し、[copystride](../tests/copystride) を追加。各自作 MIT ソースを既存 Ubuntu LLVM 18.1.3 で各 ISA 1 回生成。CRT 不使用。KERNEL32 のインポートを両 PE と自作 DEF で照合（順に 13、9、12 件）。既存の Windows 比較用 copybrief、copyevents、copystart はデータ記録のみ更新。新規依存なし。

### 名前変更の共有条件の試験（2027-01-01）

[renamepolicy](../tests/renamepolicy) は独自 MIT 試験。既存 Ubuntu LLVM 18.1.3、CRT 不使用、各 ISA で 1 回生成。自作 DEF と両 PE について KERNEL32、ntdll の計 11 インポートを照合。Windows 参照用には一時ディレクトリに 2 個の空ファイルを作成し、名前と ID を照合後に消す。既存 renameopen の PE に変更なし。新規依存なし。

### 遅いマウス入力の試験（2027-01-01）

[slowpress](../tests/slowpress) は MIT の独自 C と自作 DEF、既存の自作ヘッダー。Ubuntu LLVM 18.1.3 で CRT を使わず各 ISA で 1 回生成し、KERNEL32、USER32、GDI32 の 19 インポートを照合した。自作ランタイム内でのみ実行。製品への同梱物と外部依存の変更なし。

### 終了時の自動削除の追加試験（2027-01-01）

[closeflags](../tests/closeflags) は既存の自作ヘッダーと自作 DEF を用いる MIT の独自 C 試験。Ubuntu LLVM 18.1.3 で各 CPU 1 回生成し、CRT 不使用、KERNEL32 と ntdll の 13 インポートを照合。参照用の空ディレクトリ内で試験名 1 個を作成・削除する。新規外部依存・同梱物なし。

### 最大転送長での通知試験（2027-01-01）

[copyceiling](../tests/copyceiling) を追加し、[copyjournal](../tests/copyjournal) と [copyreview](../tests/copyreview) は停止時点と保存物を見分けるよう変更。各自作 MIT ソースから Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT なしで生成し、自作 DEF と KERNEL32 のインポート 10 / 13 / 9 個を照合。copystride の PE は変更せず両ホスト共通。外部依存と配布物の変更なし。

### サービスの記述子を検査する PE（2027-01-01）

[scdacl](../tests/scdacl) は MIT の自作 C・自作 DEF、既存の試験用ヘッダーを使用。検査する SID とアクセスマスクは自作 MSI のテストデータに由来。Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT 不使用。KERNEL32 / ADVAPI32 の 16 インポートを照合した。試験は独自 SCM 内に限定。外部依存、同梱物ともに変更なし。

### ファイル移動の共有モードを記録する PE（2027-01-01）

[movereaders](../tests/movereaders) は MIT の独自 C、DEF と既存の自作ヘッダー。Ubuntu LLVM 18.1.3 で両 ISA に各 1 回、CRT を含めず生成。KERNEL32 の 13 インポートを照合。参照側では専用の作業ディレクトリに試験用のファイル 2 個を作って削除する。既存の renamepolicy の PE、第三者依存、配布物に変更なし。

### 自動削除解除時の復元試験（2027-01-01）

[closekeep](../tests/closekeep) は MIT の自作 C・DEF と既存の自作宣言を使用。Ubuntu LLVM 18.1.3 で各 CPU に対し 1 度だけ生成し、CRT 不使用。KERNEL32 の 12 インポートを照合。独自のボリューム上で生成時点では未知の 128 バイトを受け渡す。外部依存なし。既存 closeflags は同じハッシュのまま使用。

### サービス照会経路の比較（2027-01-01）

[scsecinfo](../tests/scsecinfo) は MIT の自作 C と DEF、既存の自作試験ヘッダーを使用。Ubuntu LLVM 18.1.3 で x64 と ARM64 を各 1 回生成。CRT 不使用で KERNEL32 / ADVAPI32 の 15 インポートを照合。自作 MSI のみで使用し、配布範囲と依存に変更なし。

### 端数の丸めを検査する PE（2027-01-01）

[fpround](../tests/fpround) は MIT の自作 C、インラインアセンブリ、DEF と既存の自作出力処理。Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT 不使用。KERNEL32 の 3 インポートを照合した。x87 実命令による比較は x64 単体試験に限定。新たな依存、再配布する第三者コードはない。

### FXAM と x87 定数の比較（2027-01-01）

数値は独自計算、[比較コード](../tests/x87class.h) は MIT の自作 C とホスト x64 試験限定のインラインアセンブリ。ゲスト、依存、配布条件に変更なし。

### 同じファイルへの移動（2027-01-01）

[moveidentity](../tests/moveidentity) は MIT の自作 C・DEF と既存の自作試験ヘッダー。Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT 不使用。KERNEL32 の 12 インポートを照合した。movereaders は期待値だけを補助観測に合わせて変更。外部依存なし。

### 平方根の試験バイナリ（2027-01-01）

[fpsqrt](../tests/fpsqrt) は MIT の自作 C・アセンブリ・DEF と既存の出力ヘッダー。Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT 不使用。KERNEL32 の 3 インポートを照合。比較用 x87 コードは単体試験専用。外部依存なし。

### 表記変更の通知を読む（2027-01-01）

[movewatch](../tests/movewatch) は MIT の自作 C、DEF と既存の試験用ヘッダー。Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT なし。KERNEL32 の 15 インポートを照合した。moveidentity の PE は維持。新規の依存なし。

### 公開名の対応を調べる試験（2027-01-01）

[msiuinames](../tests/msiuinames) は既存の msimaint を基にした MIT の自作 C と DEF。Ubuntu LLVM 18.1.3 で各 ISA 1 回、CRT 不使用。KERNEL32 の 6 インポートを照合した。番号で得たアドレスは実行・出力せず、アドレスの一致から得た番号だけを出力する。配布物に外部部品の追加なし。

### 改名通知の再照合（2027-01-01）

既存の自作 fdcase、fecase、movewatch を同じ SHA-256 のまま使用。試験の実行範囲と互換環境の期待値を更新。新しい第三者依存はない。

### 外部 UI のレコード試験（2027-01-01）

[msiuirec](../tests/msiuirec) は MIT の自作 C、DEF と既存の自作 msipkg 試験媒体のみ。`tools/msiui-probe --record` で Ubuntu LLVM 18.1.3 を使い両 ISA 各 1 回ビルドし、CRT なしで KERNEL32 7 件、MSI 14 件、OLE32 2 件のインポートを照合した。製品の導入や外部コードの実行なし。既存の変換表を再利用し、配布部品に追加なし。

### MSI 導入元の試験（2027-01-01）

[msisourceinit](../tests/msisourceinit) と [msisource](../tests/msisource) は既存の自作プローブに基づく MIT の C・DEF。Ubuntu LLVM 18.1.3 と `tools/abi-probe msisourceinit msisource` で各 ISA に 1 本ずつ作成し、両 ISA のインポートが各 DEF の 7 件、8 件と一致した。CRT なし。既存の自作媒体 msiclients を再利用。外部のパッケージ、検索先、ライブラリの追加なし。

### MSI のディスク情報（2027-01-01）

[msidiskinit](../tests/msidiskinit) と [msidisk](../tests/msidisk) は自作 C、DEF（MIT）。Ubuntu LLVM 18.1.3 と `tools/abi-probe msidiskinit msidisk` で両 ISA 各 1 回、CRT なし。各 DEF と両 PE のインポートが 5 件、8 件で一致した。`tools/author-msi --disk-prompt` には既存の自作サービスのみを格納する。公表物に外部 MSI や他社の実行ファイルの追加なし。

### オフライン状態確認（2027-01-01）

ホスト側の Bash と既存の自作 [installstate](../tests/installstate/SHA256SUMS)、自作 MSI の回帰試験のみ。第三者製品や新しい依存は導入・同梱していない。

### IP 通知の試験（2027-01-01）

[ipnotify](../tests/ipnotify)、[ipjoin](../tests/ipjoin)、[ipqueued](../tests/ipqueued) は自作 C と DEF、MIT。Ubuntu LLVM 18.1.3 と `tools/abi-probe ipnotify ipjoin ipqueued` で各 ISA 1 回、CRT 不使用。各 DEF と両 PE のインポートがそれぞれ 12、12、10 件で一致した。外部のネットワークライブラリ、OS 部品の取り込みなし。

### 保存の計測（2027-01-01）

既存の自作 CRC-32 と `tests/measure.c`、[capvol](../tests/capvol/SHA256SUMS) を再利用。計測用 Bash、検査用 awk と実測記録は本プロジェクトで作成。新規依存、外部コードの取り込み、PE 再生成なし。

### ディスク情報の引数試験（2027-01-01）

[msidiskargs](../tests/msidiskargs) は自作 C と DEF、MIT。Ubuntu LLVM 18.1.3 と `tools/abi-probe msidiskargs` で両 ISA 各 1 回、CRT なし。インポート 5 件を DEF と両 PE で照合した。参照先には未登録の試験用製品コードのみを渡す。新しい外部依存なし。

### 固定幅の読み書き（2027-01-01）

既存の Ubuntu Clang 18.1.3 で自作ソースをコンパイルする。既存の組み込みコピーを再利用し、動的依存と外部の圧縮ライブラリを追加していない。両ホスト用 ELF と各最適化設定の単体試験用 ELF を監査。計測入力は `tests/mszip.c` が自作のビット列から生成する。顧客データや第三者の MSI は計測に使用していない。

### IP Helper 呼出元と通知順（2027-01-01）

[iporder](../tests/iporder) を自作し、同期通知に合わせて自作の [ipjoin](../tests/ipjoin) と [ipqueued](../tests/ipqueued) の試験コードを更新した。MIT、Ubuntu LLVM 18.1.3、`tools/abi-probe iporder ipjoin ipqueued` で各プログラムの両 ISA を各 1 回生成。CRT なし。各 DEF と両 PE のインポート 8、12、12 件を照合。`ipnotify` と MSI の試験 PE は既存のハッシュを維持。新規依存なし。

### UDP 一覧の試験（2027-01-01）

[udplist](../tests/udplist) と [udpsize](../tests/udpsize) は独自の C と DEF、MIT。Ubuntu LLVM 18.1.3 と `tools/abi-probe udplist udpsize`、両 ISA 各 1 回、CRT なし。DEF と PE のインポートはそれぞれ 15 件、4 件で一致。Windows 比較用は出力先を NULL にした `udpsize` だけで、一覧のデータを取得しない。外部依存と素材の追加なし。

### 付箋の表示試験（2027-01-01）

既存の自作 RDP クライアント試験（MIT）を変更。既存の PE、表示見本、承認済みの試験用 Node.js を使用し、第三者コード、素材、追加の配布物なし。

### 初回通知の再入試験（2027-01-01）

自作 MIT の [ipjoin](../tests/ipjoin) と [ipqueued](../tests/ipqueued) を更新し、Ubuntu LLVM 18.1.3 の `tools/abi-probe ipjoin ipqueued` で x64 と ARM64 を各 1 回生成した。両プログラムの両 ISA で CRT なし、インポート各 12 件が自作 DEF と一致。既存 iporder の PE は変更なし。追加の依存なし。

### UDP 表と共有マッピング（2027-01-01）

自作 MIT の `udplist` を Ubuntu LLVM 18.1.3 の `tools/abi-probe udplist` で各 ISA 1 回生成し、18 件のインポートと自作 DEF の一致、CRT なしを確認した。既存の `udpsize` PE は変更なし。新たな依存なし。

### 大きなサービスを伴う導入の試験（2027-01-01）

既存の自作 MIT の Bash 起動ツールと自作テストを使用した。PE、生成環境、ランタイムの依存に変更なし。私有の Tailscale 媒体とその展開物はプロジェクトにも配布物にも含めない。私有環境での試行で第三者向けの提供・再配布権は確認していない。

### Mini FAT 連続読み取り（2027-01-01）

既存の自作 C（MIT）にカーソルごとのリンク保持と 512 / 4096 バイトの自作試験を追加。公開仕様を参照し、外部実装、媒体、生成断片や依存を追加していない。

### 自作 MSI の命令枠試験（2027-01-01）

`tests/msicacheslices` は既存の自作 MSI 生成器と自作 PE、DLL（MIT）の組み合わせ。新規 GUID と両 ISA の MSI の SHA-256 を固定した。既存の PE と DLL を再利用し、第三者媒体の取り込み、再配布、依存の追加はない。

### 有限待機の期限（2027-01-01）

既存の MIT 実装で、セッション内メッセージの空きフィールドと単調時計を使用。Microsoft Learn は API の振る舞いを確認するために参照した。仲介側とワーカー側の試験は自作し、第三者コード、ヘッダー、バイナリ、依存の追加はない。

### 試験計測の信号表示（2027-01-01）

既存の自作試験用 Linux 計測器と Bash の試験を更新した。Bash はビルド・試験環境にあるものを使用し、配布物に含めない。外部コード、生成断片、依存の追加なし。

2027-01-02。期限付きポーリングの仲介、実行側の全件比較、実 fd の権限とスケジューラーの回帰試験は自作 MIT。既存の LLVM 18.1.3 を継続し、追加の外部ソース、生成コード、共有ライブラリー、バイナリ素材は使用しない。ホスト Linux の匿名共有マッピングと既存のシステムコールだけを使用する。配布物の第三者表示は従来どおり。

同日、待機形式の修正、集計診断、専用インストーラーの交替間隔、FAT番号の保持とその自作試験を追加した。すべて本体と同じMIT。MS-CFB 13.0とMicrosoft Learnは仕様確認に使用し、第三者のコード、ヘッダー、生成断片、依存の追加はない。既存のUbuntu LLVM 18.1.3を使用し、ゲストPEは再生成していない。私有のTailscale媒体と展開物は試験だけに用い、Git、配布物、CIには含めない。

同日、MSZIPの距離2・4の周期の生成、未マップ境界の自作試験と合成データの計測を変更した。自作MIT、Ubuntu LLVM 18.1.3、第三者コードと依存の追加なし。RFC 1951 v1.3は公開形式の確認に使い、文書のコードや他のデコーダーを取り込んでいない。保護された媒体の内容は性能資料にも含めない。
