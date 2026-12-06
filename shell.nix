{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  buildInputs = with pkgs; [
    raylib
    pkg-config
    gnumake
    gcc
  ];

  shellHook = ''
    echo "=== Drone Simulation: Raylib build environment ==="
    echo "raylib version: $(raylib --version 2>/dev/null || pkg-config --modversion raylib)"
    echo "Use 'make' to build or 'make run' to build and launch."
  '';
}
