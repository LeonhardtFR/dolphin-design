# Dolphin Design 2.0.0 — Bilan de validation

**Le kit stable cible Fedora Kinoite 45 x86_64 avec Dolphin natif 26.12.0, Qt 6.12.1 et KIO 6.33.0.** Les tests ont utilisé des profils temporaires dans un bureau KWin Wayland privé. Aucun module n’a été installé sur le système de travail.

## Résultats sur Fedora

Les neuf suites CTest ont réussi, puis ont chacune réussi deux fois de suite lors d’une seconde exécution parallèle. Les 38 tests Python sont inclus dans la suite `regression`.

| Suite | Vérification |
| --- | --- |
| `tab-state` | Fenêtres identiques, doublons déplacés, épingles, groupes, historique local et effacement. |
| `drives` | Modèle de lecteurs simulé, ajout, retrait, remplacement au même chemin, dédoublonnage des partages et refus des actions périmées. |
| `interactions` | Vrai Dolphin hors écran, sept onglets, largeurs de 580 et 1 100 px, réglages, couleurs, Ctrl+A, copie native de quatre résultats, filtres, menu périmé, aperçu PDF et retour depuis « Ce PC ». |
| `network` | Serveur WebDAV sur 127.0.0.1. KIO liste un dossier, reçoit une erreur HTTP 503 puis récupère un contenu différent et lit le document. L’onglet local reste accessible pendant la panne. |
| `sessions` | Deux processus Dolphin partagent un profil temporaire. Deux jeux d’onglets dans un ordre différent retrouvent leurs propres groupes et épingles à la réouverture. |
| `regression` | Contraste, traductions, migrations, profils de démonstration, cache de compatibilité, mise à jour simulée, raccourcis et retour au mode natif. |
| `dolphin-smoke` et `dolphin-union` | Démarrage hors écran, attachement des modules et contrôles de l’interface avec le style par défaut puis Union. |
| `profile` | Installation, mise à jour, mode de secours, réactivation et retrait dans un profil de test. Vérification des préférences et d’un raccourci KDE personnalisé. |

Le SSD USB déjà monté apparaît une seule fois dans « Lecteurs USB », avec sa capacité disponible. Le test lit les métadonnées de montage et d’espace libre, sans ouvrir de document sur ce disque. La démo en français a aussi été vérifiée sous Wayland à 150 %. Les interactions automatisées avec les modules du kit sont passées à 125 % et 200 %.

## Corrections issues des essais

- La barre latérale attend le modèle des emplacements KDE. Sur Dolphin 25.04.3, ce modèle peut manquer au premier affichage et provoquait un plantage.
- L’ancien champ de recherche de Dolphin pouvait relancer la requête et effacer la sélection. Le test vérifie que le focus et la sélection survivent au délai de relance. Une action de menu ouverte avant un changement de filtre laisse le presse-papiers intact.
- Chaque fenêtre réserve ses propres marques d’onglets. Dolphin décide des dossiers à rouvrir. Une restauration des marques suppose le même ordre de dossiers locaux. Des fenêtres identiques récupèrent leurs états dans l’ordre d’ouverture.
- La détection utilise aussi le bus USB, y compris pour un SSD déclaré fixe. Les montages sont vérifiés avant une action. Les capacités locales se chargent en arrière-plan et l’affichage des cartes ne déclenche pas de demande de capacité sur les partages réseau.
- Les contrôles de version utilisent un profil isolé. Le lanceur refuse les modules modifiés, les changements de série et les chargements partiels. Le retour depuis le mode de secours vérifie les réglages à restaurer.

## Compatibilité et limites

Une compilation séparée a été testée hors écran avec les paquets extraits de Debian 13 pour Dolphin 25.04.3, Qt 6.8.2 et KIO 6.13.0 sur l’hôte Fedora. Le démarrage, les onglets, les lecteurs, les interactions, WebDAV et les sessions ont réussi. Le lanceur a également écarté le kit Fedora 26.12 devant le binaire 25.04.3 et rendu la main au Dolphin natif pour la commande de version. Les journaux du processus Debian contiennent des avertissements Qt à la fermeture. Une session complète sous Debian reste à valider.

Les autres séries de Dolphin ne sont pas certifiées. Les binaires Fedora 25.12, 26.04 et 26.08 examinés exigent des interfaces Qt différentes de celles de l’hôte. Un changement de série nécessite une compilation adaptée.

Le retrait physique à chaud et le remontage ont été simulés pour préserver le disque connecté. Les tests de SMB/CIFS, NFS et SSHFS portent sur les entrées de lecteurs et les événements de montage. Seul WebDAV a fait l’objet d’un transfert réseau réel sur la boucle locale. Une erreur HTTP ne couvre pas toutes les pannes de transport, d’authentification ou de serveur.

## Répéter les vérifications

Après compilation pour le Dolphin local, lancer `ctest --test-dir build --output-on-failure` à la racine du projet. Les tests de recherche et de réseau nécessitent les modules KIO correspondants et la possibilité d’ouvrir un port éphémère sur la boucle locale. Le contrôle facultatif d’un SSD déjà monté utilise `DOLPHIN_QA_USB` avec le chemin absolu de son point de montage.

Pour découvrir l’interface du kit compilé sans installation, lancer `python3 preview.py`. Le profil est temporaire et conserve les permissions du compte. Utiliser uniquement les fichiers d’exemple.
