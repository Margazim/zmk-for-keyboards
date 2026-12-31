# Local NiceOLED copy

This shield source is vendored from `mctechnology17/zmk-nice-oled` at commit
`84a98807fd97f8930859d1eb633966aaec17b72a` (the fetched `main` revision used
when this copy was made). The upstream license is included in `LICENSE`.

The local copy is required because the Lily58 animation renderer and its custom
ZMK behavior are wired into the central and peripheral screen initializers.
`CMakeLists.txt`, `widgets/screen.c`, and `widgets/screen_peripheral.c` contain
the Lily58 integration. The display and status code otherwise comes from the
upstream snapshot. To update NiceOLED, compare this directory against a newer
upstream revision and preserve these three integration changes.
