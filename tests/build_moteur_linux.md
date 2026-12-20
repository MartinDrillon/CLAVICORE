# Procédure de build — firmware Moteur (Linux)

Note à l'usage des agents (Codeur, Validateur) et des humains du projet pour
générer **`build/moteur/moteur.elf`** sous Linux. La carte Moteur (RP2354B) n'a
**ni port USB ni mode BOOTSEL** : le firmware est flashé par **SWD** avec
OpenOCD (§4). Le CMake Moteur ne produit **aucun `.uf2`** (pas d'appel à
`pico_add_extra_outputs()`), seulement le `.elf`.

Toutes les commandes ci-dessous partent de la racine `clavicore/`.

## 1. Prérequis

Identiques au Clavier ([`build_clavier_linux.md`](build_clavier_linux.md) §1) :

```bash
sudo apt update && sudo apt install -y \
  build-essential cmake ninja-build git python3 pkg-config \
  libusb-1.0-0-dev libudev-dev picocom
```

- **CMake** ≥ 3.13 et **Ninja**.
- **Pico SDK 2.3.1** :

  ```bash
  export PICO_SDK_PATH="$HOME/.pico-sdk/sdk/2.3.1"
  ```

- **Arm GNU Toolchain 14.2 rel1** : `bin/` dans le `PATH`, puis vérifier
  `arm-none-eabi-gcc --version` (14.2 rel1 attendu).
- **Sous-module can2040** (obligatoire, la configuration échoue explicitement
  sinon) :

  ```bash
  git -C clavicore submodule update --init --recursive
  ```

- **OpenOCD récent avec support RP2350** (`interface/cmsis-dap.cfg` et
  `target/rp2350.cfg` disponibles) et sonde **CMSIS-DAP** (Raspberry Pi Debug
  Probe ou Pico Picoprobe). Si `target/rp2350.cfg` manque, mettre OpenOCD à
  jour (version Raspberry Pi récente ou build récent).
- `PICO_BOARD` vaut **`moteur_rp2354b`** par défaut
  (`firmware/moteur/CMakeLists.txt:11-13`, en-têtes dans
  `firmware/moteur/boards/`) : **ne pas** passer `-DPICO_BOARD=pico2`.

## 2. Configuration (dossier neuf `build/moteur`)

```bash
cmake -S firmware/moteur -B build/moteur -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=moteur_rp2354b \
  -DPICO_SDK_PATH="$PICO_SDK_PATH"
```

`-DPICO_BOARD=moteur_rp2354b` est déjà la valeur par défaut du `CMakeLists.txt`
(elle peut être omise). Configurer dans un dossier `build/moteur` neuf, ou
supprimer l'ancien après déplacement du dépôt (caches CMake à chemins absolus).

## 3. Build

```bash
cmake --build build/moteur
ls -l build/moteur/moteur.elf                # artefact attendu (pas de .uf2)
```

Rediriger les sorties volumineuses vers un fichier de log et n'en extraire que
les erreurs et le résumé. Options : `MOTEUR_ENABLE_CLOCK_TEST=ON` et
`MOTEUR_DIAG_TRACE=ON` par défaut (`firmware/moteur/CMakeLists.txt`).

## 4. Flash SWD (action humaine, jamais automatique)

Le flash est **une action humaine, jamais automatique** ; aucun agent ne flashe
une carte. Câblage SWD : `SWCLK` = GPIO33 (`/SDCLK`), `SWDIO` = GPIO34
(`/SWDIO`), **GND obligatoire** ; `RUN` = GPIO35 (optionnel, reset). Ne jamais
relier le 3V3 du probe à `3.3VIN` si la carte a sa propre alimentation.
Pendant le flash : carte alimentée par son régulateur, **24 V coupé ou
solénoïdes débranchés** ; remettre le 24 V après le flash.

Règles **udev CMSIS-DAP** pour un accès sans root (sonde Debug Probe
`2e8a:000c`), dans `/etc/udev/rules.d/60-cmsis-dap.rules` :

```udev
SUBSYSTEM=="usb", ATTR{idVendor}=="2e8a", ATTR{idProduct}=="000c", MODE="0666"
```

Recharger : `sudo udevadm control --reload-rules && sudo udevadm trigger`
(adapter VID/PID à une autre sonde CMSIS-DAP).

Flash (depuis `clavicore/`) :

```bash
openocd -f interface/cmsis-dap.cfg -f target/rp2350.cfg \
  -c "adapter speed 5000" \
  -c "program build/moteur/moteur.elf verify reset exit"
```

Si OpenOCD ne trouve pas ses scripts : ajouter
`-s /usr/share/openocd/scripts`. Sortie attendue : `** Programming Finished **`,
`** Verified OK **`, `** Resetting Target **`. En cas d'erreurs sporadiques,
descendre `adapter speed` à `1000` puis `500`. Effacement complet éventuel :
`-c "init; flash erase_sector 0 0 last; exit"`.

Dépannage : `No CMSIS-DAP device` / `DAP init failed` → probe non vu, carte non
alimentée, GND absent ou SWCLK/SWDIO inversés (pins 33/34) ; `target not found`
/ `unknown flash` → OpenOCD sans support RP2350 complet.

## 5. Tests hôte

```bash
tests/host/run_host_tests.sh
```

12 tests hôtes compilés avec `gcc -std=c11 -Wall -Wextra -Werror -pedantic`
dans `build/host_tests/`, arrêt au premier échec. Les tests compilent
`firmware/moteur/src/ipropi_ohm.c` mais **pas** le reste du Moteur : ils ne
remplacent pas le build (§3).

## 6. Console

La carte Moteur n'a ni port USB ni console UART. La console CDC décrite dans
[`build_clavier_linux.md`](build_clavier_linux.md) §6 concerne le Clavier.

## 7. Anomalie préexistante (non Linux, non corrigée ici)

`firmware/moteur/CMakeLists.txt` déclare une cible manuelle `moteur_pinmap`
qui génère `src/hal/pinmap.generated.h` (`Netlist/netlist_to_pinmap.py`), mais
ce fichier est **absent** du dépôt. Le build normal n'en dépend pas (les GPIO
sont figés dans `src/config.h`) ; ne pas lancer cette cible et ne pas corriger
l'anomalie dans le cadre de ce document.
