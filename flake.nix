{
  description = "ESP32-C3 MP3 player";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.05";

  outputs = { nixpkgs, ... }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      espIdfRevision = "b774170ff46c393eeb5e495ea37936038d3f4f4f";
      espIdf = pkgs.fetchFromGitHub {
        owner = "espressif";
        repo = "esp-idf";
        rev = espIdfRevision;
        sparseCheckout = [ "components/bt" ];
        hash = "sha256-X1dRitmNG5BqPKZRvOPQl5408g1DZO3u1RKfyEmGulg=";
      };
    in
    {
      devShells.${system}.default = pkgs.mkShell {
        nativeBuildInputs = [
          pkgs.platformio
          pkgs.gcc
          pkgs.pkg-config
          pkgs.lv_font_conv
        ];
        buildInputs = [
          pkgs.SDL2
        ];
        IBM_PLEX = "${pkgs.ibm-plex}/share/fonts/truetype";
        ESP_IDF_BT = "${espIdf}/components/bt";
        ESP_IDF_REV = espIdfRevision;
      };
    };
}
