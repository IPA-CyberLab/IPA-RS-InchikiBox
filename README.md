# IPA-RS-InchikiBox

Linux上でWindows PE32+の一部を実行するMITライセンスの実験です。AMD64とAArch64の命令を自作のインタープリターで実行し、Windowsの入出力要求を別プロセスで仲介します。

**現在の実行対象はこのリポジトリの無害な試験PEだけです。** 顧客アプリや不明なバイナリを投入しないでください。デスクトップ、完全なWindows互換性、マルチテナント隔離は未達です。

[実測と合否](docs/results.md) · [設計・一次資料](docs/design.md) · [依存と配布](docs/licenses.md) · [OCIとKubernetes](docs/deploy.md)

## 最短の再現手順

Ubuntu 24.04のx86-64またはAArch64を使います。ビルド機には同ディストリビューションの `clang-18`、`lld-18`、`llvm-18` と関連ライブラリの版 `1:18.1.3-1ubuntu1` が必要です。Git、Bash、GNUの基本コマンドも使用します。変更前に[依存台帳](docs/licenses.md)を確認してください。rootや特権コンテナは不要です。

```bash
export PATH=/usr/lib/llvm-18/bin:$PATH
tools/check
```

このコマンドはソース、ライセンスとELF、命令とハンドルの単体試験、両ゲスト、破損データ、IPC、DLL、並行利用、OCI生成を検査します。ネットワーク接続は不要です。CLI単体なら以下で再現できます。正常でもゲストの終了値が非ゼロになるため、シェルの `errexit` に注意してください。

```bash
tools/host
(cd tests/pe && sha256sum -c SHA256SUMS)
rc=0
printf ABC | build/inchiki tests/pe/aarch64-Oz.exe || rc=$?
printf '\nexit=%s\n' "$rc"    # stdout は 198、終了値も 198
rc=0
printf zzzz | build/inchiki tests/pe/x86_64-O0.exe || rc=$?
printf '\nexit=%s\n' "$rc"    # stdout は 488、終了値は 237
rc=0
build/inchiki tests/dll/aarch64/client.exe tests/dll/aarch64/math.dll || rc=$?
printf 'exit=%s\n' "$rc"      # 98
```

`build/inchiki` はこのマシン用の静的ELFへのリンクです。引数はEXEと、必要なら明示したDLL 1本です。CPU選択はPEヘッダーのMachineで行います。外部サービスへの転送やゲストの再コンパイルはありません。

### セル別の実行

各Linuxマシンで `tools/host && tools/unit` の後、該当する行の2コマンドを実行します。第1引数が実行環境と違う場合は停止します。共通のPEは [tests/pe](tests/pe) から変更せずに渡します。

| Linux | AMD64 PE | ARM64 PE |
|---|---|---|
| x86-64 | `tools/cell x86_64 x86_64` | `tools/cell x86_64 aarch64` |
| AArch64 | `tools/cell aarch64 x86_64` | `tools/cell aarch64 aarch64` |

TSVを標準出力に書きます。`tools/check` はこれを `build/{x86_64,aarch64}.tsv` に保存します。入力の16進列を再生する例です。

```bash
input_hex=414243
printf '%b' "$(sed 's/../\\x&/g' <<<"$input_hex")" | build/inchiki tests/pe/x86_64-Oz.exe
```

### ゲストの生成元と参照試験

- 配布用の生成担当機1台に限り、空のビルド先で `tools/guests`、`tools/dll`、`tools/file-probe` を各1回実行します。ソースは [sum.c](tests/sum.c)、[DLLとクライアント](tests/dll)、[ファイル試験](tests/file) です。生成先は `build/pe`、`build/dll`、`build/file` で、固定したSHA-256と照合します。生成済みの試験PEはGit管理下にあり、各セルの試験とCIでは再生成しません。
- `-ffreestanding -nostdinc`、`/nodefaultlib`、明示したエントリ、タイムスタンプ0を使用。自作の [定義ファイル](tests/kernel32.def) からリンク専用のインポートライブラリを一時生成します。Windows SDK、CRT、純正DLLのコピーは不要です。
- 正規の比較専用Windowsで、対応CPU上のPowerShell 7から `./tests/reference.ps1` を実行します。使い捨て環境でのプログラム別遮断規則の作成権限が必要です。設定に失敗したら停止し、作成した規則だけを後処理で削除します。GitHub ActionsではLinuxと分離したpush時の2ジョブです。
- 外部接続を使うのはソース取得や完了済みログの収集などの管理作業です。例として `gh run view 51896373353 --log | tools/compare build/report` で共通入力の結果を照合できます。ログの保持期間後も [保存済みTSV](docs/results.md) で確認できます。
