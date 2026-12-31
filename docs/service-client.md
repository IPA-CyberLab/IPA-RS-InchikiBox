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
