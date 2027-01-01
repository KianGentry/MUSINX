<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./docs/banner-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="./docs/banner-light.png">
  <img alt="MUSINX" src="./docs/banner-dark.png">
</picture>

A RISC-V microkernel prototype, focused on minimalism.

```sh
./musinx       # build
./musinx boot  # build and boot in QEMU
./musinx test  # build and run the QEMU smoke test
```

## Documentation

- [Build, boot and test](docs/build.md)
- [Kernel design and interfaces](docs/kernel.md)

See [LICENSE](LICENSE) for licence terms.
