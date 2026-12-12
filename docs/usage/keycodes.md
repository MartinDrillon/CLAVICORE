# Keycodes — banque de comportements musicaux

Ce fichier est la **banque de comportements** du clavier : pour chaque keycode
non-note, ce que vous obtenez comme musicien quand vous le placez sur une touche.
Vous piochez dans cette banque et vous disposez les keycodes où vous voulez
dans le keymap (`firmware/clavier/src/keymap.c`, écriture directe
`[n] = alt_b`) : **aucune position n'est imposée ni documentée ici**, vous les
déplacez à la volée. Ce fichier est tenu à jour à chaque évolution de la base
de keycodes.

Les keycodes s'écrivent en **minuscules** dans le keymap (ex. `[n] = alt_b`) :
la forme majuscule (`ALT_B`) ne compile plus. Les étiquettes renvoyées par
`keycode_name()` (ex. « T_GlobUp », « A_b », « MAINT ») sont des libellés de
diagnostic, inchangés : ce ne sont pas les noms à écrire dans le keymap.

- Fonctionnement logiciel (codage, kinds, ordre de résolution interne, états) :
  [keycodes-software.md](keycodes-software.md).
- Plusieurs touches pressées ensemble → un seul keycode : [combos.md](combos.md).

## Règles communes à tous les keycodes

- **Appui simple ou maintien.** `t_glob_*`, `t_oct_*`, `untranspose`, `maint`,
  `get_uid` agissent à l'appui seul. `alt_*`, `cle_*`, `temp_*`, `t_temp_*`
  sont des **modificateurs maintenus** : ils n'agissent que sur les notes
  **pressées pendant le maintien** ; pressés seuls, ils n'émettent aucune note.
- **Une note déjà tenue ne change jamais de hauteur.** Elle garde la hauteur
  entendue à son appui jusqu'à son relâchement, même si un modificateur est
  pressé ou relâché entre-temps.
- **Ordre d'application** sur chaque note pressée : armure / surcouche `ALT`
  d'abord, puis altération temporaire `TEMP`, puis les transpositions
  (persistantes `t_glob_*` / `t_oct_*` et temporaires `t_temp_*` du côté de la
  touche).
- **Cumul.** Sur un même côté, les transpositions temporaires demi-ton et
  octave s'ajoutent entre elles (`t_temp_st_l_up` + `t_temp_oct_l_up` = +13
  demi-tons) et s'ajoutent aux transpositions persistantes sans les modifier.
- **Plage MIDI.** La hauteur finale est bornée à 0..127 : en butée, la note est
  saturée (0 ou 127), jamais rebouclée.

## Notes et cases libres

