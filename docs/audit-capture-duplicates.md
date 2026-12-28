# Audit des doublons — PokeTama
## Constat
TamaPoke.ino : boxExtra masque le premier enregistrement sans profil correspondant à une espèce héritée. boxDisplayedEntryAt ajoute les autres captures après la liste historique. pet.cpp : registerCaught poursuit la capture même si recordCaptureIdentity échoue ; en session TEST l'écriture individuelle est désactivée.

## Simulation exécutée (modèle JavaScript de boxExtra)
| Scénario | Attendu | Observé |
|---|---:|---:|
| Ancien + nouveau | 2 | 1 |
| Deux nouveaux | 2 | 2 |
| Trois nouveaux | 3 | 3 |
| Ancien + deux nouveaux | 3 | 2 |

Le script Python joint reproduit cette logique ; les deux régressions sont marquées expectedFailure. Il n'a pas été exécuté dans cet audit. Le firmware n'a pas été compilé.

## Ambiguïté critique
Un ancien Pokémon et une nouvelle capture peuvent produire exactement le même état observable (bit historique + un identifiant) qu'une première capture moderne. Ne pas supprimer simplement le filtre : cela créerait des doublons artificiels. Ne pas inventer d'individus sans preuve. Sauvegarder la SD avant intervention.

## Correction à concevoir
Migration versionnée avant toute nouvelle capture, identifiant stable pour chaque individu historique, conservation des profils et des tombstones d'échange, reprise idempotente après coupure. Distinguer index Pokédex et inventaire. Signaler les échecs SD. Pour les sauvegardes déjà ambiguës, récupération explicite avec confirmation du joueur et vérification des fichiers, sans écrasement.

## Validation restante
Tester sur ESP32 : ancienne sauvegarde, captures répétées normales/shiny, redémarrage, SD absente/pleine, interruption de migration, échanges et retour, évolution, favoris et tri. Aucun firmware modifié dans cette branche d'audit.
