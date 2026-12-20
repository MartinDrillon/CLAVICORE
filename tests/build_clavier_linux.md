# Procédure de build — firmware Clavier (Linux)

Note à l'usage des agents (Codeur, Validateur) et des humains du projet pour
construire le firmware **Clavier** (RP2350, USB natif) sous Linux.

- Artefact : `build/clavier/clavier.uf2`, copié en mode BOOTSEL (§4).
- Le firmware **Moteur** (RP2354B, sans USB) est couvert par
  [`build_moteur_linux.md`](build_moteur_linux.md) : `build/moteur/moteur.elf`,
  flash SWD avec OpenOCD.

Toutes les commandes ci-dessous partent de la racine `clavicore/`.

## 1. Prérequis

Paquets (Debian/Ubuntu ; adapter les noms sur une autre distribution) :

```bash
sudo apt update && sudo apt install -y \
  build-essential cmake ninja-build git python3 pkg-config \
  libusb-1.0-0-dev libudev-dev picocom
```

- **CMake** ≥ 3.13 et générateur **Ninja** (`cmake --version`, `ninja --version`).
- **Pico SDK 2.3.1** :

  ```bash
  export PICO_SDK_PATH="$HOME/.pico-sdk/sdk/2.3.1"
  ```

- **Arm GNU Toolchain 14.2 rel1** : ajouter le dossier `bin/` de la toolchain
  au `PATH`, puis vérifier :

  ```bash
  arm-none-eabi-gcc --version   # 14.2 rel1 attendu
  ```

  Le build hôte du SDK (`picotool`, `pioasm`) utilise `gcc`/`g++` natifs
  fournis par `build-essential`.
- **Sous-module can2040** (obligatoire, la configuration échoue sinon) :

  ```bash
  git -C clavicore submodule update --init --recursive
  ```

- **Console CDC** : `picocom` (ou `tio`/`screen`) pour `/dev/ttyACM0`,
  voir §6.

## 2. Configuration (dossier neuf `build/clavier`)

```bash
cmake -S firmware/clavier -B build/clavier -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico2 \
  -DPICO_SDK_PATH="$PICO_SDK_PATH"
```

Configurer dans un dossier `build/clavier` neuf (ou supprimer l'ancien après
changement d'emplacement du dépôt : les caches CMake contiennent des chemins
absolus, seul du code source régénérable y figure).

## 3. Build

```bash
cmake --build build/clavier                  # sortie incrémentale
ls -l build/clavier/clavier.uf2              # artefact attendu
```

Rediriger les sorties volumineuses vers un fichier de log (`> build/clavier/build.log 2>&1`)
et n'en extraire que les erreurs et le résumé. Ninja affiche `no work to do`
quand rien n'a changé ; supprimer l'objet concerné pour forcer une recompilation.

Options de build actives par défaut pendant le bring-up :
`CLAVIER_SELFTEST_CALIBRATION=ON`, `CLAVIER_CDC_CONSOLE=ON`,
`CLAVIER_DIAG_DEFAULT_LEVEL=1`, `CLAVIER_DIAG_TRACE=ON`
(`firmware/clavier/CMakeLists.txt`). Elles se règlent via `-D<OPTION>=...` à la
configuration (ADR-0009 §7/§9, ADR-0025 §8).

## 4. Tests hôte

```bash
tests/host/run_host_tests.sh
```

Le script compile et exécute les 12 tests hôtes (`gcc -std=c11 -Wall -Wextra
-Werror -pedantic`) dans `build/host_tests/` et s'arrête au premier échec
(compilation ou exécution). Équivalent Linux de `tests/host/run_host_tests.ps1`.
Aucun test hôte ne remplace un build complet.

## 5. Flash du Clavier (action humaine)

Le flash est **une action humaine, jamais automatique** ; aucun agent ne flashe
une carte.

1. Placer le Pico 2 en mode **BOOTSEL** (maintenir `BOOTSEL` au branchement
   USB) : un volume `RPI-RP2` est monté.
2. Copier l'UF2 sur le point de montage (adapter au chemin local) :

   ```bash
   cp build/clavier/clavier.uf2 /media/$USER/RPI-RP2/
   ```

La carte redémarre en firmware utilisateur. Le Clavier peut aussi être flashé
par SWD avec OpenOCD (même sonde que le Moteur, câblage et commande dans
`build_moteur_linux.md` §4, en remplaçant l'ELF par `build/clavier/clavier.elf`
si un ELF est produit).

## 6. Console CDC (`/dev/ttyACM0`)

Le Clavier expose une console CDC sur le port USB composite (VID `0xCAFE`,
PID `0x4012`). Ajouter l'utilisateur au groupe du port série puis ouvrir :

```bash
sudo usermod -aG dialout "$USER"     # ou groupe uucp selon la distribution
# fermer puis rouvrir la session pour appliquer le groupe
ls /dev/ttyACM*                      # généralement /dev/ttyACM0
picocom -b 115200 /dev/ttyACM0       # quitter : Ctrl-A puis Ctrl-X
```

Règle udev optionnelle (nom stable et accès par groupe) dans
`/etc/udev/rules.d/70-clavicore-cdc.rules` :

```udev
SUBSYSTEM=="tty", ATTRS{idVendor}=="cafe", ATTRS{idProduct}=="4012", MODE="0660", GROUP="dialout", SYMLINK+="clavicore-cdc"
```

Recharger ensuite : `sudo udevadm control --reload-rules && sudo udevadm trigger`.

## 7. Hors couverture

Les procédures de banc (PROBE 5 ms, estimation ohmique, tri des bobines,
résolution de notes bout en bout) restent décrites dans `tests/historique/`.
