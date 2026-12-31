# 導入した操作プログラムとサービスを同時に起動する

対象は自作の [操作プログラム](../tests/scquery/query.c) と [サービス](../tests/services/job.c)。MSI の 2 個のコンポーネント、登録情報、仮想ディスクを使う。Linux のサービスは登録しない。Windows 11 日本語版で配布中のアプリの導入可否はこの試験から分からない。

## 再現方法

[リポジトリのビルド環境](../README.md) で、Linux x64 と ARM64 のどちらでも同じコマンドを使う。

```sh
tools/host
tests/install-service-client
```

[自動試験](../tests/install-service-client) は 2 つの自作 MSI を作成し、[固定した SHA-256](../tests/msisvcpair/PACKAGES.sha256) と照合する。操作側とサービス側はどちらも格納前の PE とハッシュが一致することを両 CPU の読取プログラムで確認する。`tools/unit` で計測用バイナリも作成済みであれば、`tests/install-service-client --measure` で導入と起動ごとに経過時間、ピーク RSS、CPU 時間を取得できる。

以下は x64 のサービスと ARM64 の操作側を試す例。保存先は `$work` に残す。2 度目以降は最後のコマンドだけで再開できる。

```bash
set -eu
source tools/workspace-env
work=$(mktemp -d)
guid='{2EB3E6D2-0427-46C3-A71C-28F07C8BF1AB}'
scope=(--state-scope fixture/pair --package-mib 4)
state=("${scope[@]}" --state "$work/disk")
install -m400 build/msisvcpair/x86_64/Files.msi "$work/source.msi"
install -m400 tests/scquery/aarch64.exe "$work/monitor.exe"
build/inchiki "${scope[@]}" --create-state "$work/disk"
build/inchiki "${state[@]}" --assign-msi "$guid" --msi-media "$work/source.msi" \
  --install-service tests/msisetup/x86_64.exe guest/system/aarch64.exe
unlink "$work/source.msi"
build/inchiki "${state[@]}" --args IBoxTest-F64A19D5 \
  --image-dir GuestApp --peer-image-dir GuestApp \
  --boot-service-client "$guid" "$work/monitor.exe" tests/services/x86_64/job.exe
```

起動時の `D` はディスパッチャーへの接続開始、`R` は稼働の報告直前。操作プログラムの `QueryServiceStatusEx` が `IBoxTest-F64A19D5 state 4` を出力して終了すると、仲介側が停止を要求する。サービスの `P`、`S`、`X` は順に停止中、停止報告直前、ディスパッチャー終了を表す。終了後に別の照会で停止状態 1 まで確認する。再起動の単位はセッションのプロセス群。

## 何を許可するか

