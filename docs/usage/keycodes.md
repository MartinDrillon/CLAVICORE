# Keycodes — banque de comportements musicaux

Ce fichier est la **banque de comportements** du clavier : pour chaque keycode
non-note, ce que vous obtenez comme musicien quand vous le placez sur une touche.
Vous piochez dans cette banque et vous disposez les keycodes où vous voulez
dans le keymap (`firmware/clavier/src/keymap.c`, écriture directe
`[n] = ALT_B`) : **aucune position n'est imposée ni documentée ici**, vous les
déplacez à la volée. Ce fichier est tenu à jour à chaque évolution de la base
de keycodes.

- Fonctionnement logiciel (codage, kinds, ordre de résolution interne, états) :
  [keycodes-software.md](keycodes-software.md).
- Plusieurs touches pressées ensemble → un seul keycode : [combos.md](combos.md).

## Règles communes à tous les keycodes

- **Appui simple ou maintien.** `T_GLOB_*`, `T_OCT_*`, `UNTRANSPOSE`, `MAINT`,
  `GET_UID` agissent à l'appui seul. `ALT_*`, `CLE_*`, `TEMP_*`, `T_TEMP_*`
  sont des **modificateurs maintenus** : ils n'agissent que sur les notes
  **pressées pendant le maintien** ; pressés seuls, ils n'émettent aucune note.
- **Une note déjà tenue ne change jamais de hauteur.** Elle garde la hauteur
  entendue à son appui jusqu'à son relâchement, même si un modificateur est
  pressé ou relâché entre-temps.
- **Ordre d'application** sur chaque note pressée : armure / surcouche `ALT`
  d'abord, puis altération temporaire `TEMP`, puis les transpositions
  (persistantes `T_GLOB_*` / `T_OCT_*` et temporaires `T_TEMP_*` du côté de la
  touche).
- **Cumul.** Sur un même côté, les transpositions temporaires demi-ton et
  octave s'ajoutent entre elles (`T_TEMP_ST_L_UP` + `T_TEMP_OCT_L_UP` = +13
  demi-tons) et s'ajoutent aux transpositions persistantes sans les modifier.
- **Plage MIDI.** La hauteur finale est bornée à 0..127 : en butée, la note est
  saturée (0 ou 127), jamais rebouclée.

## Notes et cases libres

