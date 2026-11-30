---
description: Débloquer un incident avec le Maître (diagnostic, ADR si besoin, orchestration de la chaîne)
agent: maitre
---
Reprends la situation décrite ci-dessous (symptôme, logs utiles, fichiers
concernés, tentatives déjà faites). Diagnostique la cause racine, puis fais
corriger par la chaîne (skill `chaine`) ou rédige une ADR si le seuil est atteint.
Un keycode ou un combo ne prend jamais d'ADR : fiche de tâche citant
`docs/usage/keycodes.md` et `docs/usage/keycodes-software.md`.
Respecte les invariants et le budget de trois tentatives, puis rends le rapport
final :

$ARGUMENTS
