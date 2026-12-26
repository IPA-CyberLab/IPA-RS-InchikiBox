# 検証記録

2026-12-26 UTC、[dcaaf30](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/dcaaf30e4c8bc9dbceb3141e8f89bea59209a480)、[実行ログ](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51895193350)。対象Windowsの特定ビルドは未指定です。試験機の版を互換目標とみなしていません。

## 実行範囲

| 実行環境 | AMD64 PE | ARM64 PE |
|---|---|---|
| 物理x86-64 Linux、Kubernetes | 未検証 | 未検証 |
| 物理ARM64 Linux、Kubernetes | 未検証 | 未検証 |
| 手元のLinux 4.19.0-gvisor、x86-64、GenuineIntel family 6 model 85 | 44/44 | 44/44 |
| GitHub Ubuntu 24.04 x86-64 VM、Xeon 6975P-C | 44/44 | 44/44 |
| GitHub Ubuntu 24.04 ARM64 VM、implementer 0x41 part 0xd49 | 44/44 | 44/44 |
| 参照 Windows Server 2025 Datacenter 10.0.26100 x64、EPYC 7763 | 26/26 | 対象外 |
| 参照 Windows 11 Enterprise 10.0.26200 ARM64、Cobalt 100 | 対象外 | 26/26 |

CPUはOSが公開した値です。ベアメタルへのアクセスはなく、物理CPUの同一性は証明できません。Linuxは全セルでホスト向けELFがその場で解釈実行。Windowsは同一ISAのPEを直接起動しました。Linuxの動作経路にWindowsは入りません。クロスビルドは各Linux環境から両アーキテクチャの静的ELFとOCIを生成する試験で、実行件数に含めません。

- [手元88件](local.tsv)・[Linux CI 176件](linux.tsv)・[Windows 52件](windows.tsv)。入力、ハッシュ、コミット、出力、終了値、時間を1実行1行で保存しました。時刻とCPUは各ランナーの報告値です。手順は [README](../README.md) にあります。
- 各PEに共通13入力と各Linuxセルの生成時未知入力9件。後者はビルド済みPEの検証後に乱数を生成します。共通分は `tools/compare` で同じSHA-256と入力に対する標準出力と終了値を照合し、LinuxとWindowsの104組が一致しました。固定例は改行なしで `ABC → 198 / 198`、`zzzz → 488 / 237`。NUL、0xffの128連続、16バイト境界を含みます。
- [SHA-256一覧](../tests/pe/SHA256SUMS) は各列で共通です。[DLL試験](../tests/dll/SHA256SUMS) は別集計です。ホスト用検査器は実行コードから独立し、合計はゲストが命令で計算します。通常の試験はパイプに書き終えて閉じます。分割書込みも試しますが、スケジューラによる合流はあり得ます。
- Linuxでは両プロセスのseccomp設定と拒否検査の完了後にPEを解析します。WindowsではWindows Firewallの有効状態と個別遮断規則を確認してから開始します。いずれもネットワーク機器による独立したパケット監査は未実施です。

## 性能

`ABC`、`-Oz` 各1回。CLI全体の経過時間で、デスクトップの応答遅延ではありません。

| Linux環境 | ゲスト | 経過 ms | ピークRSS KiB |
|---|---|---:|---:|
| 手元 x86-64 | x64 | 18.051 | 2648 |
| 手元 x86-64 | ARM64 | 19.840 | 2652 |
| CI x86-64 | x64 | 0.383 | |
| CI x86-64 | ARM64 | 0.444 | |
| CI ARM64 | x64 | 0.681 | |
| CI ARM64 | ARM64 | 0.679 | |

[測定器](../tests/measure.c) はCLIの生成前からwait4完了までのCLOCK_MONOTONICと、rusageのユーザー＋システムCPU時間、ru_maxrssを取得します。RSSはプロセス木の同時合算値ではありません。CIのRSSが0報告の行と取得不能なWindowsピーク値は空欄です。Windowsの時間はProcess.Start前からWaitForExit後までで、Linuxとの差を性能優劣とは解釈できません。

手元88件の平均ピークRSSは[変更前](baseline.tsv)の9255 KiBから3080 KiBに減りました。実行ごとに必要な入力サイズとモジュール数に合わせて非実行領域を確保しています。平均経過時間は17.13 msから18.09 ms。未知入力やホスト負荷が異なるため、速度の改善は主張しません。両ホストのデスクトップ待機中・操作中・切断中・複数セッション時のCPU、常駐メモリ、応答遅延は未測定です。

## 合否を分ける項目

| 項目 | 確認範囲 | 残る確認 |
|---|---|---|
| 起動 | 自作コンソールと同一ISAの自作DLL、戻り値98 | 一般アプリ、インストーラー、サービス、GUI |
| 操作 | 同期バイト列、標準出力と終了 | キーボード、描画、IME、クリップボード、リモート |
| 保存と再読込 | ホストが標準出力を保存し、新プロセスの標準入力へ渡して153を確認 | ゲストのファイルAPI、共有モード、永続ストレージ |
| 再起動 | 独立CLIを再生成 | セッション復元、切断・再接続、再起動後の状態 |
| 同時利用 | x64とARM64をパイプで両方向接続し198→162、8並列の独立I/O | 同一デスクトップ、名前付きIPCと同時更新 |
| 顧客間の隔離 | フィルタ拒否、外部FD、命令上限、ゲストのsyscall/SVC拒否 | 顧客別Pod、ボリューム・ネットワーク・IPC・共有メモリ・カーネル境界の実地検証 |

壊れたヘッダー、セクション、IAT、再配置、未知API、異種DLL、ARM64EC/X、未対応SIMD・アトミック、ゼロ除算等は[拒否試験](../tests/negative)と[相互運用試験](../tests/interop)で検査します。命令単体ではCBZ/CBNZ、レジスターADD、更新付きSTR、算術フラグ、ページ境界、ハンドル失効を検査します。未対応命令の拒否は命令の互換性を示しません。