| Keycode | Comportement |
|---|---|
| `none` | Case libre : la touche n'émet rien. |
| `n_*` | Note fixe : la touche joue toujours cette note MIDI (ex. `n_do4` = do4 = 60, `n_sold3` = sol#3 = 56). Comme toute note jouée, elle subit ensuite l'armure, les altérations et les transpositions en cours. |

## Altérations (armure, bémol / dièse)

| Keycode | Comportement |
|---|---|
| `alt_b` | **Modificateur maintenu : bémol.** Chaque appui sur une note pendant le maintien **inverse la position de cette note avec celle de la note un demi-ton plus bas**, sur tout le clavier (toutes octaves) : `Mi ↔ Mi♭`. Exemple : Mi joué devient Mi♭, et Mi♭ joué devient Mi. Si la note un demi-ton plus bas n'est pas présente sur le clavier, la note pressée descend simplement d'un demi-ton (Mi → Mi♭). **Seconde pression sur la même note**, modificateur toujours maintenu : l'effet est annulé, Mi et Mi♭ reprennent leur position d'origine (leur hauteur d'armure si une armure est posée). Poser une nouvelle armure (`cle_b`/`cle_d`) efface tous ces échanges. Permet de « mettre à l'armure » une altération particulière. |
| `alt_d` | Idem avec la note d'un demi-ton **plus haut** (dièse) : `Mi ↔ Fa` (Mi joué devient Fa = mi#, Fa joué devient Mi = fa♭). Mêmes règles de seconde pression et d'effacement par une nouvelle armure. |
| `cle_b` | **Modificateur maintenu : armure de tonalité mineure.** Appui sur une touche blanche pendant le maintien : pose l'armure de la tonalité **mineure** ayant cette note pour tonique — la note tonique sonne toujours nature. Exemples : `do + cle_b` → do mineur (mi, la et si joués bémols) ; `la + cle_b` → la mineur (aucune altération). Touche noire pressée pendant le maintien : l'armure reste inchangée. L'armure **persiste** jusqu'à la prochaine armure ou `untranspose` : tant qu'elle est posée, chaque classe altérée échange sa naturelle avec son altération (en do mineur : `Mi ↔ Mi♭`, `La ↔ La♭`, `Si ↔ Si♭`). Une nouvelle armure efface les surcouches `ALT` en cours. |
| `cle_d` | Idem avec la tonalité **majeure** de la tonique (ex. `ré + cle_d` → ré majeur : fa# et do#). |
| `temp_b` | **Modificateur maintenu : altération temporaire « bémol »**, appliquée après l'armure et les surcouches `ALT`. Tant qu'il est tenu, **chaque note pressée est jouée un demi-ton plus bas, quelle que soit la touche (blanche ou noire)**. Exemples : `la→lab`, `fa→mi`, `fa#→fa`, `do#→do`. Au relâchement, les notes suivantes retrouvent leur hauteur normale (les notes déjà tenues la gardent). |
| `temp_d` | **Opposé exact de `temp_b`** : chaque note pressée est jouée **un demi-ton plus haut**, quelle que soit la touche. Exemples : `mi→fa`, `fa→fa#`, `do#→ré`, `sib→si`. Réversible au relâchement. |

## Transpositions

« Côté gauche / droit » désigne la moitié gauche ou droite du clavier (la
définition précise des positions concernées est dans
[keycodes-software.md](keycodes-software.md)).

| Keycode | Comportement |
|---|---|
| `t_glob_up` | Appui simple : transpose **tout le clavier** d'un demi-ton vers le haut. Cumulatif : chaque appui ajoute +1 demi-ton. |
| `t_glob_down` | Idem, −1 demi-ton. |
| `t_oct_l_up` / `t_oct_l_down` | Appui simple : ±1 octave sur les touches du **côté gauche** uniquement. Cumulatif. |
| `t_oct_r_up` / `t_oct_r_down` | Idem, côté **droit**. |
| `t_temp_st_l_up` | **Maintenu** : +1 demi-ton sur les notes pressées pendant le maintien, côté gauche. Réversible au relâchement. |
| `t_temp_st_l_down` | Idem, −1 demi-ton, côté gauche. |
| `t_temp_st_r_up` / `t_temp_st_r_down` | Idem, ±1 demi-ton, côté droit. |
| `t_temp_oct_l_up` / `t_temp_oct_l_down` | **Maintenu** : ±1 octave sur les notes pressées pendant le maintien, côté gauche. |
| `t_temp_oct_r_up` / `t_temp_oct_r_down` | Idem, côté droit. |
| `untranspose` | Remet à zéro toutes les transpositions **persistantes** (`t_glob_*`, `t_oct_*`), l'armure et les surcouches `ALT`. N'annule pas une transposition temporaire `t_temp_*` encore maintenue. |

Règles des huit `t_temp_*` : sur un même axe (demi-ton ou octave) et un même
côté, si les deux directions sont maintenues en même temps, **la dernière
pressée gagne** ; au relâchement de celle-ci, l'autre reprend la main si elle
est encore tenue, sinon l'effet retombe à 0. En mode maintenance, les huit
sont suivis mais **sans effet**. Une note déjà tenue n'est pas modifiée.

## Fonctions spéciales

| Keycode | Comportement |
|---|---|
| `maint` | Appui simple : bascule le **mode maintenance** (assemblage / entretien des solénoïdes). Refusé si aucune table de commissioning valide ou si un auto-test est en cours. |
| `get_uid` | Appui simple : demande aux cartes Moteur connectées leur identifiant (UID) et affiche la réponse sur le port série (PuTTY). |

## Routage et canaux MIDI (ADR-0032)

Keycodes de commande du MIDI **bidirectionnel** (USB + DIN). Comme `maint` ou
`get_uid`, ils agissent **à l'appui simple** (pas de maintien) : un appui
bascule l'état pour les `onoff_*`, ou sélectionne le canal pour
`midi_listen_*` / `midi_send_*`. Ils n'émettent aucune note et fonctionnent
aussi en sortie de [combo](combos.md). L'état de routage vit **en RAM
uniquement** : il revient aux défauts à chaque boot et n'est jamais persisté ;
`untranspose` ne le touche pas. En mode **maintenance**, ils sont ignorés.
Chaque changement effectif est journalisé sur CDC (PuTTY) :
`[MIDI] sol=… usb_out=… din_out=… usb_in=… din_in=… listen=… send=…`.

| Keycode | Comportement | Défaut au boot |
|---|---|---|
| `onoff_solenoid` | Bascule le chemin **clavier physique + combos → solénoïdes** (CAN). À la coupure, toutes les notes tenues en local sont relâchées immédiatement (anti-note-collée). | ON |
| `onoff_usb_out` | Bascule l'émission **USB MIDI OUT**. | ON |
| `onoff_din_out` | Bascule l'émission **DIN MIDI OUT** (UART1 : GPIO4 TX / GPIO5 RX, 31 250 bauds). | OFF |
| `onoff_usb_in_solenoid` | Bascule **USB MIDI IN → solénoïdes**. À la coupure, les notes tenues par USB IN sont relâchées. | ON |
| `onoff_din_in_solenoid` | Idem pour **DIN MIDI IN → solénoïdes**. | ON |
| `midi_listen_1` … `midi_listen_16` | Sélectionne le **canal de réception** (1..16), commun à USB IN et DIN IN. Tout changement relâche immédiatement les notes tenues par USB IN / DIN IN. | canal 1 |
| `midi_send_1` … `midi_send_16` | Sélectionne le **canal d'émission** (1..16), commun à USB OUT et DIN OUT. | canal 1 |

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
  `MIDI_SEND` ou `onoff_usb_out` / `onoff_din_out` ont changé entre-temps.
- **Anti-notes-collées.** Coupure d'une source (`onoff_*`), changement de
  `MIDI_LISTEN`, déconnexion du câble USB, entrée ou sortie du mode
  maintenance : les notes tenues par la source concernée sont relâchées
  immédiatement.
- **Pas de pont USB ↔ DIN.** USB IN et DIN IN ne pilotent que les solénoïdes ;
   la prise DIN THRU est câblée matériellement.

## Pont USB Raw HID et mode Clavier PC (ADR-0033)

Le Clavier expose une **troisième interface USB** dédiée, Raw HID, à côté de
MIDI USB et du port série CDC : un compagnon logiciel sur PC y échange des
événements de position de matrice (`1..84`) en paquets binaires de 64 octets,
sans entrer en conflit avec PuTTY ni avec un logiciel MIDI. Détail du
protocole : [keycodes-software.md](keycodes-software.md).

| Keycode | Comportement | Défaut au boot |
|---|---|---|
| `host_kbd` | Appui simple : bascule le **mode « Clavier PC »**. En mode, les appuis/relâchements **physiques** des touches sont transmis tels quels au compagnon PC (qui injecte les frappes dans l'OS) et la sortie musicale locale est suspendue ; seul ce keycode reste actif pour quitter le mode. L'entrée est refusée si le câble USB est débranché ou si le mode maintenance est actif ; la maintenance coupe le mode. Chaque changement est journalisé sur CDC : `[BRIDGE] host_kbd=ON` / `OFF` (et `refused` en cas de refus). | OFF |

Règles associées :

- **État en RAM uniquement** : comme les `onoff_*`/`midi_*`, `host_kbd` n'est
  **jamais persisté** (OFF à chaque boot) et `untranspose` ne le touche pas.
- **En mode maintenance**, `host_kbd` est ignoré (le mode maintenance a
  priorité et coupe `host_kbd` s'il était actif).
- **Anti-notes-collées** : déconnexion du câble USB, entrée en maintenance ou
  en mode Clavier PC relâchent immédiatement les positions virtuelles injectées
  depuis le PC et les notes locales concernées.
- Aucune position de `host_kbd` n'est imposée (invariant 6).

## Voir aussi

- [keycodes-software.md](keycodes-software.md) — fonctionnement logiciel des keycodes (codage, kinds, ordre de résolution, états internes).
- [combos.md](combos.md) — combos de positions : un keycode de sortie pour N touches pressées ensemble.
