build/inchiki --create-state "$volume"
open_apps x86_64 aarch64
expect_frame start
send 0 113
expect_frame edit
text 0 '予定メモ'
expect_frame type
postcard_disconnect
expect_frame resumed
click 1 68 250
expect_frame renamed
click 1 20 313
expect_frame editagain
send 0 8
expect_frame empty
send 0 13
expect_frame warning
send 0 27
expect_frame cancel
send 0 49
expect_frame via
stop
build/dirunit DeskLinks "$volume"
first=$(sha256sum <"$volume")
open_apps aarch64 x86_64
expect_frame reloaded
send 0 49
expect_frame launched
click 0 56 32
expect_frame focused
send 0 113
expect_frame compact
text 0 '仮の名前'
expect_frame scratch
send 0 27
expect_frame kept
stop
build/dirunit DeskLinks "$volume"
[[ "$first" == "$(sha256sum <"$volume")" ]]
echo "Shell link names, editor reconnect, persisted Japanese description and reversed guest launch passed"