- 2026-12-31 確認。Windows Installer の [PackageCode](https://learn.microsoft.com/en-us/windows/win32/msi/package-codes) は MSI を識別する GUID。[ServiceInstall](https://learn.microsoft.com/en-us/windows/win32/msi/serviceinstall-table) の Component_ と [Component](https://learn.microsoft.com/en-us/windows/win32/msi/component-table) の KeyPath でサービス実行ファイルが決まる。状態の報告と照会は [SCM](https://learn.microsoft.com/en-us/windows/win32/services/service-control-manager) と [QueryServiceStatusEx](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex) に従う。今回の範囲は自動開始する独立プロセス 1 個と照会 1 個。
- 以下は当プロジェクト独自の起動制限。指定したセッションに既に導入した製品 1 件に限る。[仲介側](../src/broker.h) で PackageCode、自動開始設定、サービス登録名と実行ファイル、異なる 2 個の登録済みファイルを確認する。GUID だけでファイルの真正性は保証できないため、運用側で管理する参照 PE とそれぞれ全バイトを照合する。
- [受け渡し](../src/disk.h) は該当するプロセス番号と対応する承認済みファイルに限定する。起動前の確認に加えて転送時も読み直した部分を照合する。操作側は通常のボリューム用実行ファイルのサイズ上限に従う。パッケージ内の別 DLL、追加のプロセス、自動選択したターゲットは許可しない。通常の `--application-child` はサービスを登録した製品で引き続き拒否する。
- スコープとファイルの照合試験は顧客間の隔離全体を保証しない。ベアメタル、Kubernetes 上の顧客間の隔離、日本語 Windows 11 との一致は未検証。

## 日本語の操作画面とバックグラウンドサービス

`tools/host && tools/unit && tests/install-service-panel` を実行すると、自作の [サービス](../tests/scbeacon/client.c) と [操作画面](../tests/scpanel/client.c) を [共通の試験用 MSI](../tests/msipanel/PACKAGES.sha256) から導入する。サービスが x64 なら画面側は ARM64。サービスが ARM64 なら画面側は x64。最初のデスクトップ表示、1 回目の応答、詳細表示、2 回目の応答は `build/service-desktop/*.ppm` に保存する。ファイル名の CPU はサービス側を示す。

- F5 または Enter で自動リセットのイベントを通知し、サービスが返す別のイベントを待つ。一度の応答で一度だけ回数を増やす。2 秒で応答が届かなければ失敗を表示し、後着の通知を次の要求に使わない。
- F2 でサービスの種類、停止要求の受け付け、終了コードを確認する。マウスでのボタン操作にも対応する。切断中は両プロセスを残し、再接続時に直前の画面を比較する。Esc で操作側を終了し、仲介側からサービスに停止を通知する。再起動で応答回数は 0 に戻る。
- [自動試験の引数](../tests/install-service-panel) と同様、`build/seat --workspace` の `serve` に `--boot-service-client GUID` を渡す。単体起動は `build/inchiki` の `--boot-service-client GUID --workspace monitor.exe job.exe` を使用する。サービスには表示、クリップボード、キー入力、ファイルの一般操作、外部ネットワーク、別プロセス起動を許可しない。待機を含む許可操作を [仲介側の単体試験](../tests/boundary.c) で確認する。文字出力を行うコンソール用のサービスはこのモードでは拒否する。

## RDP からの操作

| 配布物での新規起動 | Windows からの指定 | サービス | 操作画面 |
|---|---|---|---|
| `tools/rdp-start new panel` | `-Desktop panel` | x64 | ARM64 |
| `tools/rdp-start new panelarm` | `-Desktop panelarm` | ARM64 | x64 |

[Linux 側の準備](../deploy/rdp-linux.md) と [接続手順](../deploy/rdp-windows.txt) に従う。両方の Linux ホストで共通のコマンドを使う。ソースから起動する場合は `tools/host`、`tools/unit`、`tools/author-msi --service-panel` と検証済みの Node.js の準備後に `tools/rdp-notes new panel` または `tools/rdp-notes new panelarm`。保存領域は個別に作る。接続情報や秘密鍵を検証記録には残さない。

自動試験は `tests/rdp-check`。F5、再接続、詳細と応答ボタンの順に [同じ画面のハッシュ](../tests/msipanel/frames.sha256) を比較する。再起動後は F2 と Enter も照合する。各終了後、読み取り専用で別の自作 PE に状態を問い合わせ、停止済みの 1 と保存領域のハッシュを検査する。実際の RDP クライアントからの接続と日本語版 Windows 11 上の比較は別に確認が必要。

### 応答までの時間を測る

`tests/rdp-check` が通った環境で実行する。各設定で 1、2 セッションを順に測る。

```bash
set -eo pipefail
for name in panel panelarm; do
    tools/rdp-profile "--$name" | tee "build/$name-profile.tsv"
    tests/rdp-records "--$name"
done
```

- 起動には保存領域作成、自作 MSI 導入、操作側とサービス起動、TLS 接続、最初の画面取得が含まれる。
- 予備操作の後に接続中のアイドル、各画面で F5 を 32 回押す間、切断中のアイドル、再接続を計測する。応答時間は試験クライアントが入力を送り始めてから、回数の数字と残りの画素をすべて照合し終えるまで。2 セッション同時なら 64 回の分布になる。回数をずらして開始し、再接続時にも各画面に対応する最終回数を確認する。
- `cpu_ticks / hz` がプロセス群の CPU 秒。短いアイドルで計測単位未満の処理を判別できない。RSS は同一時点の合計で共有分を重複して数え得る。PSS が得られなければ空欄。試験クライアント、インターネットや SSH での伝送は含めない。
