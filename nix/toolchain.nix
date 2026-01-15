{ pkgs, crossTarget }:

let
  llvmPackages = pkgs.llvmPackages;
in {
  clang = llvmPackages.clang;
  lld = llvmPackages.lld;
  llvm = llvmPackages.llvm;
  libclang = llvmPackages.libclang;
  compiler-rt = llvmPackages.compiler-rt;

  # Convenience wrapper for cross-compilation
  cc = pkgs.writeShellScriptBin "riscv32-clang" ''
    exec ${llvmPackages.clang}/bin/clang \
      --target=${crossTarget.triple} \
      -march=${crossTarget.arch} \
      -mabi=${crossTarget.abi} \
      "$@"
  '';
}
