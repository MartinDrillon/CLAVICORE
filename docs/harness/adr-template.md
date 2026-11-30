# Gabarit d'ADR

Copier dans `docs/adr/adr-NNNN-[slug].md`. Ne jamais assigner de position de
keycode dans le keymap : c'est l'utilisateur qui les place (invariant 6).

```markdown
---
title: "ADR-NNNN: [Titre clair de la décision]"
status: "Proposed"
date: "YYYY-MM-DD"
authors: "Agent Architecte"
tags: ["architecture", "hardware"|"firmware"|"protocol"]
supersedes: ""
superseded_by: ""
---

### Status
**Proposed** | Accepted | Rejected | Superseded | Deprecated

### Context
[Forces en présence : contraintes physiques, limites du MCU, latence, etc.]

### Decision
[La solution retenue, claire et sans ambiguïté, et pourquoi.]

### Consequences

#### Positive
* **POS-001**: [...]

#### Negative
* **NEG-001**: [...]

### Alternatives Considered

#### [Nom de l'alternative]
* **ALT-001**: **Description**: [...]
* **ALT-002**: **Rejection Reason**: [...]

### Implementation Notes
* **IMP-001**: [Points de vigilance pour le Codeur]

### References
* **REF-001**: [./adr-00XX-xxx.md, datasheet...]
```
