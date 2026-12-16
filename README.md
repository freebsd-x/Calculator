# Calculator

A calculator for FreeBSD-X: sums, functions, whole numbers as programs have them, and
units.

- Sums are read as they're written on paper: `-2^2` is −4, `2π` is 2×π, `200 + 10%` is
  220, `7 % 3` or `7 mod 3` is what's left over. A result goes on exactly: `1/3`, then
  `*3`, is 1.
- **Programmer**: 64 bits in base 16, 10, 8 and 2 at once, with `and`, `or`, `xor`,
  `not`, `<<` and `>>`; `0xff` and `0b101` work in any base.
- **Units**: length, weight, temperature, area, volume, speed and data.

What was worked out is kept, with the mode. Enter works the sum out; Esc empties it.

Part of **FreeBSD-X**, a GUI platform for FreeBSD. The full workspace is a
multi-repo project assembled with the [`repo`](https://gerrit.googlesource.com/git-repo)
tool:

```sh
repo init -u https://github.com/freebsd-x/manifest.git
repo sync
```

## License

Released under the MIT License — see [LICENSE](LICENSE).
