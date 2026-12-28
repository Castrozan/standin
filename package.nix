{
  lib,
  stdenv,
  bash,
  python312,
}:
stdenv.mkDerivation {
  pname = "standin";
  version = "0.1.0";

  src = lib.fileset.toSource {
    root = ./.;
    fileset = lib.fileset.unions [
      ./launcher
      ./scripts
    ];
  };

  buildPhase = ''
    runHook preBuild
    $CC -O2 -Wall -Wextra -Werror launcher/launcher.c -o standin-launcher
    runHook postBuild
  '';

  installPhase = ''
    runHook preInstall
    install -D standin-launcher $out/libexec/standin-launcher
    mkdir -p $out/share/standin $out/bin
    cp -r scripts/standin_cli $out/share/standin/
    cat > $out/bin/standin <<EOF
    #!${bash}/bin/bash
    export STANDIN_LAUNCHER=$out/libexec/standin-launcher
    export PYTHONPATH=$out/share/standin
    exec ${python312}/bin/python3 -m standin_cli "\$@"
    EOF
    chmod +x $out/bin/standin
    runHook postInstall
  '';

  meta = {
    description = "Faster programs behind the commands you already type";
    homepage = "https://github.com/Castrozan/standin";
    license = lib.licenses.mit;
    mainProgram = "standin";
    platforms = lib.platforms.unix;
  };
}
