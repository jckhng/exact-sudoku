# Building Exact Sudoku

Prerequisites:

- Docker
- `binfmt`/QEMU support for ARM containers, if building on x86

Build:

```sh
cd exact-sudoku
./docker_rebuild.sh
```

The script starts or reuses a persistent ARM builder container named `exact-sudoku-armhf-builder`, compiles the GTK2/Cairo binary, runs the smoke test, and packages the KUAL extension.
