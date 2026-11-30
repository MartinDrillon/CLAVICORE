# docs/specs/historique — historique de développement

Docs sans utilité pour la version courante du firmware : fiches d'impact
des ADR, validations datées, état de l'implémentation, feature abandonnée.

> Règle : un fichier référencé depuis `docs/adr/` ou `.kilo/` ne se déplace
> qu'avec la mise à jour de ces références en même temps (le Structurateur a
> les droits de corriger liens, chemins et renvois dans `.kilo/` et
> `docs/adr/` — jamais une règle, un statut ni une décision).

## Contenu

- `impact-adr-*.md` — fiches d'impact des ADR (historique de développement).
- `validation-adr-0023-25-2026-10-24.md` — campagne de validation hôte ADR-0023/0024/0025 (581 vérif., 0 échec).
- `historique-implementation.md` — état daté de l'implémentation.
- `clock-test-module.md` — feature « clock-test-mode1 » (sortie carrée
  1 MHz sur GPIO41 pour mesurer `clk_sys`), diagnostic désactivable
  (`-DMOTEUR_ENABLE_CLOCK_TEST=OFF`), sans utilité pour le firmware courant.
