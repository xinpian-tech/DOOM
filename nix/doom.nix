{ lib, stdenv, meson, ninja, toolchain, newlib, crossTarget, doomWad }:

stdenv.mkDerivation rec {
  pname = "doom-baremetal";
  version = "1.10-rv32";

  src = ./..;

  nativeBuildInputs = [
    meson
    ninja
    toolchain.clang
    toolchain.lld
    toolchain.llvm
  ];

  # Cross-compilation setup
  preConfigure = ''
    export CC="${toolchain.clang.cc}/bin/clang"
    export AR="${toolchain.llvm}/bin/llvm-ar"
    export RANLIB="${toolchain.llvm}/bin/llvm-ranlib"
    export STRIP="${toolchain.llvm}/bin/llvm-strip"
    export OBJCOPY="${toolchain.llvm}/bin/llvm-objcopy"
    export PATH="${toolchain.lld}/bin:$PATH"

    # Generate cross-file with absolute paths
    # Use unwrapped clang to avoid Nix wrapper issues with cross-compilation
    cat > cross-file.ini << 'CROSSFILE'
[binaries]
c = '${toolchain.clang.cc}/bin/clang'
ar = '${toolchain.llvm}/bin/llvm-ar'
strip = '${toolchain.llvm}/bin/llvm-strip'
ranlib = '${toolchain.llvm}/bin/llvm-ranlib'
objcopy = '${toolchain.llvm}/bin/llvm-objcopy'

[built-in options]
c_args = ['--target=${crossTarget.triple}', '-march=${crossTarget.arch}', '-mabi=${crossTarget.abi}', '-ffreestanding', '-fno-builtin', '-Os', '-ffunction-sections', '-fdata-sections', '-DBAREMETAL', '-DRISCV32', '-Wno-implicit-function-declaration', '-Wno-int-to-pointer-cast', '-Wno-pointer-sign', '-I${newlib}/riscv32-none-elf/include']
c_link_args = ['--target=${crossTarget.triple}', '-fuse-ld=lld', '-nostdlib', '-Wl,--gc-sections', '-L${newlib}/riscv32-none-elf/lib']

[properties]
needs_exe_wrapper = true
skip_sanity_check = true

[host_machine]
system = 'none'
cpu_family = 'riscv32'
cpu = '${crossTarget.arch}'
endian = 'little'
CROSSFILE
  '';

  mesonFlags = [
    "--cross-file=cross-file.ini"
    "-Dnewlib_path=${newlib}"
    "-Dwad_path=${doomWad}"
  ];

  postBuild = ''
    # Generate binary and hex outputs
    ${toolchain.llvm}/bin/llvm-objcopy -O binary doom.elf doom.bin
    ${toolchain.llvm}/bin/llvm-objcopy -O ihex doom.elf doom.hex
  '';

  installPhase = ''
    runHook preInstall

    mkdir -p $out/bin
    cp doom.elf $out/bin/
    cp doom.bin $out/bin/ || true
    cp doom.hex $out/bin/ || true

    # Copy map file if generated
    cp doom.map $out/bin/ || true

    runHook postInstall
  '';

  # Disable hardening for baremetal
  hardeningDisable = [ "all" ];

  meta = with lib; {
    description = "DOOM for baremetal RISC-V 32-bit (rv32imacv)";
    homepage = "https://github.com/id-Software/DOOM";
    license = licenses.gpl2Plus;
    platforms = platforms.all;
  };
}