| Keycode | Comportement |
|---|---|
| `NONE` | Case libre : la touche n'émet rien. |
| `N_*` | Note fixe : la touche joue toujours cette note MIDI (ex. `N_DO4` = do4 = 60, `N_SOLD3` = sol#3 = 56). Comme toute note jouée, elle subit ensuite l'armure, les altérations et les transpositions en cours. |

## Altérations (armure, bémol / dièse)

| Keycode | Comportement |
|---|---|
| `ALT_B` | **Modificateur maintenu : bémol.** Chaque appui sur une note pendant le maintien **inverse la position de cette note avec celle de la note un demi-ton plus bas**, sur tout le clavier (toutes octaves) : `Mi ↔ Mi♭`. Exemple : Mi joué devient Mi♭, et Mi♭ joué devient Mi. Si la note un demi-ton plus bas n'est pas présente sur le clavier, la note pressée descend simplement d'un demi-ton (Mi → Mi♭). **Seconde pression sur la même note**, modificateur toujours maintenu : l'effet est annulé, Mi et Mi♭ reprennent leur position d'origine (leur hauteur d'armure si une armure est posée). Poser une nouvelle armure (`CLE_B`/`CLE_D`) efface tous ces échanges. Permet de « mettre à l'armure » une altération particulière. |
| `ALT_D` | Idem avec la note d'un demi-ton **plus haut** (dièse) : `Mi ↔ Fa` (Mi joué devient Fa = mi#, Fa joué devient Mi = fa♭). Mêmes règles de seconde pression et d'effacement par une nouvelle armure. |
| `CLE_B` | **Modificateur maintenu : armure de tonalité mineure.** Appui sur une touche blanche pendant le maintien : pose l'armure de la tonalité **mineure** ayant cette note pour tonique — la note tonique sonne toujours nature. Exemples : `do + CLE_B` → do mineur (mi, la et si joués bémols) ; `la + CLE_B` → la mineur (aucune altération). Touche noire pressée pendant le maintien : l'armure reste inchangée. L'armure **persiste** jusqu'à la prochaine armure ou `UNTRANSPOSE` : tant qu'elle est posée, chaque classe altérée échange sa naturelle avec son altération (en do mineur : `Mi ↔ Mi♭`, `La ↔ La♭`, `Si ↔ Si♭`). Une nouvelle armure efface les surcouches `ALT` en cours. |
| `CLE_D` | Idem avec la tonalité **majeure** de la tonique (ex. `ré + CLE_D` → ré majeur : fa# et do#). |
| `TEMP_B` | **Modificateur maintenu : altération temporaire « bémol »**, appliquée après l'armure et les surcouches `ALT`. Tant qu'il est tenu, **chaque note pressée est jouée un demi-ton plus bas, quelle que soit la touche (blanche ou noire)**. Exemples : `la→lab`, `fa→mi`, `fa#→fa`, `do#→do`. Au relâchement, les notes suivantes retrouvent leur hauteur normale (les notes déjà tenues la gardent). |
| `TEMP_D` | **Opposé exact de `TEMP_B`** : chaque note pressée est jouée **un demi-ton plus haut**, quelle que soit la touche. Exemples : `mi→fa`, `fa→fa#`, `do#→ré`, `sib→si`. Réversible au relâchement. |

## Transpositions

« Côté gauche / droit » désigne la moitié gauche ou droite du clavier (la
définition précise des positions concernées est dans
[keycodes-software.md](keycodes-software.md)).

| Keycode | Comportement |
|---|---|
| `T_GLOB_UP` | Appui simple : transpose **tout le clavier** d'un demi-ton vers le haut. Cumulatif : chaque appui ajoute +1 demi-ton. |
| `T_GLOB_DOWN` | Idem, −1 demi-ton. |
| `T_OCT_L_UP` / `T_OCT_L_DOWN` | Appui simple : ±1 octave sur les touches du **côté gauche** uniquement. Cumulatif. |
| `T_OCT_R_UP` / `T_OCT_R_DOWN` | Idem, côté **droit**. |
| `T_TEMP_ST_L_UP` | **Maintenu** : +1 demi-ton sur les notes pressées pendant le maintien, côté gauche. Réversible au relâchement. |
| `T_TEMP_ST_L_DOWN` | Idem, −1 demi-ton, côté gauche. |
| `T_TEMP_ST_R_UP` / `T_TEMP_ST_R_DOWN` | Idem, ±1 demi-ton, côté droit. |
| `T_TEMP_OCT_L_UP` / `T_TEMP_OCT_L_DOWN` | **Maintenu** : ±1 octave sur les notes pressées pendant le maintien, côté gauche. |
| `T_TEMP_OCT_R_UP` / `T_TEMP_OCT_R_DOWN` | Idem, côté droit. |
| `UNTRANSPOSE` | Remet à zéro toutes les transpositions **persistantes** (`T_GLOB_*`, `T_OCT_*`), l'armure et les surcouches `ALT`. N'annule pas une transposition temporaire `T_TEMP_*` encore maintenue. |

Règles des huit `T_TEMP_*` : sur un même axe (demi-ton ou octave) et un même
côté, si les deux directions sont maintenues en même temps, **la dernière
pressée gagne** ; au relâchement de celle-ci, l'autre reprend la main si elle
est encore tenue, sinon l'effet retombe à 0. En mode maintenance, les huit
sont suivis mais **sans effet**. Une note déjà tenue n'est pas modifiée.

## Fonctions spéciales

| Keycode | Comportement |
|---|---|
| `MAINT` | Appui simple : bascule le **mode maintenance** (assemblage / entretien des solénoïdes). Refusé si aucune table de commissioning valide ou si un auto-test est en cours. |
| `GET_UID` | Appui simple : demande aux cartes Moteur connectées leur identifiant (UID) et affiche la réponse sur le port série (PuTTY). |

## Routage et canaux MIDI (ADR-0032)

Keycodes de commande du MIDI **bidirectionnel** (USB + DIN). Comme `MAINT` ou
`GET_UID`, ils agissent **à l'appui simple** (pas de maintien) : un appui
bascule l'état pour les `ONOFF_*`, ou sélectionne le canal pour
`MIDI_LISTEN_*` / `MIDI_SEND_*`. Ils n'émettent aucune note et fonctionnent
aussi en sortie de [combo](combos.md). L'état de routage vit **en RAM
uniquement** : il revient aux défauts à chaque boot et n'est jamais persisté ;
`UNTRANSPOSE` ne le touche pas. En mode **maintenance**, ils sont ignorés.
Chaque changement effectif est journalisé sur CDC (PuTTY) :
`[MIDI] sol=… usb_out=… din_out=… usb_in=… din_in=… listen=… send=…`.

| Keycode | Comportement | Défaut au boot |
|---|---|---|
| `ONOFF_SOLENOID` | Bascule le chemin **clavier physique + combos → solénoïdes** (CAN). À la coupure, toutes les notes tenues en local sont relâchées immédiatement (anti-note-collée). | ON |
| `ONOFF_USB_OUT` | Bascule l'émission **USB MIDI OUT**. | ON |
| `ONOFF_DIN_OUT` | Bascule l'émission **DIN MIDI OUT** (UART1 : GPIO4 TX / GPIO5 RX, 31 250 bauds). | OFF |
| `ONOFF_USB_IN_SOLENOID` | Bascule **USB MIDI IN → solénoïdes**. À la coupure, les notes tenues par USB IN sont relâchées. | ON |
| `ONOFF_DIN_IN_SOLENOID` | Idem pour **DIN MIDI IN → solénoïdes**. | ON |
| `MIDI_LISTEN_1` … `MIDI_LISTEN_16` | Sélectionne le **canal de réception** (1..16), commun à USB IN et DIN IN. Tout changement relâche immédiatement les notes tenues par USB IN / DIN IN. | canal 1 |
| `MIDI_SEND_1` … `MIDI_SEND_16` | Sélectionne le **canal d'émission** (1..16), commun à USB OUT et DIN OUT. | canal 1 |

Règles de jeu associées :

- **Jeu simultané.** Les solénoïdes des 49 notes (MIDI 36..84) sont arbitrés
  entre trois sources : `LOCAL` (clavier physique + combos), `USB IN`,
  `DIN IN`. Une note ne s'allume qu'à la **première** source qui la tient et
  ne s'éteint qu'au relâchement de la **dernière**.
- **Notes entrantes brutes.** Ce qui arrive en USB IN / DIN IN ne subit ni
  transposition, ni armure, ni altération ; une note hors 36..84 est ignorée ;
  seul le canal `MIDI_LISTEN` est écouté ; la vélocité transmise aux
  solénoïdes reste fixe (100 — c'est le profil Moteur qui règle la force).
  `CC 120` (*All Sound Off*) et `CC 123` (*All Notes Off*) relâchent toutes
  les notes de la source concernée.
- **Note Off fidèle.** Le Note Off d'une note jouée localement part exactement
  sur le canal et les sorties (USB / DIN) mémorisés à son Note On, même si
  `MIDI_SEND` ou `ONOFF_USB_OUT` / `ONOFF_DIN_OUT` ont changé entre-temps.
- **Anti-notes-collées.** Coupure d'une source (`ONOFF_*`), changement de
  `MIDI_LISTEN`, déconnexion du câble USB, entrée ou sortie du mode
  maintenance : les notes tenues par la source concernée sont relâchées
  immédiatement.
- **Pas de pont USB ↔ DIN.** USB IN et DIN IN ne pilotent que les solénoïdes ;
  la prise DIN THRU est câblée matériellement.

## Voir aussi

- [keycodes-software.md](keycodes-software.md) — fonctionnement logiciel des keycodes (codage, kinds, ordre de résolution, états internes).
- [combos.md](combos.md) — combos de positions : un keycode de sortie pour N touches pressées ensemble.
