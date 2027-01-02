# OCI・Kubernetes試験手順

2027-01-02、変更のない `f331387305c861e0ae5588ee80d7f1590feed36b` のツリーで `tools/oci` を実行した。実行本体のコードは `5f882033` と同じ。amd64 / arm64の通常版インデックスは `b79b134a6a684a32354d8e23b9466ce9b26ab5fe0d700dfc5db5b2e88570c64b`、試験版は `75e64a42a6424285b5ed9d885e855e42218a58ffcc6854286618c63bc3e7caa7`。両レイアウトのblob、tarの収録順、両ELFとMIT・第三者表示・OFLの全バイトを検査した。[成果物のハッシュ](oci-f3313873.tsv) を保持する。PEはイメージに含めず、同一の共通成果物をConfigMapから渡す。

同じx86-64環境で `tests/pod-matrix` と `tests/pod-desktop` の全項目が通過した。前者は実際にイメージに入れるホスト用試験器からx64 / ARM64各88件を実行し、マニフェスト、ホスト不一致、PEの取り違え、計測の破損を検査。後者は両ISAの同時表示、導入、保存と再起動、削除後の日本語文書、複数画面のクリップボード・ファイル・通知・HTTP拒否、逆順の再起動をローカルで確認した。これはPodの起動、CNI / CSI、顧客間隔離の実クラスタ試験ではない。AArch64 ELFはこの環境では実行していない。

`5f882033` のLinux両CPUのCIでも、通常版のインデックスは上記 `b79b134a…` と一致した。これにより手元と両CIの計3環境で通常版の全内容が一致する。試験器はコミットを埋め込むため、記録のみのコミットが異なる試験版インデックスとは同一と主張しない。CIも実クラスタでの配置試験には含めない。

