# docs/ — carte de la documentation

Quatre dossiers, quatre natures. Cette page dit **où chercher quoi** et **qui
écrit quoi**.

| Dossier | Contenu | Écrit par |
|---|---|---|
| `docs/specs/` | Le **produit** : ce que le firmware fait et comment (`CAN.md`, `profil-solenoides.md`, `Detail_architecture.md`, `features.md`, `setup-build-flash.md`, pinmaps…), plus l'historique de développement dans `historique/`. | Structurateur ; `doc-aval` le met en phase après un lot validé. |
| `docs/usage/` | L'**usage au quotidien** : `README.md` (point d'entrée) + `keycodes.md`, `keycodes-software.md`, `combos.md`, `clavier_keymap.json`, `LAYOUT DE LA MATRICE.txt`, `commandes-putty.md`, `procedure-profil-solenoides.md`. | Structurateur. |
| `docs/adr/` | Les **décisions** : `adr-NNNN-*.md`, `INDEX.md` (index + Historique) et `ARCHITECTURE_CURRENT.md` (état consolidé). | Architecte ; statuts et archivage validés par l'humain. Liens/chemins corrigeables par le Structurateur. |
| `docs/harness/` | La **méthode de travail des agents** : ce dossier. | Harness ; le Structurateur n'y met à jour que liens, noms et références. |

À la racine de `docs/` : les procédures destinées à l'humain au banc
(`procedure-profil-solenoides.md`).

## Ce dossier

| Fichier | Rôle | Lu par |
|---|---|---|
| `niveaux-validation.md` | Source unique de la profondeur de validation N0/N1/N2 (plancher fixé par l'Architecte, recalculé par le Validateur). | Architecte, Maître, Validateur. |
| `adr-template.md` | Gabarit de rédaction d'une ADR (copier dans `docs/adr/`, remplacer les champs entre crochets). | Architecte, uniquement quand il rédige une ADR. |
| `README.md` | Cette carte. | Tous. |

Ne recopie pas le contenu de ces fichiers dans un agent ou une commande :
renvoie-y (source unique).

## Où sont les sources uniques

- **Invariants, rôles, workflow** : `AGENTS.md`.
- **Procédure de chaîne** (doc-amont → codeur → validateur → doc-aval) :
  `.kilo/skill/chaine/SKILL.md`.
- **Grille de validation** : `docs/harness/niveaux-validation.md`.
- **Gabarit d'ADR** : `docs/harness/adr-template.md`.
- **Configuration Kilo** : `kilo.json` ; agents `.kilo/agent/`, commandes
  `.kilo/command/`, skills `.kilo/skill/`.
- **Initialisation des worktrees** : `.kilo/setup-script.ps1` (sous-module
  can2040).

## Règles de propriété

- Le **Harness** écrit dans `.kilo/`, `AGENTS.md`, `kilo.json` et
  `docs/harness/` ; il ne touche ni au firmware, ni à `shared/`, ni à
  `docs/adr/`, ni à `docs/specs/`, ni à `tests/`.
- Le **Structurateur** écrit la documentation (`docs/specs/`, `docs/usage/`,
  procédures) et maintient les liens/références de `AGENTS.md`, de
  `docs/harness/`, de `docs/adr/` et de `.kilo/` ; dans `.kilo/`, il ne touche
  qu'aux chemins et noms de fichiers (jamais une règle d'agent, de commande ou
  de skill), ne modifie jamais une règle du harness (invariants, rôles,
  workflow, grille de validation) et, dans les ADR, ne change ni décision, ni
  titre, ni numéro, ni statut, ni date, ni archivage.
- L'**Architecte** écrit dans `docs/adr/` (ADR, `INDEX.md`,
  `ARCHITECTURE_CURRENT.md`) ; l'archivage d'une ADR et son statut sont validés
  par l'humain.
- `doc-aval` met `docs/specs/` en phase avec ce qui a été validé ; il ne
  réécrit pas la méthode.
