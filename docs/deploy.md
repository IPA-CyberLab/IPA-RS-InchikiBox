# OCI・Kubernetes試験手順

[OCI Image Layout 1.1.0](https://github.com/opencontainers/image-spec/blob/v1.1.0/image-layout.md) を `tools/oci` で `build/oci` に生成する。amd64とarm64は各1レイヤー。inchiki と表示試験用の seat、fonts ディレクトリに IB16.ibf と OFL.txt を収録。ホストのLLVMだけを起動し、異種ELFをビルド時に実行しない。CIではbinfmt_miscが確認できない、またはQEMU等・ELFの有効なハンドラーを検出したら失敗する。手元のgVisorでは登録表が見えず、実行ELF、uname、CPU情報、プロセスマップによる部分確認に限る。

1d0df0b で両 Linux CI の index.json は `1c45c0930a8555b163c7fd08c64a62828e6836fafbc2c49f271b2a670a077593`、手元は `34bbd4dfe7c93fd6563d90aec7de9481847ce9f7ea32c8c061f70c6c7081113a` だった。手元の同一レイヤーからファイルを取り出し、fonts 内を名前順に固め直すと両 CPU とも CI レイヤーと一致した。そのため tar の順序を固定し、配布ファイルを展開して順序と内容を照合する検査を加えた。レジストリへの送信、クラスタへの適用は行っていない。レジストリで変換された場合は実際のインデックスダイジェストと各レイヤーを再確認する。

d111d83 では手元と両 CI の `index.json` の SHA-256 が `0f55ea8cd02c749e73ce8c7e8541cebed4c7532e31a73e47c2847fe860721cb9` で一致した。試験版は `a2b915d958b04b5472faec107dcb71194d3062b6fefc20c2ccdc34b958d50268` だった。

## 専用の試験用イメージ

`tools/oci` は `build/oci-probe` も生成する。通常版に試験器 `/probe` だけを追加し、これをエントリーポイントとする。両 CPU で同じソースのコミット、既知入力、期待する PE の SHA-256 を組み込む。コミットごとにダイジェストが変わる。提出用には必ず変更のない作業ツリーでビルドする。PE 自体は両イメージに含めない。

各 Pod は [nodeSelector](https://kubernetes.io/docs/concepts/scheduling-eviction/assign-pod-node/) と実際の uname、ビルド時の CPU、ELF の Machine を照合する。読み取り専用の [immutable ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/) の 2 設定を両方検査してから、同じ inode を `/proc/self/fd` から開く。各回は個別のパイプに 1〜128 バイトを書いて閉じ、標準 CLI を起動する。各設定で共通 13 件と [getrandom](https://man7.org/linux/man-pages/man2/getrandom.2.html) で生成した 9 件を検査する。時計は開始直前から [wait4](https://man7.org/linux/man-pages/man2/wait4.2.html) まで、CPU とピーク RSS はその rusage。RSS が 0 なら欠測として空欄にする。CPU 情報は取得できた項目のみ先頭に記す。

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

正常な試験器は 44 件の検査完了で終了値 0。各試験 PE の実際の終了値は TSV の rc 列にある。Failed になった場合は当該 Pod の logs、JSON と events を保全する。記録はコミットと実機台帳に結び付け、個人情報やクラスタの内部情報を公開しない。イメージの登録、クラスタへの適用、実機の確認は未実施。`tests/pod-matrix` はローカルと Linux CI で同じ ELF、入力、マニフェスト生成、異常時の拒否を検査する。

## 専用CRIの場合

[RuntimeClass](https://kubernetes.io/docs/concepts/containers/runtime-class/) はノードに登録したCRIハンドラーを選択する。ここでのELFはコンテナのエントリーポイントで、CRIハンドラーは未実装。登録していないruntimeClassNameは付けない。顧客運用前には顧客別ID、ストレージ、共有メモリ、PID上限、監査、終了時消去とリソース会計を両ホストで検証する。

[8e167b7 の CI](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/51930352460) では、両 Linux ランナーでホストごとに計 88 件、手元でも 88 件の試験器実行が通った。通常版の index は 3b6c251 と同じで、試験版は 3 環境とも `ce7934769147e3957b61c3bd804278106febf90c49da9d31f209983369f0934a`。いずれもコンテナに入れる ELF を直接起動した記録である。
