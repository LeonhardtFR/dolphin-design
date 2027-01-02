[← Dolphin Design](../../README.fr.md) · [English](README.md)

# Dolphin Design 2.13.5

## Collecte et Organiser

**Préparer un dossier de concert.** Le programme est dans Studio, l’affiche dans Images et la piste audio dans Musique. Sélectionnez chaque fichier et appuyez sur **Maj + Espace**, ou glissez-le sur **Collecte** en bas de la fenêtre. Ouvrez le dossier de destination, puis choisissez **Collecte → Copier ici**. Vider la collecte laisse les originaux en place.

**Ranger les téléchargements.** Cliquez sur **Organiser**, cochez les types de fichiers à ranger et choisissez **Voir l’aperçu**. Vérifiez les destinations avant de confirmer. Les sous-dossiers restent en place.

<p align="center">
  <a href="collection-fr.png"><img src="collection-fr.png" width="59%" alt="Trois fichiers de dossiers différents prêts à être copiés"></a>
  <a href="organize-fr.png"><img src="organize-fr.png" width="38%" alt="Choix des types de fichiers et des destinations"></a>
</p>

Vous pouvez modifier le raccourci et la visibilité de Collecte dans **Design → Barre d’outils**.

## Retrouver ses fichiers

- Cliquez sur le filtre du champ de recherche pour affiner la liste du dossier courant. Enregistrez une recherche pour la retrouver dans le volet gauche.
- Dans Téléchargements, la grille peut regrouper les fichiers par date. Le tri manuel reste prioritaire.
- La fenêtre de Collecte s’ouvre en fondu. Le texte et les icônes restent fixes, même avec une échelle de 125 % ou 150 %.
- Dans **Organiser**, le crayon permet de modifier le dossier de destination et les extensions d’une règle. En cas de conflit, choisissez **Conserver les deux** ou **Ignorer les conflits**.

## Un volet qui suit le geste

Le séparateur est plus facile à attraper. Le volet suit le pointeur même si vous faites une pause après les premiers pixels ou si vous déplacez la souris très vite. Le mode réduit est conservé au prochain démarrage.

**Faites glisser le séparateur** vers la gauche. Les noms laissent place aux icônes dès que le volet devient trop étroit. Vous pouvez repartir dans l’autre sens sans relâcher la souris.

**Cliquez avec la molette sur Ce PC**, un disque ou un téléphone connecté via KDE Connect. La destination s’ouvre dans un onglet en arrière-plan. Votre dossier reste actif.

<p align="center">
  <a href="wide-fr.png"><img src="wide-fr.png" width="49%" alt="Volet ouvert et cinq colonnes dans Documents"></a>
  <a href="compact-fr.png"><img src="compact-fr.png" width="49%" alt="Volet réduit, six colonnes et Ce PC en arrière-plan"></a>
</p>

Même fenêtre, même dossier. À droite, la grille gagne une colonne et **Ce PC** attend dans le deuxième onglet.

## Un lanceur hors ligne plus léger

Le lanceur KDE tient dans un seul fichier. Il conserve le kit signé, les sources et les huit aperçus des thèmes. Les anciennes captures restent dans le dépôt. Les données intégrées sont réparties sur de courtes lignes de commentaires pour que KDE puisse les ignorer quand il affiche un dossier.

Le correctif s’applique aux nouveaux téléchargements. Mettre à jour Dolphin Design ne modifie aucun fichier déjà téléchargé. Si la navigation ralentit dans un seul dossier, vérifiez s’il contient un ancien lanceur. Une fois l’installation terminée, vous pouvez supprimer ce fichier ou le conserver dans une archive ZIP.

## Après une mise à jour de KDE

Ouvrez **Dolphin Design → Maintenance → Compatibilité**. Le gestionnaire indique les versions de Dolphin et de Qt, le style détecté et les fonctions qui restent gérées par Dolphin. Les quatre thèmes gardent leurs commandes accessibles quand vous réduisez la fenêtre, y compris avec Union.

![Maintenance affiche les versions de Dolphin et Qt et le style Union](maintenance-fr.png)