[OCI Image Layout 1.1.0](https://github.com/opencontainers/image-spec/blob/v1.1.0/image-layout.md) を `tools/oci` で `build/oci` に生成する。amd64とarm64は各1レイヤー。inchiki と表示試験用の seat、fonts ディレクトリに IB16.ibf と OFL.txt を収録。ホストのLLVMだけを起動し、異種ELFをビルド時に実行しない。CIではbinfmt_miscが確認できない、またはQEMU等・ELFの有効なハンドラーを検出したら失敗する。手元のgVisorでは登録表が見えず、実行ELF、uname、CPU情報、プロセスマップによる部分確認に限る。

1d0df0b で両 Linux CI の index.json は `1c45c0930a8555b163c7fd08c64a62828e6836fafbc2c49f271b2a670a077593`、手元は `34bbd4dfe7c93fd6563d90aec7de9481847ce9f7ea32c8c061f70c6c7081113a` だった。手元の同一レイヤーからファイルを取り出し、fonts 内を名前順に固め直すと両 CPU とも CI レイヤーと一致した。そのため tar の順序を固定し、配布ファイルを展開して順序と内容を照合する検査を加えた。レジストリへの送信、クラスタへの適用は行っていない。レジストリで変換された場合は実際のインデックスダイジェストと各レイヤーを再確認する。

b2c104d3 では手元と両 CI の `index.json` の SHA-256 が `568e9d31cf588aded31da8dc6ac3f8d562639660a1de15807a5f4e26a650bc05` で一致した。試験版は `45163535174f37c753314f98b361a455e5ab359a03f0e6c4088757e35d33d0c0` だった。

## 専用の試験用イメージ

`tools/oci` は `build/oci-probe` も生成する。通常版に試験器 `/probe` だけを追加し、これをエントリーポイントとする。両 CPU で同じソースのコミット、既知入力、期待する PE の SHA-256 を組み込む。コミットごとにダイジェストが変わる。提出用には必ず変更のない作業ツリーでビルドする。PE 自体は両イメージに含めない。

各 Pod は [nodeSelector](https://kubernetes.io/docs/concepts/scheduling-eviction/assign-pod-node/) と実際の uname、ビルド時の CPU、ELF の Machine を照合する。読み取り専用の [immutable ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/) の 4 設定をすべて検査してから、同じ inode を `/proc/self/fd` から開く。各回は個別のパイプに 1〜128 バイトを書いて閉じ、標準 CLI を起動する。各設定で共通 13 件と [getrandom](https://man7.org/linux/man-pages/man2/getrandom.2.html) で生成した 9 件を検査する。時計は開始直前から [wait4](https://man7.org/linux/man-pages/man2/wait4.2.html) まで、CPU とピーク RSS はその rusage。RSS が 0 なら欠測として空欄にする。CPU 情報は取得できた項目のみ先頭に記す。

### 単独プロセスとして試験

Kubernetes v1.38 の core/v1、networking.k8s.io/v1 を参照。専用の空の名前空間と許可された実機だけで行う。`deploy/deny.yaml` はその名前空間の**全 Pod**に適用する。既存の許可ルールがなく [NetworkPolicy](https://kubernetes.io/docs/concepts/services-networking/network-policies/) を実施できる CNI が前提。許可ルールは加算される。ホスト側の通信や適用遅延も考慮し、外向き通信を独立に遮断した上で、先に別の無害な診断 Pod で双方向の拒否を確認する。[Restricted 相当](https://kubernetes.io/docs/concepts/security/pod-security-standards/) の設定を維持する。RuntimeDefault が追加 seccomp や必要な syscall を許可しない環境では停止し、特権化しない。

```bash
set -euo pipefail
: "${NS:?}" "${REPOSITORY:?}"  # 例 registry.example.org/team/inchiki-probe
test -z "$(git status --porcelain)"
tools/check
IMAGE=$REPOSITORY@sha256:$(sha256sum build/oci-probe/index.json | cut -d' ' -f1)
# 管理側で試験用 OCI を登録しダイジェストを再確認してから実施
kubectl -n "$NS" create -f deploy/deny.yaml
tools/cluster-plan fixtures | kubectl -n "$NS" create -f -
```

通信拒否、物理 CPU・ノードの資産情報、binfmt_misc、CRI とホスト ELF の対応を管理側で確認する。CPU ラベルは試験機の固定用。Pod には判定権限を付与しない。次の内側のループはセル単位でも実行できる。Pod の終了は [kubectl wait](https://kubernetes.io/docs/reference/kubectl/generated/kubectl_wait/) で確認する。

```bash
mkdir -p build/cluster
for host in x86_64 aarch64; do
  for guest in x86_64 aarch64; do
    prefix=build/cluster/$host-$guest
    tools/cluster-plan "$IMAGE" "$host" "$guest" >"$prefix.yaml"
    pod=$(kubectl -n "$NS" create -f "$prefix.yaml" -o name)
    kubectl -n "$NS" wait --for=jsonpath='{.status.phase}'=Succeeded "$pod" --timeout=150s
    kubectl -n "$NS" get "$pod" -o json >"$prefix.json"
    kubectl -n "$NS" logs "$pod" >"$prefix.tsv"
    tools/verify-records --cell "$host" "$guest" "$prefix.tsv"
  done
done
```

正常な試験器は 88 件の検査完了で終了値 0。各試験 PE の実際の終了値は TSV の rc 列にある。Failed になった場合は当該 Pod の logs、JSON と events を保全する。記録はコミットと実機台帳に結び付け、個人情報やクラスタの内部情報を公開しない。イメージの登録、クラスタへの適用、実機の確認は未実施。`tests/pod-matrix` はローカルと Linux CI で同じ ELF、入力、マニフェスト生成、異常時の拒否を検査する。

## 専用CRIの場合

[RuntimeClass](https://kubernetes.io/docs/concepts/containers/runtime-class/) はノードに登録したCRIハンドラーを選択する。ここでのELFはコンテナのエントリーポイントで、CRIハンドラーは未実装。登録していないruntimeClassNameは付けない。顧客運用前には顧客別ID、ストレージ、共有メモリ、PID上限、監査、終了時消去とリソース会計を両ホストで検証する。

[8e167b7 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51930352460) では、両 Linux ランナーでホストごとに計 88 件、手元でも 88 件の試験器実行が通った。通常版の index は 3b6c251 と同じで、試験版は 3 環境とも `ce7934769147e3957b61c3bd804278106febf90c49da9d31f209983369f0934a`。いずれもコンテナに入れる ELF を直接起動した記録である。

## 同じ Pod で 2 種類の PE を操作する

Kubernetes v1.38 の core/v1 向けに [tools/desktop-plan](../tools/desktop-plan) と [Pod のテンプレート](../deploy/desktop.yaml) を追加した。`tools/check` の通常版 OCI に入る `/seat` と `/inchiki` を使う。1 Pod が試験用の 1 セッションで、左 x64 と右 ARM64 がそれぞれ顧客内の別プロセスになる。両方の PE とも読み取り専用の [immutable ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/#immutable-configmaps) から渡す。配布するイメージには PE を組み込まない。

前節と同じく許可された専用名前空間、外部の遮断、CNI と `deploy/deny.yaml` の適用を先に確認する。実行用 Pod は [ユーザー名前空間](https://kubernetes.io/docs/tasks/configure-pod-container/user-namespaces/) を有効化する。対応する Linux、ファイルシステムと CRI を選ぶ。管理者以外に Pod・ConfigMap・PVC の作成や置換、[exec](https://kubernetes.io/docs/reference/kubectl/generated/kubectl_exec/) の権限を渡さない。顧客 ID と管理用識別子の対応付けや認証は外部の未実装課題である。

以下は管理端末からの試験手順。`NS` に専用の名前空間、`REPOSITORY` に通常版 OCI の登録先、`SESSION` に小文字英数字とハイフンのセッション識別子を設定する。登録時にダイジェストが変わったイメージでは停止する。実機試験では `MACHINE=x86_64` または `MACHINE=aarch64` を使う。`any` はアーキテクチャの指定を外す。どれも両方の PE を実行する。

```bash
set -euo pipefail
: "${NS:?}" "${REPOSITORY:?}" "${SESSION:?}" "${MACHINE:?}"
IMAGE=$REPOSITORY@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
tools/desktop-plan fixtures >build/folio-config.yaml
map=$(kubectl -n "$NS" create -f build/folio-config.yaml -o name)
for guest in x86_64 aarch64; do
    kubectl -n "$NS" get "$map" -o "jsonpath={.binaryData.$guest\\.exe}" |
        base64 -d | cmp - "tests/folio/$guest.exe"
done
tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" ephemeral >build/desktop.yaml
kubectl -n "$NS" create --dry-run=server -f build/desktop.yaml
pod=$(kubectl -n "$NS" create -f build/desktop.yaml -o name)
kubectl -n "$NS" wait --for=condition=Ready "$pod" --timeout=120s
kubectl -n "$NS" exec -i "$pod" -c runtime -- /seat --wide terminal /exchange/private
kubectl -n "$NS" exec "$pod" -c runtime -- /seat --wide snapshot /exchange/private >build/session.ppm
```

`0:東京の予定` で左に入力し、別の行で `0@` を送ると保存する。`q` だけで接続を閉じられる。再接続には同じ exec を使う。両ペインを閉じるには保存後に `0!` と `1!` を送る。標準入出力に TTY を割り当てない。毎回の実行ファイルのハッシュを照合し、同じ ConfigMap を再使用するときは作成を省略する。ソケットは同一 UID の 1 クライアント専用。[起動プローブ](https://kubernetes.io/docs/tasks/configure-pod-container/configure-liveness-readiness-startup-probes/) は最初の完全な P6 フレームを検査する。片側の描画完了前のフレームもあり、業務アプリの準備完了を保証しない。Pod の絶対期限は起動準備を含めて 900 秒。

### 保存と再開

- `ephemeral` は書類とソケットに別々の [emptyDir](https://kubernetes.io/docs/concepts/storage/volumes/#emptydir) を使う。Pod がなくなるとデータが消える。
- 継続試験は [ReadWriteOncePod](https://kubernetes.io/docs/concepts/storage/persistent-volumes/#access-modes) を実施する検証済み CSI を選び、`tools/desktop-plan claim "$SESSION" "$STORAGECLASS"` から専用 PVC を初回のみ作る。この例の容量要求は 1 GiB。既存の別顧客のボリュームを割り当てない。はじめに `ephemeral` を `new` に置き換えて Pod を作成する。初期化は排他的な新規作成だけを許可する。
- 正常終了後に管理者が旧 Pod の削除とアンマウントを確認し、同じ名前空間・セッション識別子で `resume` を選ぶ。状態初期化用の [init container](https://kubernetes.io/docs/concepts/workloads/pods/init-containers/) を除き、既存のファイルだけを開く。ソケット用ディレクトリは各 Pod で新しいものを使う。リポジトリのツールに削除処理はない。
- [fsGroupChangePolicy](https://kubernetes.io/docs/tasks/configure-pod-container/security-context/#configure-volume-permission-and-ownership-change-policy-for-pods) は OnRootMismatch。ドライバー側で権限を決める場合もある。状態ファイルは所有者 65532、0600、リンク 1 本、排他ロック、長さと内容の検査に失敗すれば停止する。`seat prepare` は新しい専用ディレクトリを [mkdirat](https://man7.org/linux/man-pages/man2/mkdir.2.html) で作り、親からの setgid 継承を [fchmod](https://man7.org/linux/man-pages/man2/fchmod.2.html) で除いて 0700 を確認する。既存のパスを変更しない。

[tests/pod-desktop](../tests/pod-desktop) は手元で 3 種類の CPU 指定と 3 種類の保存指定を検査する。PE を ConfigMap から復元して元ファイルと比較し、同時に 2 つの表示仲介を起動して文書の保存、他方のボリュームが空のままであること、終了後の状態ファイルの再使用を確かめる。YAML のサーバー側検証、スケジューリング、CNI、CSI、認証、実機上の顧客間隔離は未検証。

`seat export` を使って [管理端末からブラウザーで操作する手順](remote.md#2-本のパイプで離れた表示仲介につなぐ) もある。Pod に受信用 TCP ポートは追加しない。

### インストール済みの文机を起動する

2026-12-26、上記と同じ core/v1 の [初期化順序](https://kubernetes.io/docs/concepts/workloads/pods/init-containers/) と [変更不可の ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/#immutable-configmaps) を使う。先に上の手順で両方の PE を含む `fixtures` を登録して全バイトを確認する。以下は新規 PVC を用意したとき、Pod 作成前の生成手順。`SETUP` は初期化用の Windows PE の種類で、ホストの CPU とは独立に選ぶ。

```bash
SETUP=x86_64
tools/desktop-plan package "$SETUP" >build/setup-config.yaml
pkg=$(kubectl -n "$NS" create -f build/setup-config.yaml -o name)
kubectl -n "$NS" get "$pkg" -o 'jsonpath={.binaryData.setup\.exe}' |
    base64 -d | cmp - "tests/package/$SETUP.exe"
tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" new "setup-$SETUP" >build/desktop.yaml
kubectl -n "$NS" create --dry-run=server -f build/desktop.yaml
```

- `SETUP=aarch64` も両ホストで指定できる。新規起動用の Pod はソケット、保存先、インストールの順で初期化する。セットアップ用 ConfigMap は 3 番目のコンテナだけに読み取り専用で渡す。インストーラーは文机の両 PE を内蔵している。実行コンテナは別管理の承認用 PE を参照し、両ファイルが揃わない限り起動しない。
- 保存なしの試験は `new` を `ephemeral` に変える。PVC の試験を終え、既存の保存先を再開するときは `tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" resume installed` を使う。作成・セットアップの再実行は行わない。初期化中に中断した PVC の自動復旧は未対応。
- [ローカル試験](../tests/pod-desktop) は生成した設定から PE を復元し、両セットアップごとに初回起動、保存、再起動、アプリ削除後の日本語文書を確認する。実クラスタでの入場制御、初期化コンテナ再試行、永続ボリューム、CNI とユーザー名前空間の有効性は未検証。

### 可動ウィンドウの Pod を生成する

同じ通常版 OCI と制約を使い、`panels` の 2 本を別の変更不可 ConfigMap に格納する。保存先を作成、再開する場合は上の `new`、`resume` と同じ指定を使う。可動版は直接起動のみで、固定配置用インストーラーとは併用できない。

```bash
tools/desktop-plan fixtures panels >build/panels-config.yaml
map=$(kubectl -n "$NS" create -f build/panels-config.yaml -o name)
for guest in x86_64 aarch64; do
    kubectl -n "$NS" get "$map" -o "jsonpath={.binaryData.$guest\\.exe}" |
        base64 -d | cmp - "tests/panels/$guest.exe"
done
tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" ephemeral panels >build/desktop.yaml
kubectl -n "$NS" create --dry-run=server -f build/desktop.yaml
```

Pod 作成後は [遠隔操作手順](remote.md#2-本のパイプで離れた表示仲介につなぐ) の `--wide` をすべて `--workspace` に置き換える。[試験](../tests/pod-desktop) は 9 通りの Pod 定義を固定配置用と比較し、ConfigMap 名と画面モードだけが変わることを確認する。実クラスタは未検証。

### 候補表示を含む可動ウィンドウ

`tools/desktop-plan fixtures choices` と `tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" ephemeral choices` を組み合わせる。[共通 PE](../tests/choices/SHA256SUMS) の入った変更不可の ConfigMap を使い、両 CPU とも同じファイルで起動する。前述の作成手順中の `panels` をすべて `choices` に変更し、照合先を `tests/choices` とする。`new` と `resume` でも同じ指定が可能。試験用インストーラーはこの組に対応していない。[操作例](remote.md#文節ごとに変換候補を選ぶ) と同じく管理端末は `--workspace` で接続する。実クラスタは未検証。

### 注文票、ことづて、配送手配と絵工房

2026-12-27、上記と同じ Kubernetes v1.38 core/v1 と [変更不可の ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/#immutable-configmaps) を使用。`APP=form` が注文票、`APP=postcard` がことづて、`APP=dispatch` が [配送手配](remote.md#配送手配で一覧から選ぶ)、`APP=stamp` が [絵工房](remote.md#絵工房で小さな-bmp-を作る)。いずれも両 ISA の PE を同じ ConfigMap で渡す。各セッションに一意な `SESSION` と専用の保存先を割り当て、`--workspace` で接続する。

```bash
APP=form
tools/desktop-plan fixtures "$APP" >"build/$APP-config.yaml"
tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" ephemeral "$APP" >"build/$APP-pod.yaml"
```

[ローカル試験](../tests/pod-desktop) では 4 アプリ × 3 通りの CPU 指定 × 3 通りの保存指定で、従来の Pod と同じ隔離設定を照合する。ConfigMap から復元したファイルを原本と比較し、ことづてで日本語の変換と確定、[注文票](results.md#注文票を別セッションで同時使用)、[配送手配](results.md#配送先を別セッションで同時に選択)、[絵工房](results.md#絵工房) で各 2 セッションの同時試験を行った。保存後の再開には `ephemeral` の位置に、新規の専用 PVC と `new`、次回は同じセッションの PVC と `resume` を指定する。クラスタへの投入は未実施。

### DLL と仕分け箱を同じボリュームで使う

Kubernetes v1.38、core/v1、2026-12-27 確認。[ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/)、[初期化コンテナ](https://kubernetes.io/docs/concepts/workloads/pods/init-containers/)、[Pod の実行制限](https://kubernetes.io/docs/concepts/security/pod-security-standards/) を参照。上記と同じ `IMAGE`、`MACHINE`、`SESSION` と新規の専用 PVC を使う。`SETUP` は `x86_64` または `aarch64`。新規と再開の Pod は同時に作らない。

```bash
tools/desktop-plan fixtures tray >build/tray-config.yaml
SETUP=x86_64
tools/desktop-plan tray-package "$SETUP" >build/tray-package.yaml
tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" new "tray-setup-$SETUP" >build/tray-pod.yaml
tools/desktop-plan "$IMAGE" "$MACHINE" "$SESSION" resume tray-installed >build/tray-resume.yaml
```

- 変更不可の ConfigMap を照合用 4 ファイルとセットアップ用に分ける。`items` で `x86_64.dll` と `aarch64.dll` をそれぞれ `x86_64/IBCatalog.dll` と `aarch64/IBCatalog.dll` として読み取り専用で配置する。実行中のセッションで ConfigMap を差し替えない。
- 初回は初期化コンテナが指定のセットアップから反対の ISA の子を起動する。ゲストの組み合わせはノードの CPU に依存しない。使い切りの試験は `new` を `ephemeral` に変更する。
- 再開時には同じ ReadWriteOncePod の保存先を使い、ソケット用のディレクトリだけを準備する。セットアップは不要。両方のアプリを保存先から起動するため、初回と同じ照合用 ConfigMap が必要になる。

[試験](../tests/pod-tray) は `tools/host && tools/unit && tools/oci && tests/pod-tray` で実行する。生成した初回・再開コマンドのパスをローカルの一時ディレクトリに置き換え、実行ファイルと文書を検査する。クラスタの admission、ストレージ、ネットワーク制御の動作は未検証。

### 共有書庫の試験用 Pod 定義

`tools/desktop-plan fixtures shelf` で同じ ConfigMap に両 CPU 用の PE を入れる。専用の試験用名前空間とボリュームで `tools/desktop-plan "$image" any shelf-001 new shelf` を使用し、再起動時には `new` を `resume` にする。単独プロセス版の設定で、CPU を固定しない。`tests/pod-desktop` は ConfigMap から復元した 2 本のバイト列を照合し、それらを使って同時操作を検査する。このローカル検査ではクラスターに接続しない。

### 仕事の流れを 4 プロセスで起動する

```bash
tools/desktop-plan fixtures kanban >build/kanban-config.yaml
tools/desktop-plan "$IMAGE" any cards ephemeral kanban >build/kanban-pod.yaml
tests/pod-kanban
```

`image` は上記手順の 2 CPU 対応 OCI インデックスのダイジェストで固定します。アプリは読み取り専用の共通 ConfigMap に各版 1 本ずつ置きます。`any`、`x86_64`、`aarch64` で同じ 4 本の起動引数を使います。1 Pod に 1 セッションです。`new` と `resume` は同じセッション専用の PVC を使います。初期化済みのボリュームへの再開では作成コマンドを除きます。

[自動試験](../tests/pod-kanban) は 3 通りの CPU 指定と 3 通りの保存設定を検査します。生成した引数配列のパスをローカル用に読み替え、同じ PE で保存、再読込、変更、再度の読込を検査します。続いて 2 セッションを同時に起動します。通常のコンテナ内のプロセス構成を対象にしており、専用 CRI ハンドラー、実際のノード配置、CNI、CSI、カーネル側の制限はこの試験では未検証です。

#### アプリを配置してから 4 窓を起動する

```bash
tools/desktop-plan fixtures kanban >build/kanban-config.yaml
tools/desktop-plan kanban-package aarch64 >build/kanban-setup.yaml
tools/desktop-plan claim cards "$STORAGECLASS" >build/cards-claim.yaml
tools/desktop-plan "$IMAGE" any cards new kanban-setup-aarch64 >build/cards-first.yaml
tools/desktop-plan "$IMAGE" any cards resume kanban-installed >build/cards-next.yaml
tests/pod-kanban x86_64
tests/pod-kanban aarch64
```

`kanban-package` の CPU と `kanban-setup-` の接尾辞を両方 `x86_64` にしても同じファイルを配置します。CPU はインストーラーの命令セットを選びます。ノードは `any` で固定しません。初回はボリューム作成後に `install-kanban` が専用の変更不可 ConfigMap からインストーラーを実行します。実行コンテナは検査用 PE 2 本を読み取り専用でマウントします。全 4 プロセスの `--process-image-dir` は「仕事の流れ」です。

初回用と再開用の Pod は同時に適用しません。終了確認後に同じ PVC を再開用 Pod だけに渡します。再開用にはインストーラーのマウントも作成コマンドもありません。初回の `kanban-installed` や再開時の `kanban-setup-*` は生成時点で拒否します。検証スクリプトは両方の ConfigMap を復号し、生成した各引数列で 3 回起動して、毎回保存先の複製からアプリを削除してカードだけを検査します。実クラスターとストレージ障害からの復旧は未検証です。

### 同じ PE を使う交換カード、予定表、付箋

上記の `IMAGE` と専用の試験用名前空間を用意した環境向け。次の例は定義だけを出力する。外部公開、特権の追加、CRI ハンドラーの登録は行わない。

```bash
tools/desktop-plan fixtures indexcards >cards-apps.yaml
tools/desktop-plan "$IMAGE" any cards-demo ephemeral indexcards >cards-pod.yaml
```

`cardkeys` はショートカット版、`cardpopup` は右クリック版の交換カード。`almanac` は予定表、`sticky` は 4 枚の付箋になる。両方のコマンドで同じ名前を指定する。どの CPU に配置しても ConfigMap の 2 本のハッシュと役割は共通。試験先を固定する場合だけ `any` を `x86_64` または `aarch64` に変える。再起動試験では名前空間ごとに専用の [ReadWriteOncePod の保存先](../tools/desktop-plan) を用意し、最初は `new`、前の Pod の終了とデタッチを確認した後は同じセッション名と `resume` を使う。接続とネットワーク制限は既述の手順に従う。

`tests/pod-apps` は ConfigMap から実際の PE を復号してハッシュを確認し、生成したコマンドから実行ファイルの絶対パスとマウント先を手元の試験ディレクトリに置き換える。初期化、ソケットの準備、操作、保存先を引き継いだ起動をローカルプロセスで試す。実クラスタ上の CNI、CSI、ユーザー名前空間、秘密情報、認証と顧客間の隔離はここでは確認できない。

### 予定表と日別メモを 4 窓で開く

2026-12-28、Kubernetes v1.38 の core/v1 を対象に、[変更不可の ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/#immutable-configmaps)、[ReadWriteOncePod](https://kubernetes.io/docs/concepts/storage/persistent-volumes/#access-modes) と [ユーザー名前空間](https://kubernetes.io/docs/concepts/workloads/pods/user-namespaces/) を参照した。ここでは定義を生成するだけで、実クラスタでの割当や隔離は未検証である。

次節の専用名前空間、[外部通信を遮断するポリシー](https://kubernetes.io/docs/concepts/services-networking/network-policies/) と専用 PVC をセッションごとに用意する。各ファイルは管理端末の作業ツリー内で生成する。アプリの ConfigMap は 1 名前空間につき 1 個で、両ホスト、開始、再開に共通である。

```bash
tools/tenant-plan east desk fixtures diary >build/east-apps.yaml
tools/tenant-plan east desk pod "$IMAGE" any new diary >build/east-new.yaml
tools/tenant-plan east desk pod "$IMAGE" any resume diary-reverse >build/east-resume.yaml
```

最初の Pod を停止して同じ PVC で再開する場合だけ、再開用の定義を使う。`diary` は予定表を x64、ARM64、日別メモを ARM64、x64 の順に起動する。`diary-reverse` では 4 本とも担当 ISA が逆になる。Pod 外の [管理端末で RDP を終端](rdp.md#pod-のデスクトップに接続する) し、デスクトップごとに別の転送を用意する。Pod には Windows の認証情報、RDP の証明書、接続コード、SSH 鍵を渡さない。

`tests/pod-daybook` は 2 組のコマンド、読み取り専用の 4 PE、起動条件、初期化、保存と再開をローカルで確認する。`tools/rdp-node fetch && tests/pod-daybook --rdp` は同じ定義のエクスポートとインポートを並行して接続し、2 組のクライアントで確認する。

### アプリ一覧から起動する机

2026-12-28、Kubernetes v1.38 の [ConfigMap とファイルの対応](https://kubernetes.io/docs/concepts/configuration/configmap/) を参照。以下は既存の手順で専用の名前空間、アクセス制御、通信遮断、[ReadWriteOncePod 対応の CSI ボリューム](https://kubernetes.io/docs/concepts/storage/persistent-volumes/#access-modes) を準備する場合の生成例。`IMAGE` は両 CPU 共通のイメージインデックスのダイジェストを含む。生成だけではクラスタへ接続しない。

```bash
tools/tenant-plan east desk fixtures desk >build/east-apps.yaml
tools/tenant-plan east desk pod "$IMAGE" any new desk >build/east-new.yaml
tools/tenant-plan east desk pod "$IMAGE" any resume desk-reverse >build/east-resume.yaml
```

`desk` の変更不可の ConfigMap は 4 種 × 2 ISA の計 8 本。`items` により、一覧と電卓は x64、予定を調べるカレンダーとメモ帳は ARM64 の合計 4 本を選ぶ。最初に `Home.exe` を起動し、ユーザーが選んだときだけ `Month.exe`、`Abacus.exe`、`Paper.exe` を実行する。`desk-reverse` は同じ ConfigMap からそれぞれ逆の ISA を選ぶ。ホストの選択と独立している。前の Pod が停止してから同じ PVC を再開用 Pod に渡す。`resume` でデータを初期化しない。

[接続口](rdp.md#pod-のデスクトップに接続する) は管理端末で起動する。専用環境では `tools/host && tools/unit --dirunit && tools/oci && tests/pod-appdesk` でローカル試験ができる。続けて `tools/rdp-node fetch && tests/pod-appdesk --rdp` で同じ起動条件に 2 組の RDP クライアントを接続する。API サーバーの受理、NetworkPolicy の実効性、CSI による排他と移設は実クラスタで別に試験する。

### 1024 × 768 でメモ帳を 13 行にする

2026-12-28、Kubernetes v1.38 の [ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/) と [PersistentVolume](https://kubernetes.io/docs/concepts/storage/persistent-volumes/) を参照。以下はローカルでの定義生成のみです。`IMAGE` は検証した OCI のダイジェスト付きイメージ名、`CLASS` は排他利用を確認したストレージクラス名です。

```bash
tools/tenant-plan east desk720 namespace >build/tall-namespace.yaml
tools/tenant-plan east desk720 policy >build/tall-policy.yaml
tools/tenant-plan east desk720 claim "$CLASS" >build/tall-claim.yaml
tools/tenant-plan east desk720 fixtures desk720 >build/tall-apps.yaml
tools/tenant-plan east desk720 pod "$IMAGE" any new desk720 >build/tall-new.yaml
tools/tenant-plan east desk720 pod "$IMAGE" any resume desk720-reverse >build/tall-resume.yaml
```

広い画面も同一の 8 本の PE を使います。第 2 引数の `desk720` は専用の保存先を識別するセッション名、末尾の `desk720` は起動する画面です。5 行のメモと同じ PVC を使わないでください。初回は後述の名前空間、拒否ポリシー、保存先の手順に従い、停止してから再開用を使います。`desk720-reverse` は全 4 プロセスの ISA の割当てを反転します。実行コマンドと準備確認の両方に `--workspace-720` が付きます。CPU の割当て、権限、マウントは標準サイズと共通です。

`tests/pod-appdesk --tall` と `tests/pod-appdesk --tall --rdp` で 2 セッションを同時に動かします。前者は直接の画面、後者は [RDP 転送](rdp.md#pod-のデスクトップに接続する) の経路を通ります。Pod 定義から取り出したコマンドを Linux で実行します。実クラスタの CNI や CSI、ノード移動は未検証です。

## 専用の名前空間と保存先

2026-12-27、Kubernetes v1.38。実験用の管理端末で [tools/tenant-plan](../tools/tenant-plan) を使うと、1 顧客の 1 セッションに 1 名前空間を割り当てられる。Pod は従来どおり通常のコンテナとして起動し、両 ISA の PE を同じデスクトップで扱う。専用 CRI の登録は不要。以下はファイルを生成するだけでクラスタには送信しない。

```bash
set -euo pipefail
source tools/workspace-env
: "${REPOSITORY:?}"
image=$REPOSITORY@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
plan=(tools/tenant-plan tea desk)
out=$(mktemp -d)
"${plan[@]}" namespace >"$out/01-namespace.yaml"
"${plan[@]}" policy >"$out/02-policy.yaml"
"${plan[@]}" claim local-csi >"$out/03-claim.yaml"
"${plan[@]}" fixtures >"$out/04-folio.yaml"
"${plan[@]}" package aarch64 >"$out/05-setup.yaml"
"${plan[@]}" pod "$image" any new setup-aarch64 >"$out/06-first.yaml"
"${plan[@]}" pod "$image" any resume installed >"$out/resume.yaml"
printf '%s\n' "$out"
```

1. 管理側で顧客と机を認可し、再利用しないラベルを発行する。各 1〜31 文字。小文字英数字と内部ハイフンを許す。先頭ラベルの長さを含めた名前空間名全体を 63 文字以内に制限する。例は `ib-3-tea-desk`。既存の名前空間への上書きは避け、管理権限を顧客に渡さず、[Pod Security Admission](https://kubernetes.io/docs/tasks/configure-pod-container/enforce-standards-namespace-labels/) を restricted v1.38 で適用する。共有クラスタでの [テナント間分離](https://kubernetes.io/docs/concepts/security/multi-tenancy/) には RBAC、ノードとストレージ側の対策も必要。
2. 先に [NetworkPolicy](https://kubernetes.io/docs/concepts/services-networking/network-policies/) と [ResourceQuota](https://kubernetes.io/docs/concepts/policy/resource-quotas/) を作成して有効性を検証する。入出力とも許可ルールなし。別の許可ルールの追加、ノードとの通信や L4 以外まで一律に止める保証はない。CNI の反映と外部遮断を別途検証する。Pod 1 個、CPU 上限計 1、メモリ上限計 128 MiB、PVC 1 個、要求容量計 1 GiB、Service 0 個。Pod の [ユーザー名前空間](https://kubernetes.io/docs/concepts/workloads/pods/user-namespaces/) を有効にしたまま使う。
3. `local-csi` を当該環境で [ReadWriteOncePod](https://kubernetes.io/docs/concepts/storage/persistent-volumes/#access-modes) を実施できる CSI の StorageClass に置き換える。新規 PVC と 2 種の ConfigMap を順に作成し、前節の方法で PE を照合してから `06-first.yaml` を使う。保存先の作成、インストール、起動に同じ `--state-scope tea/desk` を渡す。`any` は両 CPU で動かす通常用。実機試験では `x86_64` と `aarch64` にそれぞれ固定する。
4. 保存して両アプリを終了する。終了済み Pod も `count/pods` に数えるため、旧 Pod の削除とボリュームの解放を確認してから、同じ PVC とアプリを残して `resume.yaml` のみで再開する。`new` は再実行しない。ラベル不一致時は割り当てを調査する。保存先の作り直しや検査の無効化はしない。

[tests/pod-scope](../tests/pod-scope) は YAML の範囲、上限、両 PE とインストーラーを照合し、コマンド配列をローカルで実行する。日本語文書の保存、顧客または机を替えた起動の拒否、保存先の無変更、正しい再開とアンインストール後の文書を調べる。実クラスタでの Admission、クォータ、ネットワーク、CSI、顧客間の隔離と接続認証は未検証。[保存先検査の限界](design.md#保存先の取り違え検査) も参照。

### 保存先と標準ストリームの分離

`--state-scope` の親ディレクトリは実ディレクトリにする。ラベル付きの作成と再開では経路中のシンボリックリンクと `..` を拒否する。ボリュームを標準入力やログファイルと兼用しない。標準エラーまで保存ファイルと同一であれば、保存先を保護するためメッセージを出さず 255 で停止する。[検査手順](design.md#ファイルと通信路の権限検査) は管理者による割り当てとストレージ側の認可を前提にしている。

### 文書の関連付けと 2 つのデスクトップ

2026-12-28。Kubernetes v1.38 の [ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/)、[ボリューム](https://kubernetes.io/docs/concepts/storage/volumes/#configmap)、[通信の制限](https://kubernetes.io/docs/concepts/services-networking/network-policies/) を確認した。これは通常のコンテナで `seat` が仲介プロセスを起動する構成。専用の CRI ハンドラーは使わない。

次の手順はリポジトリ内に定義を出力する。`image` は上の手順で両 CPU の OCI を用意し、配置した先のダイジェストで指定する。

```bash
source tools/workspace-env
tools/oci
image=registry.invalid/demo/desktop@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
for tenant in east west; do
    out="build/inkpad-$tenant"
    mkdir -p "$out"
    plan=(tools/tenant-plan "$tenant" desk)
    "${plan[@]}" namespace >"$out/namespace.yaml"
    "${plan[@]}" policy >"$out/policy.yaml"
    "${plan[@]}" fixtures inkpad >"$out/apps.yaml"
    "${plan[@]}" claim local-csi >"$out/volume.yaml"
    first=inkpad
    last=inkpad-reverse
    if [[ $tenant == west ]]; then first=inkpad-reverse; last=inkpad; fi
    "${plan[@]}" pod "$image" any new "$first" >"$out/new.yaml"
    "${plan[@]}" pod "$image" any resume "$last" >"$out/resume.yaml"
done
```

- `registry.invalid` と `local-csi` はローカル検査用の例。実際の配置前に上記の許可、名前空間、通信遮断、CSI と実機の条件を確認する。初回用と再開用の定義を一括適用しない。新たな接続窓口は開かない。
- 両セッションの ConfigMap は 4 本とも同じバイト列を含む。`items` で `Inbox.exe` と `Note Pad.exe` のみを読み取り専用でマウントする。`inkpad` は一覧が x64 で編集が ARM64、`inkpad-reverse` は逆。ノード指定は PE の選択に影響しない。関連付けと本文はセッションごとの PVC に保存する。
- ローカルの再現は `tools/host && tools/unit && tools/oci && tests/pod-inkpad`。[試験](../tests/pod-inkpad) は各定義の引数を個別に検証し、ConfigMap の復号結果で起動する。2 組で同名のファイル、窓、クリップボードを用い、再接続、別セッションの接続情報の拒否、誤った保存領域での起動拒否とバイト不変、CPU の役割を替えた再開を調べる。アプリ自身の再読込に加え、すべてのプロセスが終了してから [別の検査プログラム](../tests/inkpad/verify.h) が本文と仮想 HKCU の 2 個の文字列を照合する。
- この試験は Kubernetes のスケジューリングや実際の CNI、CSI、Pod 間の遮断を検証しない。保存領域の識別子は取り違えを検出するもので、悪意ある改変への耐性や暗号化を保証しない。

### メモ帳の初回導入と再開

Kubernetes v1.38 の [init コンテナ](https://kubernetes.io/docs/concepts/workloads/pods/init-containers/) と上記の ConfigMap を使う。初回だけ専用のコンテナがセッション領域を作成した後、別のコンテナで導入用の PE を実行する。実行するアプリ、照合用の ConfigMap、インストーラー、識別子付きの保存先を区別する。

```bash
# 上節の image、名前空間、ポリシー、アプリ、PVC の定義を使用する。
# 同じ空の PVC に対して直接起動とインストーラーの片方だけを選ぶ。
for tenant in east west; do
    out="build/inkpad-$tenant"
    plan=(tools/tenant-plan "$tenant" desk)
    cpu=aarch64 role=inkpad
    if [[ $tenant == west ]]; then cpu=x86_64 role=inkpad-reverse; fi
    "${plan[@]}" inkpad-package "$cpu" >"$out/installer.yaml"
    "${plan[@]}" pod "$image" any new "$role-setup-$cpu" >"$out/install.yaml"
    "${plan[@]}" pod "$image" any resume "$role-installed" >"$out/installed.yaml"
done
```

- `inkpad` は x64 版一覧と ARM64 版メモ帳、`inkpad-reverse` はその逆。末尾の `$cpu` はインストーラーの ISA。`any` を `x86_64` や `aarch64` に替えてもアプリとインストーラーの選択は変わらない。
- 初回は `install.yaml` で起動する。アプリ終了後に再開する場合は同じ組の `installed.yaml` だけを使用する。初回の途中失敗は自動上書きせず、部分的に書かれた保存先を調査する。再開ではインストーラーをマウントせず、保存済みの PE 全体と参照用の PE が一致する場合に限って実行する。インストール先の変更やアプリを入れ替える処理はこの Pod に含めない。
- `tools/host && tools/unit && tools/oci && tests/pod-inkpad --installed` は、生成した init コンテナと本体のコマンド配列を読み戻してワークスペースで検査する。コンテナごとに `/pe` の投影を分け、権限と上限の設定、スコープの個数を確認する。実クラスタの試験結果とは区別する。

### インストール済みのメモ帳を RDP で操作する

[Linux の管理端末を経由する手順](rdp.md#pod-のデスクトップに接続する) で、1 組の入力と画面を `/seat --workspace export` に接続する。Pod のネットワークで待受を増やさない。管理者の `pods/exec` 権限を顧客に渡さない。RDP アダプターは管理端末でだけ動く。`tests/pod-inkpad --rdp --installed` の検証範囲は 2 つのローカルのセッションまで。

### MSI から導入したメモ帳を 2 セッションで開く

2026-12-30、Kubernetes v1.38 の core/v1 を対象にしたオフラインの定義。自作の 2 種類の PE を同じデスクトップで動かす。`east` は x64 の起動元と ARM64 のメモ帳、`west` は ARM64 の起動元と x64 のメモ帳。ホストを固定する試験は `any` を `x86_64` または `aarch64` に置き換える。アプリを選ぶ `cpu` は変更しない。

```bash
source tools/workspace-env
tools/oci
tools/author-msi --desktop-application
image=registry.invalid/demo/desktop@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
for tenant in east west; do
    cpu=aarch64
    if [[ $tenant == west ]]; then cpu=x86_64; fi
    out="build/paper-$tenant"
    mkdir -p "$out"
    plan=(tools/tenant-plan "$tenant" desk)
    "${plan[@]}" namespace >"$out/namespace.yaml"
    "${plan[@]}" policy >"$out/policy.yaml"
    "${plan[@]}" claim example-rwop >"$out/claim.yaml"
    "${plan[@]}" fixtures paper >"$out/applications.yaml"
    "${plan[@]}" paper-package "$cpu" >"$out/installer.yaml"
    "${plan[@]}" pod "$image" any new "paper-setup-$cpu" >"$out/new.yaml"
    "${plan[@]}" pod "$image" any resume "paper-installed-$cpu" >"$out/resume.yaml"
done
```

- `registry.invalid` と `example-rwop` は生成試験用。実配置には審査したイメージ、専用の未使用名前空間、遮断を実施する CNI、ReadWriteOncePod 対応の保存先、ユーザー名前空間など前節の条件を確認する。上記のコードはクラスタを操作しない。通常の Pod で `/seat` と `/inchiki` を実行し、専用 CRI ハンドラーの登録は行わない。
- 新規と再開は別の起動。新規はアプリ用と導入用の [immutable ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/) を分ける。各 ConfigMap は 1 MiB 以内。導入用の `Files.msi` は [subPath](https://kubernetes.io/docs/concepts/storage/volumes/#using-subpath) で 1 ファイルだけ初期化処理に渡す。ホストのコンテナランタイムがファイルのマウントを実行する部分は実機で要確認。`deploy/prepare-msi.yaml.in` は生成時の部分テンプレート。
- 最初に [init コンテナ](https://kubernetes.io/docs/concepts/workloads/pods/init-containers/) がソケット用ディレクトリを準備。続く `prepare-media` が 1 MiB 以下の媒体を読み、定義内の SHA-256 と照合して [emptyDir](https://kubernetes.io/docs/concepts/storage/volumes/#emptydir) に私有コピーを作る。[fsGroup](https://kubernetes.io/docs/tasks/configure-pod-container/security-context/#configure-volume-permission-and-ownership-change-policy-for-pods) のある共有マウントと所有者専用の媒体を分ける。コピーの親は 0700、媒体は 0400。既存領域への上書きとリンク経由の指定を拒否する。コピー元に書き込まない。
- `provision-state` が 4 MiB のパッケージ枠を持つ状態を作り、`install-paper` が読み取り専用の私有コピーと対象 ISA のセットアップ、サービス処理用の自作 PE を使う。実行コンテナに導入用媒体、セットアップ PE と中間コピーはマウントしない。保存済み PE と管理側の照合用 PE の一致が必要。アプリを開き Ctrl+S で保存してから終了する。
- 再開は旧 Pod の削除とアンマウントを確認し、同じスコープ・保存先・アプリの `resume.yaml` を使用する。初回の導入処理と媒体は使わない。上記の `new.yaml` と同時に適用しない。RDP は前節と同じく `/seat --workspace export /exchange/private` を介して管理側から接続する。

ローカル試験は `tools/host && tools/unit && tools/oci && tests/prepare-media && tests/pod-paper`、RDP の追加試験は `tools/rdp-node fetch && tests/pod-paper --rdp`。初期化・起動の引数を定義から読み、パスを一時ディレクトリに対応させる。起動の完了通知用に `--notify` を加える。生成した 2 組の ConfigMap を展開して照合する。Pod のマウント、CNI、実ストレージ、ノード間の移動やカーネルの資源制限は検査対象外。

### サービス画面と画像付きメモ帳の 2 セッション試験

2026-12-31。上記の Kubernetes v1.38 core/v1 用テンプレートを共用する。`panel` は新規導入時にサービスと画面を 1 個の MSI から登録し、再開時はサービス名とゲスト内の両 PE を照合する。`notebook` は画像付きショートカットとメモ帳を導入する。

| アプリ | MSI の用意 | `cpu` が表すもの | 逆側の PE |
|---|---|---|---|
| `panel` | `tools/author-msi --service-panel` | サービス | 日本語操作画面 |
| `notebook` | `tools/author-msi --icon-application` | メモ帳 | 起動元 |

`tools/oci` 実行後に次を使う。ファイルを生成するだけで、クラスタには送信しない。`image` のレジストリとストレージクラスは試験用の仮値。実運用の接続先を表さない。

```bash
set -euo pipefail
source tools/workspace-env
image=registry.invalid/demo/desktop@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
tools/author-msi --service-panel
tools/author-msi --icon-application
for family in panel notebook; do
    for tenant in east west; do
        cpu=aarch64
        if [[ $tenant == west ]]; then cpu=x86_64; fi
        out="build/$family-$tenant"
        mkdir -p "$out"
        plan=(tools/tenant-plan "$tenant" "$family")
        "${plan[@]}" namespace >"$out/namespace.yaml"
        "${plan[@]}" policy >"$out/policy.yaml"
        "${plan[@]}" claim example-rwop >"$out/claim.yaml"
        "${plan[@]}" fixtures "$family" >"$out/applications.yaml"
        "${plan[@]}" "$family-package" "$cpu" >"$out/installer.yaml"
        "${plan[@]}" pod "$image" any new "$family-setup-$cpu" >"$out/new.yaml"
        "${plan[@]}" pod "$image" any resume "$family-installed-$cpu" >"$out/resume.yaml"
    done
done
```

- `any` は配置先の制限を設けない。試験ノードを指定した場合も変化するのはノード選択だけ。セッション名は開始時のまま保つ。RDP 配布物の `panelarm` に相当する組み合わせは `panel-setup-aarch64`。
- 再開に MSI、セットアップ、作業領域は含まれない。通常コンテナの中で `/seat` が `/inchiki` を起動する。専用 CRI ハンドラー、RuntimeClass、特権 Pod、ホスト側ドライバーは使用しない。RDP 接続処理は [管理側の中継手順](rdp.md#pod-のデスクトップに接続する) に分ける。
- `tests/pod-paper --panel` と `tests/pod-paper --notebook` は投影されたファイルを復元して、Pod の引数列で起動する。各コマンド末尾に `--rdp` を付けると 2 組の中継を同時に検査する。実 CNI、CSI、cgroup の動作は実クラスタで別に検証する。

### 仮想デバイスの保存と再開

`meter` は ARM64 の操作アプリと x64 の自作 SYS、`meter-reverse` は x64 の操作アプリと ARM64 の SYS を使う。両方とも Linux のユーザー空間で命令を解釈する。実機のデバイスやホストのドライバーは必要ない。下のスクリプトは YAML だけを作る。先に `tools/oci` で通常イメージを作り、実際の配置ではレジストリ名とストレージクラスを置き換える。

```bash
set -euo pipefail
image=registry.invalid/box@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
for tenant in east west; do
    plan=(tools/tenant-plan "$tenant" desk)
    out="build/meter-$tenant"
    mkdir -p "$out"
    "${plan[@]}" namespace >"$out/namespace.yaml"
    "${plan[@]}" policy >"$out/policy.yaml"
    "${plan[@]}" claim example-rwop >"$out/claim.yaml"
    "${plan[@]}" fixtures meter >"$out/applications.yaml"
    "${plan[@]}" pod "$image" any new meter >"$out/new.yaml"
    "${plan[@]}" pod "$image" any resume meter-reverse >"$out/resume.yaml"
done
```

両顧客の専用 Namespace にそれぞれ同じ内容の不変 ConfigMap と専用 PVC を用意する。事前にポリシーの適用と実効性を確認する。各 Pod に見せるファイルは `Meter.exe` と `Live.sys` のみ。開始と再開の間に最初の Pod を停止して、同じボリュームを使う。再開時の CPU 形式の交換は試験条件であり、通常は同じ組でも再開できる。`any` の代わりに `x86_64` または `aarch64` を指定してもゲストの組は変わらない。

`tests/pod-meter` は両画面を同時に起動し、東で 18、西で 19 を保存する。`tests/pod-meter --rdp` では 2 つの専用ソケットを通じて接続先の取り違え、切断後の再接続、復元を確認する。保存時の画面と、再起動直後に現在値が 17 に戻り保存値を保持する画面を区別する。両試験ともクラスタには接続しない。

### 管理番号の保存と再開

試験用の `tests/inventory` と `tests/nodedriver` を同じ不変 ConfigMap に収録する。アプリと仮想装置用の SYS はともに自作。`tools/oci` で作成した索引を使用する以下の例は出力確認用。実環境ではプッシュ後に得た参照を使い、専用のストレージクラス、ネットワーク制限、クォータの有効性を事前に確認する。

```bash
set -euo pipefail
image=registry.invalid/box@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
for tenant in east west; do
    plan=(tools/tenant-plan "$tenant" desk)
    out="build/inventory-$tenant"
    mkdir -p "$out"
    "${plan[@]}" namespace >"$out/namespace.yaml"
    "${plan[@]}" policy >"$out/policy.yaml"
    "${plan[@]}" claim example-rwop >"$out/claim.yaml"
    "${plan[@]}" fixtures inventory >"$out/applications.yaml"
    "${plan[@]}" pod "$image" any new inventory >"$out/new.yaml"
    "${plan[@]}" pod "$image" any resume inventory-reverse >"$out/resume.yaml"
done
```

各 Namespace に別々の PVC と `inchiki-inventory-565bd35d3268d027bc89189d` を作成する。初回の Pod は ARM64 の `/pe/Inventory.exe` と x64 の `/pe/Node.sys` のみをアプリ用にマウントする。`new` 終了後、同じ PVC に対する `resume` は両方の ISA を入れ替える。SYS もインタープリターで実行する。`any` は両方のホストで同一の設定を使う指定で、ゲストの選択にホストの ISA は使わない。

`tests/pod-inventory` と `tests/pod-inventory --rdp` は生成した引数と投影ファイルを手元で検査する。東に 42、西に 43 を登録し、切断中の作業状態、再接続、F5 での取り消し、再起動後の値を確認する。クラスタ上での NetworkPolicy やボリュームの排他制御は別途実測が必要。

### 通信モニターの切断と再起動

`tools/oci` 実行後、次の例で 2 組のマニフェストを生成する。出力のレジストリー名とストレージクラスは検査用。投入前に上記と同じく実際の参照と設定を確認する。`namespace`、`policy`、`claim`、`applications` は初回のみ。`new` の Pod の終了と削除後、同じ顧客の PVC で `resume` を使う。外部への Service は作らない。

```bash
set -euo pipefail
image=registry.invalid/box@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
for tenant in east west; do
    plan=(tools/tenant-plan "$tenant" net)
    out="build/traffic-$tenant"
    mkdir -p "$out"
    "${plan[@]}" namespace >"$out/namespace.yaml"
    "${plan[@]}" policy >"$out/policy.yaml"
    "${plan[@]}" claim example-rwop >"$out/claim.yaml"
    "${plan[@]}" fixtures traffic >"$out/applications.yaml"
    "${plan[@]}" pod "$image" any new traffic >"$out/new.yaml"
    "${plan[@]}" pod "$image" any resume traffic-reverse >"$out/resume.yaml"
done
```

各 Pod は同じ x64 と ARM64 の PE を読み取り専用で受け取る。`traffic-reverse` は起動順だけを変える。ホスト固定の比較には `any` の位置に `x86_64` または `aarch64` を指定する。操作は [通信モニター](remote.md#通信モニター) を参照。

`tests/pod-traffic` と `tests/pod-traffic --rdp` は両顧客の設定から実行引数と PE を取り出し、手元で同時に実行する。接続を切っても送信履歴が残ること、両アプリの再起動で消えることを別々に確認する。仮想ループバック内の通信だけを使うのでクラスタのネットワーク制限や VPN の検査は含まない。
