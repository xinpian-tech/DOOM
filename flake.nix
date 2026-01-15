{
  description = "DOOM for baremetal RISC-V 32-bit (rv32imacv)";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};

        # Cross-compilation target configuration
        crossTarget = {
          triple = "riscv32-none-elf";
          arch = "rv32imacv";
          abi = "ilp32";
        };

        # LLVM toolchain for cross-compilation
        toolchain = pkgs.callPackage ./nix/toolchain.nix {
          inherit crossTarget;
        };

        # newlib for the target
        newlib = pkgs.callPackage ./nix/newlib.nix {
          inherit toolchain crossTarget;
        };

        # DOOM baremetal package
        doom-baremetal = pkgs.callPackage ./nix/doom.nix {
          inherit toolchain newlib crossTarget;
        };

      in {
        packages = {
          default = doom-baremetal;
          inherit doom-baremetal newlib;
        };

        devShells.default = pkgs.mkShell {
          nativeBuildInputs = [
            toolchain.clang
            toolchain.lld
            toolchain.llvm
            pkgs.meson
            pkgs.ninja
            pkgs.python3
          ];

          shellHook = ''
            export CC="${toolchain.clang}/bin/clang"
            export LD="${toolchain.lld}/bin/ld.lld"
            export AR="${toolchain.llvm}/bin/llvm-ar"
            export OBJCOPY="${toolchain.llvm}/bin/llvm-objcopy"
            export OBJDUMP="${toolchain.llvm}/bin/llvm-objdump"
            export RANLIB="${toolchain.llvm}/bin/llvm-ranlib"
            export STRIP="${toolchain.llvm}/bin/llvm-strip"

            export NEWLIB_PATH="${newlib}"

            echo "DOOM Baremetal RISC-V Development Environment"
            echo "Target: ${crossTarget.arch} (rv32imacv with Vector extension)"
            echo "Compiler: clang (LLVM)"
            echo "C Library: newlib at $NEWLIB_PATH"
            echo ""
            echo "Build with:"
            echo "  meson setup build --cross-file cross/riscv32-baremetal.ini"
            echo "  meson compile -C build"
          '';
        };
      }
    );
}
