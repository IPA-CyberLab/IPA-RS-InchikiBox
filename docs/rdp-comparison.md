# 外部比較用クライアントの確認記録

2026-12-28、Linux x86-64 の作業領域でのみ使用した構成。最初の試験対象は [d6a764d9](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/commit/d6a764d9)。同じ比較クライアントで 3930ecd9 の画面差分とその後の RLE 試作も検査した。既定の試験スイート、本体、起動用プログラム、OCI、配布物は下表の比較用バイナリを必要としない。ソース、ヘッダーやオブジェクトファイルのプロジェクトへの取り込みはない。

署名付き Ubuntu 24.04 の noble と 2026-12-27 の noble-updates に対し、Ubuntu Archive Automatic Signing Key (2018) と索引の SHA-256 を照合した。パッケージをインストールせず、各 deb の著作権表示と由来を確認した。下表は原文のハッシュと主要条件を示す。原文は各 deb の usr/share/doc/パッケージ名/copyright。システムライブラリーには同じ場所にあるホストの文書を使った。

独立した試験用プロセスから [FreeRDP 3.33.1](https://github.com/FreeRDP/FreeRDP/tree/3.33.1) と WinPR の公開クライアント API を使用した。2 つの共有ライブラリーの主な条件は [Apache-2.0](https://www.apache.org/licenses/LICENSE-2.0)。同梱の BSD、ISC、X11、Expat、Boost、libpng、FMILIB、NTP、パブリックドメインの表示を保持する。LGPL-2.1+ の uwac/protocols/server-decoration.xml は参照しない。ICU の debian/*、ビルド用ファイル、OS のコマンドと実際にロードするライブラリーは区別した。Cairo、libc 等は当該ホストだけで使う共有ライブラリー。比較用プロセスを含めてバイナリは再配布しない。MIT の本体とはループバック経由のプロトコルでのみ通信し、結合も配布もしない。これらのパッケージをサーバー側に導入する根拠にはしない。

### 操作欄と日本語の確認

同日、同じツール群と FreeRDP 3.33.1 の比較専用プロセスを 1024 × 432、24 ビットで実行した。接続先はループバックから私有ソケットに転送し、証明書を照合。独立した復号結果の上 384 行は P6 画像、下 48 行は RGB 列の SHA-256 を使った。下の操作欄は全 7 画面で `43443583d3c92a39f458a3e7a210783ddd690ea21ded893ef00a41fa0131b1af`。文書一覧、開く、変換前、変換中、確定、下書き、保存について、それぞれ [直接表示の記録](../tests/inkpad/frames.sha256) または [入力試験](../tests/rdp/launch.cjs) と一致した。

同じ日に同じクライアントを日別メモへ接続した。日付のクリックと F6 / F7、月間のコピー、最大化と復元、保存を操作し、[基準](../tests/daybook/frames.sha256) の start から finish まで、再起動前の 18 フレームを照合した。各フレームの下 48 行の RGB はいずれも SHA-256 `43443583d3c92a39f458a3e7a210783ddd690ea21ded893ef00a41fa0131b1af` だった。

最初の比較では初回変換時の表示を、すでに編集を行った場合の表示と比べていた。文書を開いてすぐの「にほんご」と変換中の「日本語」は、編集後の画像と比べて x=596〜658、y=287〜301 の範囲だけが違い、異なるバイトはすべて「開く」直後の状態と一致した。[ゲスト](../tests/letterbox/desk.h) が EN_CHANGE を受けた時点でステータスを変えるため、両方の初期状態を独立に試した。確定後の画像は両方で同一。FreeRDP は比較用の独立したローカル試験にだけ使い、製品の合否に標準 mstsc の代わりとして使わない。

## 作業領域だけで使った比較用ファイル

開発パッケージからは独立した比較用の実行ファイルを作るためのヘッダーと libc の開始オブジェクトのみを使用した。linux-libc-dev で使ったのは [UAPI](https://docs.kernel.org/6.8/process/license-rules.html) の linux/limits.h。その他のパッケージは共有ライブラリーの動的参照用。版は Ubuntu のソース版、配布元は各 deb のリンク。

| 比較用 deb | ソース | 版 | 条件 | deb SHA-256 | 原文 SHA-256 |
|---|---|---|---|---|---|
| [libfreerdp3-3](https://archive.ubuntu.com/ubuntu/pool/main/f/freerdp3/libfreerdp3-3_3.33.1+dfsg-0ubuntu0.24.04.1_amd64.deb) | freerdp3 | 3.33.1+dfsg-0ubuntu0.24.04.1 | Apache-2.0 ほか（下記） | `29fb7b6cec3ac1768406600ac8daaf089033be1125e495e6870635f510500e0c` | `80da6de5c829359b91f86fb82861c3be795618a7f9d5ffb7542137dcbd9e2282` |
| [libwinpr3-3](https://archive.ubuntu.com/ubuntu/pool/main/f/freerdp3/libwinpr3-3_3.33.1+dfsg-0ubuntu0.24.04.1_amd64.deb) | freerdp3 | 3.33.1+dfsg-0ubuntu0.24.04.1 | Apache-2.0 ほか（下記） | `8bd8c9249d543c6c513743d630b6b7a4b687398c4ad51af74a84d129218248e3` | `80da6de5c829359b91f86fb82861c3be795618a7f9d5ffb7542137dcbd9e2282` |
| [libwinpr3-dev](https://archive.ubuntu.com/ubuntu/pool/main/f/freerdp3/libwinpr3-dev_3.33.1+dfsg-0ubuntu0.24.04.1_amd64.deb) | freerdp3 | 3.33.1+dfsg-0ubuntu0.24.04.1 | Apache-2.0 ほか（下記） | `99278e0d872eb0107ac603c8f778ab77c2c1fd25a60158cd4fc39debcb3a39a1` | `80da6de5c829359b91f86fb82861c3be795618a7f9d5ffb7542137dcbd9e2282` |
| [freerdp3-dev](https://archive.ubuntu.com/ubuntu/pool/universe/f/freerdp3/freerdp3-dev_3.33.1+dfsg-0ubuntu0.24.04.1_amd64.deb) | freerdp3 | 3.33.1+dfsg-0ubuntu0.24.04.1 | Apache-2.0 ほか（下記） | `ca4ccd431be3cb8189b9adda0a956a4ca50844b4a39917173e0f843aafabe9e8` | `80da6de5c829359b91f86fb82861c3be795618a7f9d5ffb7542137dcbd9e2282` |
| [libcairo2](https://archive.ubuntu.com/ubuntu/pool/main/c/cairo/libcairo2_1.18.0-3build1_amd64.deb) | cairo | 1.18.0-3build1 | LGPL-2.1 または MPL-1.1 | `96950b306889ff6e4248bb937b0a3b56e72dacf643fe732214ce375f0f6bbb36` | `408fb9e704e875cd42d432e7c9b3b378f568e3c89db2b5c5ef3d11c025319574` |
| [libxkbfile1](https://archive.ubuntu.com/ubuntu/pool/main/libx/libxkbfile/libxkbfile1_1.1.0-1build4_amd64.deb) | libxkbfile | 1:1.1.0-1build4 | X11 | `22ac5b7dca740e606261cebdfaf1a07738e92ad3d123570694374ddb4d5afea2` | `41044d815bd99a5d1267fdabc79b5041fa83c7134639bb81e84f367cefe68316` |
| [libpixman-1-0](https://archive.ubuntu.com/ubuntu/pool/main/p/pixman/libpixman-1-0_0.42.2-1build1_amd64.deb) | pixman | 0.42.2-1build1 | MIT/X11 | `d9c2931c4c424615eeab9dd5ae08bfc608b84e803c1d3ccddf319270db213421` | `1b3fb5690861e15ca4fd6640fd4def4b2576617942eec04b6fcb7d8bc6c4c9da` |
| [libpng16-16t64](https://archive.ubuntu.com/ubuntu/pool/main/libp/libpng1.6/libpng16-16t64_1.6.43-5ubuntu0.7_amd64.deb) | libpng1.6 | 1.6.43-5ubuntu0.7 | libpng | `863d6abb089b2820ceba98e6b18f06eaacc55f9b05827001e7b4021a9a7b246c` | `4620d402b97601a910946acccbbe2e15bdffac11615bf9046520990d3b00f2b9` |
| [libopus0](https://archive.ubuntu.com/ubuntu/pool/main/o/opus/libopus0_1.4-1build1_amd64.deb) | opus | 1.4-1build1 | BSD-2/3-Clause | `6d8da32a832e655c9603543b47a0bc90c6f60bdee0c00fe7499bd50acad566cf` | `893be2dfc7b9d827675d69c43e1f172a89ef10d3745ffd15a48514c08470cace` |
| [libfreetype6](https://archive.ubuntu.com/ubuntu/pool/main/f/freetype/libfreetype6_2.13.2+dfsg-1ubuntu0.2_amd64.deb) | freetype | 2.13.2+dfsg-1ubuntu0.2 | FTL | `8c6d3bac5a6197fa2f48b2d56f04f3ffecaa7082eeab91b0939f97a40adc88a6` | `ce6d766883ea111e7f47acc09e9d49be8827daa6a03f2c2707243a425d41f0e9` |
| [libfontconfig1](https://archive.ubuntu.com/ubuntu/pool/main/f/fontconfig/libfontconfig1_2.15.0-1.1ubuntu2_amd64.deb) | fontconfig | 2.15.0-1.1ubuntu2 | X11 | `a2bc05cfef021fdb84285036f98eda5ebec3c4b7a378f5aa2bdba5c4d3d8d586` | `b215a61cdd3e62b5b17cc28b1852c78acb3dd38be0fb30706f7efc050dba91db` |
| [libjson-c5](https://archive.ubuntu.com/ubuntu/pool/main/j/json-c/libjson-c5_0.17-1build1_amd64.deb) | json-c | 0.17-1build1 | Expat | `3ac608d78e9e981e14ba7ceb141a46e3dd3ae8d6dbb3a7ecafd2698fe9930584` | `17c4a26a5995911064bdfb8af6a5dacd2c29b2648da47045fe25c746dee23b2d` |
| [libxcb-render0](https://archive.ubuntu.com/ubuntu/pool/main/libx/libxcb/libxcb-render0_1.15-1ubuntu2_amd64.deb) | libxcb | 1.15-1ubuntu2 | MIT/X11 | `7d83a0668b1a693b5ea2e496206e8371fb6beda4c54a2b4b3902005915c272c5` | `4f7cb9db6bf6542f5417e3d674c780d3a5fd12291a54d63054fb576ee0cfae80` |
| [libxcb-shm0](https://archive.ubuntu.com/ubuntu/pool/main/libx/libxcb/libxcb-shm0_1.15-1ubuntu2_amd64.deb) | libxcb | 1.15-1ubuntu2 | MIT/X11 | `229d1280d459f1ba44c22939d3f9b61d9d20932d9a646b3fe4ce50be4cdf2325` | `4f7cb9db6bf6542f5417e3d674c780d3a5fd12291a54d63054fb576ee0cfae80` |
| [libxrender1](https://archive.ubuntu.com/ubuntu/pool/main/libx/libxrender/libxrender1_0.9.10-1.1ubuntu0.1_amd64.deb) | libxrender | 1:0.9.10-1.1ubuntu0.1 | X11 | `6dfbda7f30bc5c77515622aed7b24e44e38a3c6a317d981894ab1eaafe55bd39` | `ed2a78123a5076b4f11da38cb1ffb85b5cb9fdc26b5746c517b1d7e7a9029704` |
| [libicu74](https://archive.ubuntu.com/ubuntu/pool/main/i/icu/libicu74_74.2-1ubuntu3.3_amd64.deb) | icu | 74.2-1ubuntu3.3 | Unicode / MIT | `8f7ffb2b03dbad52edd6244b80ea17a08c6ac72852a0755c799cfa0ad29548d0` | `5bbff5f646ce750ac0a347e7f91793279b7422a1119820b5f75d98879c201c68` |
| [libc6-dev](https://archive.ubuntu.com/ubuntu/pool/main/g/glibc/libc6-dev_2.39-0ubuntu8.14_amd64.deb) | glibc | 2.39-0ubuntu8.14 | LGPL-2.1+ | `1ee6a7cef6d2ee9afb84dad70f68723ec749110503d0ea70485beec2d1487d54` | `d3c95b56fa33e28b57860580f0baf4e4f4de2a268a2b80f1d031a5191bade265` |
| [linux-libc-dev](https://archive.ubuntu.com/ubuntu/pool/main/l/linux/linux-libc-dev_6.8.0-163.163_amd64.deb) | linux | 6.8.0-163.163 | GPL-2.0 WITH Linux-syscall-note | `6d0ad16587ae547de7a777b27e41ad0f90e981c36e6cf9b5b99da8714d032834` | `4ab34baa23c94237ffef144c80348b982d2d8e814c46b3a6a3538a706ef26114` |
| [libclang-common-18-dev](https://archive.ubuntu.com/ubuntu/pool/universe/l/llvm-toolchain-18/libclang-common-18-dev_18.1.3-1ubuntu1_amd64.deb) | llvm-toolchain-18 | 1:18.1.3-1ubuntu1 | Apache-2.0 WITH LLVM-exception | `d41631bb752815a8196261d1030c096591c59678c8adfbf2e6a740a691b49e80` | `dc2a171c75ca72818f7f4312602f27cb0e4bf6d010a86e7073a3797cb228ddff` |

## ホストに導入済みの動的参照先

動的ローダーで解決した Ubuntu のパッケージ。暗号方式やデスクトップ実装の選定、Kerberos の利用許可を表すものではない。

| パッケージ | ソース | 版 | ライブラリーの主な条件 | 原文 SHA-256 |
|---|---|---|---|---|
| libbrotli1 | brotli | 1.1.0-2build2 | MIT | `24a64e5bb83d0960d1835696a1e23c0896ad6055b0ca47c66ab0eb9a766324b1` |
| libbsd0 | libbsd | 0.12.1-1build1.1 | BSD ほか | `978426553ab7b9cfb4503d98e578a77b8c3142c099100aa9791fd21be5a95f97` |
| libbz2-1.0 | bzip2 | 1.0.8-5.1build0.1 | bzip2 | `832ed535ff3c3d025a8d2348eb1b697b89addcf2eaadbc17650262040b9145e2` |
| libc6 | glibc | 2.39-0ubuntu8.9 | LGPL-2.1+ | `d3c95b56fa33e28b57860580f0baf4e4f4de2a268a2b80f1d031a5191bade265` |
| libcom-err2 | e2fsprogs | 1.47.0-2.4~exp1ubuntu4.1 | e2fsprogs (com_err) | `1ca415a294c0e56958c4f795b3f1f69ea3479bca53d7811f5cdd020a258949db` |
| libexpat1 | expat | 2.6.1-2ubuntu0.6 | MIT | `60919fe1a156395ff14511bb6ff79756c50ade2fff59ac60c9bae1d8a7fe6292` |
| libgcc-s1 | gcc-14 | 14.2.0-4ubuntu2~24.04.1 | GPL-3+ WITH GCC-exception-3.1 | `20390f8a6f3b1e4d7cb45dd8652dabb259bbef688cbad839bcdb0b9ba7252f79` |
| libk5crypto3 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libkeyutils1 | keyutils | 1.6.3-3build1 | LGPL-2+ | `c62fe37d22203046611112bc10a9e03a39a7f73bec1b061e7c615326166d9ff5` |
| libkrb5-3 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libkrb5support0 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libmd0 | libmd | 1.1.0-2build1.1 | BSD ほか | `4365ef6255ad553fce69dd4bc0e093472c5d0e41b8ea493a545cc926ce171aa6` |
| libssl3t64 | openssl | 3.0.13-0ubuntu3.16 | Apache-2.0 | `6a7da622fe0637a334d2a8fc470852d2ffb77d9a2b2f930f854e32a41ad6ef35` |
| libstdc++6 | gcc-14 | 14.2.0-4ubuntu2~24.04.1 | GPL-3+ WITH GCC-exception-3.1 | `20390f8a6f3b1e4d7cb45dd8652dabb259bbef688cbad839bcdb0b9ba7252f79` |
| libsystemd0 | systemd | 255.4-1ubuntu8.17 | LGPL-2.1+ | `a7d06854714a1ca99f6dbd1a1641dde5bcf28635be149f6554449618f8f427f3` |
| libx11-6 | libx11 | 2:1.8.7-1build1 | X11 | `0b380a7fd5b2228f26e9585e56f14812efd3350f3df307507d2bc055dfd8de3e` |
| libxau6 | libxau | 1:1.0.9-1build6 | X11 | `118dd263a7b91c8f21c489f949bf13281dff9e766deea92b829dac4dce66601a` |
| libxcb1 | libxcb | 1.15-1ubuntu2 | MIT/X11 | `4f7cb9db6bf6542f5417e3d674c780d3a5fd12291a54d63054fb576ee0cfae80` |
| libxdmcp6 | libxdmcp | 1:1.1.3-0ubuntu6 | X11 | `1bcbb50f8603fe8b86d330bfa460b772ea04fbd3c70e4499f0768b5340b9fd6e` |
| libxext6 | libxext | 2:1.3.4-1build2 | X11 | `bc57e445ca1d9fe082c8d54189dd411ff26caa8552c9c63d44ea06a982f32124` |
| zlib1g | zlib | 1:1.3.dfsg-3.1ubuntu2.1 | Zlib | `9e5b96d63773a5d177ba264254390f792be07e41748ebd94730981c6cac31cc6` |
| libcap2 | libcap2 | 1:2.66-5ubuntu2.4 | BSD-3-Clause | `e60a5642e12e340060e4e519a65b2eb0330be2917854841c644e36268f607d54` |
| libgcrypt20 | libgcrypt20 | 1.10.3-2ubuntu0.1 | LGPL-2.1+ | `40162167dff80843a4b24aa8d0a4ffc50be5338d004ebe38f86ae3397ba9de3e` |
| libgpg-error0 | libgpg-error | 1.47-3build2.1 | LGPL-2.1+ | `0250e9e7cbf6c68c2bd05b6db1ea684988f91cd95da69f2936064cf302729fe5` |
| liblz4-1 | lz4 | 1.9.4-1build1.1 | BSD-2-Clause | `d3be0f43fe14da244f97c451bbae789c0acf868612598a69f5f22a289abeca40` |
| liblzma5 | xz-utils | 5.6.1+really5.4.5-1ubuntu0.3 | PD ほか | `a2dc8fac0f496e1c58aff67018cf0c6b88336316afa5642f9335b71642e28aa8` |
| libzstd1 | libzstd | 1.5.5+dfsg2-2build1.1 | BSD-3-Clause | `35e85e8e9bbb71492c5f5dddf39ed65b68775a02ad8d710c25d097b497f06c49` |

## OpenSSH を通した比較

2026-12-28。手元の Linux x86-64 で標準 [OpenSSH portable](https://www.openssh.com/portable.html) 9.6p1 を使用。固定したテスト用ホスト鍵の照合を必須とし、専用鍵だけで認証した。外部の SSH 設定、永続鍵、利用者の証明書は用いていない。サーバーは [sshd -i](https://manpages.ubuntu.com/manpages/noble/man8/sshd.8.html) で試験プロセスの標準入出力だけを使用し、無特権で動かした。シェルのセッション数は 0。転送用のクライアントもループバック限定。

最初の試験では SSH 認証後に direct-streamlocal が拒否された。[OpenSSH 9.6p1 の該当条件](https://github.com/openssh/openssh-portable/blob/V_9_6_P1/serverloop.c#L467-L469) と一致する。別の試験で両端を 127.0.0.1 に限定し、[PermitOpen](https://man.openbsd.org/sshd_config.5) の対象を一時的な 1 ポートだけにして、そこから既存の Unix ソケットに 1 対 1 で中継した。比較クライアントは 127.0.0.1:13389 を通して TLS の公開証明書を照合した。日本語の確定、保存、アプリ再起動、前の接続コードの拒否、保存内容の再確認まで成功。製品の接続口には TCP を追加していない。公式の Unix ソケット直接転送と Windows の GUI での試験は引き続き必要。

Ubuntu 24.04 の署名付き noble と 2026-10-05 の noble-updates から、InRelease、Packages、deb の順に照合した。[sshd](https://snapshot.ubuntu.com/ubuntu/20261006T000000Z/pool/main/o/openssh/openssh-server_9.6p1-3ubuntu13.19_amd64.deb)（openssh 1:9.6p1-3ubuntu13.19、deb `dae4c1ee35cc57555f4e594805845c280350e2d40f0fecf84c6e8bb245848581`、著作権表示は同版の openssh-client を参照）と [libwrap0](https://archive.ubuntu.com/ubuntu/pool/main/t/tcp-wrappers/libwrap0_7.6.q-33_amd64.deb)（tcp-wrappers 7.6.q-33、deb `36118b862539868408ee056411d6e470068d14c46e5296b29bfb744770f5d2ce`、TCP-wrappers ほか、原文 `3433ea51eb4b9272c97d159c5ae5e0d3f592bbf9fc946dac813e1594aa6fa16f`）を表示原文とともに作業領域に展開。ホストにインストールしない。

次はこの試験だけで外部コマンドと動的ローダーが使ったホスト側のパッケージ。試験に関する設定とバイナリをランタイムに結合せず、OCI、クライアント、Linux 用ランタイムに再配布しない。各原文は Ubuntu の `/usr/share/doc/パッケージ名/copyright`。表は使用部分の代表的な許諾を記す。

| パッケージ | ソース | 版 | 使用部分の条件 | 許諾文と著作権表示の SHA-256 |
|---|---|---|---|---|
| libaudit1 | audit | 1:3.1.2-2.1build1.1 | LGPL-2.1（libaudit） | `6c7011e93f643b112c4cc3622131e28a30477afad6c4f5efe466b13aa7f603cc` |
| libc6 | glibc | 2.39-0ubuntu8.9 | LGPL-2.1+ | `d3c95b56fa33e28b57860580f0baf4e4f4de2a268a2b80f1d031a5191bade265` |
| libcap-ng0 | libcap-ng | 0.8.4-2build2 | LGPL-2.1+ | `567997de097e3738564c90e6fe13343b2daae21a7926d6fb161df41322c1840b` |
| libcom-err2 | e2fsprogs | 1.47.0-2.4~exp1ubuntu4.1 | e2fsprogs (com_err) | `1ca415a294c0e56958c4f795b3f1f69ea3479bca53d7811f5cdd020a258949db` |
| libcrypt1 | libxcrypt | 1:4.4.36-4build1 | LGPL-2.1+ ほか | `5a5e7ca0e9f3f9679977e3a3e9ede45ad92885a3297ea78e766979f9866c5a16` |
| libgssapi-krb5-2 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libk5crypto3 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libkeyutils1 | keyutils | 1.6.3-3build1 | LGPL-2+ | `c62fe37d22203046611112bc10a9e03a39a7f73bec1b061e7c615326166d9ff5` |
| libkrb5-3 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libkrb5support0 | krb5 | 1.20.1-6ubuntu2.10 | MIT ほか | `936728f4181718f42951b881c1e8f1386bf6b2723c4fbc533c374d6f42c71816` |
| libpam0g | pam | 1.5.3-5ubuntu5.6 | BSD-3-Clause or GPL | `9596b9028339d66c285422237728d6170e1e29d0b0d9adf0e9f1bda82e2391ce` |
| libpcre2-8-0 | pcre2 | 10.42-4ubuntu2.1 | BSD-3-Clause ほか | `030511beb4d9d620ad09914c369c36ec0528dcf301d1923cc643c948ee7c6a38` |
| libselinux1 | libselinux | 3.5-2ubuntu2.1 | Public domain（ライブラリ） | `864f1bb189f609075d580b8c4aada16d85a44546884f1687989e1cacc8c56751` |
| libssl3t64 | openssl | 3.0.13-0ubuntu3.16 | Apache-2.0 | `6a7da622fe0637a334d2a8fc470852d2ffb77d9a2b2f930f854e32a41ad6ef35` |
| openssh-client | openssh | 1:9.6p1-3ubuntu13.19 | OpenSSH、BSD の各条項、改変表示等 | `b6be93136b065505bf4fa315914a8c31c2a07865e7b5152dc1cbca324d86c860` |
| util-linux | util-linux | 2.39.3-9ubuntu6.5 | GPL-2+ ほか（setpriv） | `3492fb92cb56cf517d9a899828b4f989038421a38736e49e5525ffbd33196eab` |
| zlib1g | zlib | 1:1.3.dfsg-3.1ubuntu2.1 | Zlib | `9e5b96d63773a5d177ba264254390f792be07e41748ebd94730981c6cac31cc6` |

### アプリ選択後の画素照合

2026-12-28、同じ手元の x86-64 比較環境と FreeRDP 3.33.1 で、`new desk` の認証後の 27 画面を照合した。[操作試験](../tests/appdesk-ui) の初回の操作順に合わせ、一覧、メモ帳と電卓の個別起動、日本語、計算、コピー、貼り付け、再読込の拒否、保存、窓の破棄と再作成、最大化、復元、ゼロ除算、桁あふれ、負の結果までを確認。1024 × 384 は [直接表示の SHA-256](../tests/appdesk/frames.sha256)、下の 48 行は操作欄の SHA-256 と全件一致した。日付を含むカレンダーの試験は [自作 RDP クライアント](../tests/rdp/appdesk.cjs) で別途行った。FreeRDP のライブラリや実行ファイルは本体、CI、配布物に含めない。

## Fast-Path 入力の確認

2026-12-28、Linux x86-64。上記と同じ FreeRDP 3.33.1 の試験用クライアントを使い、サーバー側で Fast-Path 入力の受信を確認した。アプリ選択、電卓の答えの転記、保存、再読込、操作欄からの最大化と復元を含む 27 画面が従来の画素と一致した。Windows 標準クライアントでの到達点とは別に記録する。

[入力の自動試験](../tests/rdp/fast.cjs) で同じイベントを 1 パケットにまとめたときのバイト数を測った。TLS、SSH、TCP、IP の費用と返送する画像は含まない。キーの押下と解放をまとめるかどうかはクライアントによって異なる。

| 操作 | イベント数 | 低速パス | Fast-Path |
|---|---:|---:|---:|
| キー押下 | 1 | 48 | 4 |
| 左ボタンの押下と解放 | 2 | 60 | 16 |
| 試験用の 32 桁と Enter | 65 | 817 | 134 |
| Ctrl+A、日本語 8 文字、Ctrl+S | 16 | 229 | 43 |

すべての分割位置で TPKT と混ぜた試験データを受信し、1 バイトずつの分割、件数 15/16、サイズ指定の 1/2 バイト境界、255 件を試した。認証前に有効なコードと確定キーを置き、同一パケットの末尾に未知のイベントを加えた試験ではゲストに接続しなかった。実行中に試験用シェルを編集した回は末尾の読み取りで失敗したため、同じ手順を先頭から再実行した。

## Fast-Path 画像更新の確認

2026-12-28。手元の x86-64 で FreeRDP 3.33.1 が Fast-Path 入力と出力、圧縮ヘッダーの省略を選んだ。認証後にアプリと操作欄を合わせた 27 画面を従来の画素と照合した。[自動試験](../tests/rdp/frames.cjs) では二つの出力機能の 4 通り、16 / 24 ビット、無圧縮と RLE の選択、短い長さと長い長さ、途中で変わる行を別々に確認する。

以下は単色の 1024 × 384 画像と、1 ピクセルだけ変更して 32 × 4 の矩形を更新した場合の実測バイト数。24 ビット、RLE、RDP ヘッダー込み。TLS とそれより外側の通信は含まない。実作業での圧縮率は表示内容による。

| 更新 | 従来 | Fast-Path | 圧縮ヘッダー省略 | 両方 |
|---|---:|---:|---:|---:|
| 全画面 | 4,837 | 4,810 | 4,069 | 4,042 |
| 部分更新 | 85 | 58 | 77 | 50 |

自作試験クライアントが最初は機能通知の引数を初期設定側に付けて停止した。Confirm Active を送る関数に直した。直接の画像復号に加え、TLS 接続でログイン、入力、保存、再認証、再開を検査する。

## 広いアプリ一覧と標準クライアントの比較条件（2026-12-28）

`desk720` のアプリ領域は 1024 × 720 です。下の 48 行はランタイム側の操作欄です。[GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics) の SM_CXSCREEN と SM_CYSCREEN で各 PE が配置を選び、[CreateWindowExW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowexw) に渡します。同じ PE を高さ 384 にも使います。[RDP 接続プロパティ](https://learn.microsoft.com/en-us/azure/virtual-desktop/rdp-properties) と [mstsc のオプション](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/mstsc) の公開版を同日に確認しました。`InchikiBox-768.rdp` は通常版から `desktopheight` だけを変更した CRLF のファイルで、SHA-256 は `45e552c219851b3c3eac415183af0c711c862d05dcde63f2a4b0cb46fcaad61c` です。

高さは起動時に固定します。専用の `display720` ソケット、行差分の形式 3、独立した保存ディレクトリを使います。行差分を一度に 96 矩形まで処理し、全体の変更も複数回に分けて送ります。初回の試験で起動時にスタック全体が仮想メモリへ計上され、32 MiB の上限に達しました。[Linux の資源制限](https://man7.org/linux/man-pages/man2/getrlimit.2.html) に従い、高い画面では子の起動前にスタック上限も 2 MiB 以下にします。追加の窓の描画領域は必要時に割り当て、メニューの一時領域も制限します。

Linux x86-64 上でこのページの比較専用 FreeRDP 3.33.1 に 1024 × 768 を指定し、接続コードの入力画面、窓の切替、メモ帳の最下行、保存、カレンダーを含む 18 画面を照合しました。操作欄を含む画面を試験用クライアントと比較し、アプリ部分は直接の描画結果とも比較しました。`tests/appdesk-ui --tall` は両 ISA の役割を入れ替えて保存、終了、再読込を検査し、`tests/rdp-check` は 16、24 ビットで画面右下までの更新と再接続を試します。`mstsc.exe` の実画面到達は別に判定します。

### 標準クライアントが TLS のあとに切れる場合

2026-12-28。[Windows 11 ARM64 の補助比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52310686103/job/161780230110) で mstsc.exe 10.0.26100.8875 は直接指定で TLS 1.3 と 1.2 が成立し、GCC 設定の受信前に接続が切れた。設定ファイルでは TCP に到達しなかった。イベント 226 の 0x80004005 だけから原因を断定できない。

使い捨ての比較環境で `tests/rdp-windows.ps1` が [補助試験](../tests/rdp-activex.ps1) を起動する。標準クライアント本体とは別に、インストール済みの [MsRdpClient10](https://learn.microsoft.com/en-us/windows/win32/termserv/msrdpclient10) に [サーバー認証必須](https://learn.microsoft.com/en-us/windows/win32/termserv/imsrdpclientadvancedsettings4-authenticationlevel) と [CredSSP 有効](https://learn.microsoft.com/en-us/windows/win32/termserv/imsrdpclientadvancedsettings6-enablecredsspsupport) を設定して読み戻す。対象は親が確保した 127.0.0.1 の 1 接続のみ。再接続、ドライブ、印刷、スマートカード、クリップボードの転送を切る。信頼ストアとポリシーは変更しない。自動入力、警告の承認、ユーザー名の指定は行わない。

[イベント](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscaxevents-interface) の番号は端末の型ライブラリから得る。[切断理由](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscaxevents-ondisconnected) と [拡張理由](https://learn.microsoft.com/en-us/windows/win32/termserv/imsrdpclient-extendeddisconnectreason)、致命的エラーの番号を記録する。未通知の reason と fatal は -1、準備できなければ unavailable。標準エラーや想定外の文字列は記録しない。ActiveX の結果は mstsc.exe の診断を補うための参考で、画面表示の合否には使用しない。いずれも GCC 受信までに切断し、セッション確立と資格情報の送信には進まない。

2026-12-28。[ccee2692 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52320174932/job/161812605539) では ActiveX の TCP 接続がなく、接続中と接続済みの通知なしで切断理由 1、拡張理由 0 を得た。ローカルの切断通知だけでは初期化時のイベントと接続試行を区別できない。

補助試験は初期化中の切断理由を prior に保存して観測欄を消去する。[Connected](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscax-connected) の値を接続前、Connect から戻った直後、観測終了時の順で出力する。0 は未接続、1 は接続済み、2 は接続中。[警告](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscaxevents-onwarning) と [ログオンエラー](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscaxevents-onlogonerror) は最後の数値を記録する。未受信は none とし、負のエラー番号と区別する。認証警告の [表示](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscaxevents-onauthenticationwarningdisplayed) と [終了](https://learn.microsoft.com/en-us/windows/win32/termserv/imstscaxevents-onauthenticationwarningdismissed) はイベントの有無だけを記録する。表示や終了は認証成功を意味しない。想定外の値や追加行は Linux 側の `--self` でも拒否を確認する。

[2a2911d3 の Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52325208410/job/161829811830) で ActiveX は prior=-1、状態は 0、0、0。警告とログオンエラーの通知、認証警告の表示と終了通知はなく、理由 1 で TCP より前に終了した。mstsc.exe を直接指定したときは TLS 1.2 と 1.3 とも成立後に GCC より前でリセット。Schannel による同じサーバーへの補助試験は両版とも GCC に到達。ActiveX 側と同じ切断原因とは断定できない。

[Windows 11 ARM64 26200.10251 での追加比較](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52320174932/job/161812605467) でも ActiveX は connecting=0、connected=0、reason=1、extended=0、fatal=-1、transport=none。TCP の前で止まっており描画や操作は未検証。対象の日本語版 26H2 と分けて扱う。

### 接続回数とサーバー名

2026-12-29。[4a360f27、Windows Server 2025 x64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52415676104/job/162138486689) の mstsc.exe 10.0.26100.33158 を比較。直接指定の public、public768 の試行は TLS まで、各 1 接続で重複拒否 0、GCC 前に切断。ファイル指定は 2 種類とも 0 接続。Schannel で証明書を固定した独立の対照だけが TLS 1.2 と 1.3 で合成した GCC を送れた。再試行の待ち時間内に 2 本目を使ったという証拠は得られなかった。デスクトップ操作は未検証。

次の比較として ipcn を追加。新しい一時証明書で共通名を 127.0.0.1 とし、通常の localhost と同じ IP と DNS のサブジェクト代替名、鍵用途、暗号化設定、直接指定の表示サイズを用いる。配布版サーバーの既定の共通名は変更しない。Linux の `tests/rdp/observer.cjs --self` は 6 試行すべて GCC に到達。別途 `tests/rdp/proof.cjs --self` と `tests/rdp/refusal.cjs` を確認。

参照側では [Microsoft の TerminalServer ADMX](https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-admx-terminalserver#ts_server_auth) のサーバー認証と、[未署名 RDP ファイルのポリシー](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remotepc/manage-rdp-file-security-settings-with-group-policy) に限り、比較機のインストール済みテンプレートとの対応を確認して読み取る。`absent` は対象値がない場合、`no-template` と `unavailable` は判定できなかった場合。未設定でも [Windows のファイル起動時の警告](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remotepc/understanding-security-warnings) がなくなるとは限らない。ダイアログ、ポリシー、証明書ストアを操作しない。

[393260cd の Windows 11 ARM64](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52409479238/job/162117661461) でも直接指定は TLS の後、GCC 前に切断した。2.5 秒間の待ち時間に追加の接続はなく、ファイル指定は 2 種とも TCP 接続がなかった。

[146e24f0 の Windows Server 2025](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52419144068/job/162150326071) で認証と未署名ファイルのポリシー値 3 件はすべて absent。ipcn は 441 ms で TCP、443 ms で X.224、452 ms で TLS 1.3 に到達し 486 ms で ECONNRESET。GCC 未到達。接続数 1 で、証明書の共通名を接続先の IP に合わせても解消しなかった。ファイル指定の 2 条件は TCP 未到達。標準クライアントでの表示やログインは未検証。

### 観測に使ったリーフの検査

2026-12-29。[Windows 11 ARM64、b6896174](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52419576513/job/162151787372) で 3 個のポリシー値は absent、ipcn は 220 ms で TCP、221 ms で X.224、228 ms で TLS 1.3、254 ms で切断した。英語版 25H2 26200.10251。GCC、対話操作は未確認。

[Windows Server の RDS 証明書要件](https://learn.microsoft.com/en-us/windows-server/remote/remote-desktop-services/remote-desktop-services-certificates) と [.NET 10 のチェーン設定](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.trustmode?view=net-10.0) に基づく対照を追加した。直接指定 4 回で実際に用意した公開リーフの DER だけを匿名パイプで [rdp-chain.ps1](../tests/rdp-chain.ps1) に渡す。[MatchesHostname](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509certificate2.matcheshostname?view=net-10.0) で SAN の IP、localhost、一致しない名前を照合し、[ApplicationPolicy](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.applicationpolicy?view=net-10.0) を Server Authentication に限定する。システム既定、当該証明書だけをアンカーとする比較、隣の試行の証明書だけをアンカーとする比較の 3 通り。[証明書のダウンロード](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.x509certificates.x509chainpolicy.disablecertificatedownloads?view=net-10.0) を無効にして失効はキャッシュを使う。OS の信頼ストア、mstsc の検証方法や設定には触れない。

[Schannel のイベント](https://learn.microsoft.com/en-us/previous-versions/windows/it-pro/windows-server-2012-r2-and-2012/dn786445%28v%3Dws.11%29) と CAPI2 の有効な既存ログから起動以後かつ該当プロセス ID に限って最大 32 個の数値 ID を調べる。本文、ユーザー名、他プロセスのイベントは記録しない。無効のログは有効化しない。独立のチェーン検査や該当イベントがないことだけでクライアントの判断や切断原因を断定できない。

Linux x86-64 の `tests/rdp/observer.cjs --self` は 4 証明書の署名、別鍵での拒否と SAN を照合し、再接続試験を含む 6 回で GCC に到達。`tests/rdp/proof.cjs --self` の証明書固定と別リーフ拒否、`tests/rdp/refusal.cjs` の 12 接続解放も通過。

### Windows 既定の信頼判定と管理証明書

2026-12-29。[Windows Server 2025 x64、17668e53](https://github.com/IPA-CyberLab/IPA-RS-InchikiBox/actions/runs/52426157256/job/162174086698)。直接指定の TLS 1.3 と 1.2、768 行、IP 共通名の各観測に使用した 4 枚が名前一致、通常のチェーン検証は UntrustedRoot、試験側でその 1 枚だけを照合した場合は Valid、他の照合用リーフは UntrustedRoot。mstsc は全 4 試行で TLS 以降、初期設定前にリセット。該当プロセスの Schannel イベントなし、CAPI2 は無効。証明書の信頼失敗が切断の唯一の原因とまでは判断できない。

[管理証明書の起動経路](rdp.md#組織が管理するサーバー証明書) は新しい比較用の選択肢。手元の Linux x86-64、Node 24.21.0 の比較用クライアントで専用の試験ルート 1 枚をその接続だけに使用した。中間証明書をサーバーから受け取り TLS と指紋の照合、アプリ操作と保存、切断、1024×432 と 1024×768 の再接続・再起動、旧コードと通常モードへの切替の拒否を確認。自己署名、鍵不一致、用途・IP・期間の誤り、鍵の欠落、緩い権限、リンク、異なる発行元の拒否も検査した。Linux では `tests/rdp-check` と `tests/rdp-link` を通過。管理用のテストは `tests/rdp-package` 内で隔離した展開先を使う。Windows の実際の組織証明書、失効サービス、mstsc での操作到達は未検証。