- **Changement de bibliothèque ou de style**. Le lanceur vérifie les composants qui ont changé et teste le chargement dans un profil temporaire. Si une fonction facultative manque, les autres restent disponibles.
- **Série incompatible**. Le lanceur ouvre Dolphin en mode natif avec les destinations demandées. Lorsqu’un kit source intact et les outils de développement sont disponibles, le gestionnaire tente une recompilation locale hors ligne. Il attend la fermeture de Dolphin avant de remplacer les fichiers. Il ne ferme aucune fenêtre et n’installe aucun paquet système. Après un échec, il conserve la version précédente et attend au moins une heure avant une nouvelle tentative automatique pour la même configuration.
- **Deux plantages précoces**. Après deux arrêts anormaux détectés pendant les 30 premières secondes, à moins de cinq minutes d’intervalle, les prochains lancements utilisent le mode natif. Ouvrez **Maintenance → Réparer** pour contrôler et réactiver le design. Une opération sur vos fichiers n’est jamais relancée automatiquement.

La réparation utilise les sources de la version déjà installée. Votre choix de mise à jour reste indépendant. Si la compilation locale est indisponible, utilisez un kit compatible avec votre distribution. [Prérequis de compilation](../guide.fr.md#compilation)

### Si le rendu des fichiers reste natif

Certains paquets de Dolphin gèrent le dessin des fichiers en interne. Sur les versions d’Ubuntu et de KDE neon testées, le gestionnaire affiche **Partielle**. Dolphin conserve son format de taille, son survol et sa sélection dans la liste. Le réglage du format est grisé. Les commandes de zoom, la barre de sélection et les quatre thèmes restent disponibles.

Pour vérifier une autre distribution, utilisez `bash tools/test-compatibility.sh` dans une session de test non privilégiée avec Dolphin natif, les dépendances de compilation, les modules SVG de Qt et les extensions KIO. Le test vérifie les quatre thèmes à 1 500, 580, 640 et 760 px. Si le module Qt Widgets d’Union est présent, une seconde vérification l’utilise explicitement. Les tests complets de `build.sh` vérifient aussi le rendu des fichiers avec `readelf` fourni par binutils.

## Garder les transferts à portée de main

En bas à droite, **Aucun transfert** reste visible dans la barre d’état. Cliquez sur l’indicateur pour ouvrir ou refermer le volet, même au repos. Les copies, déplacements et extractions ne l’ouvrent jamais automatiquement. L’épingle garde l’indicateur visible quand il n’y a plus d’activité.

Dans **Design → Barre d’outils**, ajustez la **Transparence du volet des transferts** de 0 à 12 %. Le fond est transparent à 5 % par défaut. Choisissez 0 % pour le rendre opaque. Le texte et les commandes restent opaques.

Le volet suit les extractions signalées à Dolphin, notamment **Extraire ici** du module Ark. Si le module ne donne pas de pourcentage, une animation indique que l’extraction continue. Les opérations lancées dans d’autres applications restent en dehors de Dolphin.

![Panneau des transferts pendant plusieurs copies](transfers-fr.png)

## Personnaliser Dolphin

La version 2.13.5 propose **Onyx** par défaut à la première installation. Les mises à jour conservent votre thème. Pour changer de thème, ouvrez **Design → Apparence**.

Dans le gestionnaire, ouvrez **Personnaliser** avec **Alt+5**. Les réglages proposés tiennent compte de la configuration existante. Si Dolphin est ouvert, terminez vos transferts et fermez ses fenêtres. Le gestionnaire reprend ses contrôles automatiquement. Validez pour installer ou appliquer vos changements.

![Personnalisation du thème, des icônes et du démarrage](customize-fr.png)

- **Simple** regroupe les quatre thèmes, les trois styles d’icônes, le dossier de démarrage, l’indicateur de transferts et les animations.
- **Avancé → Fichiers** permet de déplacer ou masquer l’indicateur, de régler la transparence du volet, d’afficher le débit et de replier le panneau en fin de copie. Les erreurs restent visibles.
- **Interface**, **Navigation**, **Barres** et **Effets** donnent accès à la densité, à la couleur d’accentuation, aux actions de la barre d’outils et aux animations individuelles.

Le réglage des mises à jour reste indépendant. Si vous avez choisi le mode manuel, il reste actif.

## Menus et archives

La palette de couleurs de KDE ne se répète plus dans **Afficher plus d’options**. La personnalisation reste disponible depuis **Affichage → Couleur du dossier** quand elle est activée.

Pour **Extraire ici** sur une archive `.7z`, Dolphin Design limite la mémoire virtuelle du processus 7-Zip lancé par le module Ark et demande un seul fil de décompression par défaut. Les archives exigeant un très grand dictionnaire peuvent dépasser ce budget et échouer. Si une extraction est interrompue, vérifiez les fichiers déjà créés et réessayez dans un dossier vide pour éviter les conflits. Ouvrir Ark séparément ne bénéficie pas de cette limite.
