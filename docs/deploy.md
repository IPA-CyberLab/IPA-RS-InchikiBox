# OCI・Kubernetes試験手順

[OCI Image Layout 1.1.0](https://github.com/opencontainers/image-spec/blob/v1.1.0/image-layout.md) を `tools/oci` で `build/oci` に生成する。amd64とarm64は各1レイヤー。inchiki と表示試験用の seat、fonts ディレクトリに IB16.ibf と OFL.txt を収録。ホストのLLVMだけを起動し、異種ELFをビルド時に実行しない。CIではbinfmt_miscが確認できない、またはQEMU等・ELFの有効なハンドラーを検出したら失敗する。手元のgVisorでは登録表が見えず、実行ELF、uname、CPU情報、プロセスマップによる部分確認に限る。

1d0df0b で両 Linux CI の index.json は `1c45c0930a8555b163c7fd08c64a62828e6836fafbc2c49f271b2a670a077593`、手元は `34bbd4dfe7c93fd6563d90aec7de9481847ce9f7ea32c8c061f70c6c7081113a` だった。手元の同一レイヤーからファイルを取り出し、fonts 内を名前順に固め直すと両 CPU とも CI レイヤーと一致した。そのため tar の順序を固定し、配布ファイルを展開して順序と内容を照合する検査を加えた。レジストリへの送信、クラスタへの適用は行っていない。レジストリで変換された場合は実際のインデックスダイジェストと各レイヤーを再確認する。

3b6c251 では手元と両 CI の `index.json` の SHA-256 が `ffd4b8f7adc7cccc27355b61d6944f3fdaab5ebd8f2fd3d5f4bd234c17cf8e80` で一致した。

## 単独プロセスとして試験

専用の空の名前空間に限定し、検証済みイメージをダイジェストで指定する。既存の許可ルールのない、[NetworkPolicy](https://kubernetes.io/docs/concepts/services-networking/network-policies/) を実施できるCNIが前提。試験前に別の無害な診断Podで双方向の拒否を確認する。[Restricted相当のPod設定](https://kubernetes.io/docs/concepts/security/pod-security-standards/) を維持する。RuntimeDefaultが追加seccompや必要なsyscallを許可しない環境では停止し、特権化しない。

```bash
# NS と IMAGE は試験用の名前空間と検証済みの registry/path@sha256:... を指定
: "${NS:?}" "${IMAGE:?}"
(cd tests/pe && sha256sum -c SHA256SUMS)
kubectl -n "$NS" create configmap inchiki-pe --from-file=tests/pe/
for host in amd64 arm64; do
  for column in amd64 arm64; do
    guest=x86_64
    if [ "$column" = arm64 ]; then guest=aarch64; fi
    pod=inchiki-$host-$column
    sed -e "s/HOST/$host/g" -e "s/COLUMN/$column/g" -e "s/GUEST/$guest/g" \
        -e "s|IMAGE|$IMAGE|g" deploy/probe.yaml | kubectl -n "$NS" apply -f -
    kubectl -n "$NS" wait --for=condition=Ready "pod/$pod" --timeout=60s
    printf ABC | kubectl -n "$NS" attach -i "$pod"
    kubectl -n "$NS" get pod "$pod" -o wide
    kubectl -n "$NS" get pod "$pod" -o jsonpath='{.status.containerStatuses[0].state.terminated.exitCode}'
  done
done
```

これは手動スモーク試験の例。端末なしで標準入力を閉じ、出力198と終了値198を別々に見る。Podは非ゼロ終了によりFailedになり得る。attach直後に終了状態が反映されない場合は再取得する。共通[ConfigMap](https://kubernetes.io/docs/concepts/configuration/configmap/)は読み取り専用、CPUラベルは試験機固定だけに使う。物理機の資産情報とノード・実際のCPUの対応は管理側で検証する。この例はOzのみ。完全なセル試験は各ノードの [tools/cell](../tools/cell) で両設定を実行する。

## 専用CRIの場合

[RuntimeClass](https://kubernetes.io/docs/concepts/containers/runtime-class/) はノードに登録したCRIハンドラーを選択する。ここでのELFはコンテナのエントリーポイントで、CRIハンドラーは未実装。登録していないruntimeClassNameは付けない。顧客運用前には顧客別ID、ストレージ、共有メモリ、PID上限、監査、終了時消去とリソース会計を両ホストで検証する。
