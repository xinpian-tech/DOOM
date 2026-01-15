{ lib, stdenv, fetchurl, toolchain, crossTarget, texinfo }:

stdenv.mkDerivation rec {
  pname = "newlib-riscv32";
  version = "4.4.0.20231231";

  src = fetchurl {
    url = "ftp://sourceware.org/pub/newlib/newlib-${version}.tar.gz";
    sha256 = "sha256-DBZqOeG/CVHfr81olJ/g5LbTZYCB1igvOa7vxjEPLxM=";
  };

  nativeBuildInputs = [
    toolchain.clang
    toolchain.lld
    toolchain.llvm
    texinfo
  ];

  configureFlags = [
    "--target=${crossTarget.triple}"
    "--disable-newlib-supplied-syscalls"
    "--enable-newlib-reent-small"
    "--disable-newlib-fvwrite-in-streamio"
    "--disable-newlib-fseek-optimization"
    "--disable-newlib-wide-orient"
    "--enable-newlib-nano-malloc"
    "--disable-newlib-unbuf-stream-opt"
    "--enable-lite-exit"
    "--enable-newlib-global-atexit"
    "--disable-newlib-multithread"
    "--disable-nls"
    "--enable-newlib-io-c99-formats"
    "--enable-newlib-io-long-long"
  ];

  preConfigure = ''
    # Disable auto-vectorization since QEMU rv32 doesn't fully support vector extension
    export CC_FOR_TARGET="${toolchain.clang}/bin/clang --target=${crossTarget.triple} -march=${crossTarget.arch} -mabi=${crossTarget.abi} -ffreestanding -fno-tree-vectorize -fno-vectorize -fno-slp-vectorize"
    export AS_FOR_TARGET="${toolchain.llvm}/bin/llvm-as"
    export AR_FOR_TARGET="${toolchain.llvm}/bin/llvm-ar"
    export RANLIB_FOR_TARGET="${toolchain.llvm}/bin/llvm-ranlib"
    export READELF_FOR_TARGET="${toolchain.llvm}/bin/llvm-readelf"
    export STRIP_FOR_TARGET="${toolchain.llvm}/bin/llvm-strip"
  '';

  dontDisableStatic = true;
  hardeningDisable = [ "all" ];

  meta = with lib; {
    description = "C library for embedded systems (RISC-V 32-bit baremetal)";
    homepage = "https://sourceware.org/newlib/";
    license = licenses.gpl2Plus;
    platforms = platforms.all;
  };
}
