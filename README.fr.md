<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.12.1/banner.svg" width="100%" alt="Dolphin Design 2.12.1 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Un Dolphin à votre image.</strong><br>
  Quatre thèmes, trois styles d’icônes et vos transferts à portée de clic dans le gestionnaire de fichiers de KDE.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.12.1/dolphin-design-2.12.1-kde.desktop"><strong>↓ Télécharger le lanceur universel KDE Plasma 6 (.desktop)</strong></a> &nbsp;·&nbsp;
  <a href="docs/guide.fr.md#vérifier-le-lanceur">Vérifier la signature</a> &nbsp;·&nbsp;
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.12.1">Nouveautés</a>
</p>

![Dolphin avec le thème Onyx, les icônes Fluent, des dossiers colorés et les formats de fichiers](docs/2.12.1/onyx-fr.png)

<p align="center">
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#icônes-et-dossiers">Icônes et dossiers</a> &nbsp;·&nbsp;
  <a href="#un-même-chemin-dans-deux-fenêtres">Navigation</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#transferts-et-lecteurs">Transferts et lecteurs</a> &nbsp;·&nbsp;
  <a href="docs/guide.fr.md">Guide complet</a>
</p>

**Nouveau dans la 2.12.1** · Le lanceur hors ligne passe d’environ 44 Mo à 4 Mo. Le nom du dossier reste stable quand vous redimensionnez la fenêtre. Les transitions s’adaptent aux changements rapides de dossier. [Voir les changements](docs/2.12.1/README.fr.md)

## Premiers pas

**Dolphin Design est déjà installé ?** Ouvrez **Dolphin Design → Mises à jour → Vérifier**. Terminez vos transferts et fermez Dolphin avant d’appliquer la mise à jour.

1. **Téléchargez** le [lanceur KDE signé](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.12.1/dolphin-design-2.12.1-kde.desktop) et [vérifiez sa signature](docs/guide.fr.md#vérifier-le-lanceur) avant de l’ouvrir.
2. **Double-cliquez** sur le fichier dans Dolphin. Si KDE le demande, choisissez **Lancer**, puis **Continuer**. Terminez vos transferts et fermez Dolphin.
3. **Choisissez un thème** dans l’installateur, cliquez sur **Installer** et sélectionnez le mode de mise à jour. Rouvrez Dolphin. Le bouton **Design** se trouve à côté d’**Affichage**.

**Pour aller plus loin**, ouvrez **Personnaliser**. Le mode **Simple** regroupe les réglages essentiels. Passez en **Avancé** pour ajuster les animations, les barres et les transferts.

**Un dossier ralentit quand il contient un ancien installateur ?** Après l’installation, vous pouvez supprimer le fichier téléchargé `dolphin-design-…-kde.desktop`. Vos réglages et vos sauvegardes restent en place.

<details>
<summary><strong>Voir l’installateur et vérifier la compatibilité</strong></summary>

<p align="center">
  <a href="docs/2.12.1/start-fr.png"><img src="docs/2.12.1/start-fr.png" width="49%" alt="Installation avec Onyx sélectionné"></a>
  <a href="docs/2.12.1/customize-fr.png"><img src="docs/2.12.1/customize-fr.png" width="49%" alt="Personnalisation du thème, des icônes et du démarrage"></a>
</p>

Le lanceur vérifie votre système hors ligne et installe le design sur votre compte. Il nécessite **Plasma 6 et Dolphin natif**. Les binaires fournis ciblent Fedora Kinoite 45 x86_64 avec Dolphin 26.12. D’autres systèmes peuvent nécessiter des outils de développement pour compiler les sources incluses. Sur ARM64, la compilation locale est nécessaire.

Sur les paquets Ubuntu et KDE neon testés, la compatibilité est partielle. Dolphin conserve le format de taille, le survol et la sélection de sa liste de fichiers.

[Prérequis](docs/guide.fr.md#prérequis) · [Compilation](docs/guide.fr.md#compilation) · [Dépannage](docs/guide.fr.md#dépannage)

</details>

## Un même chemin dans deux fenêtres

Quand la fenêtre rétrécit, le nom du dossier courant garde sa place. Cliquez sur **…** pour retrouver les dossiers parents qui ne tiennent plus dans la barre d’adresse. **Ctrl+L** permet toujours de saisir un chemin.

<p align="center">
  <a href="docs/2.12.1/wide-fr.png"><img src="docs/2.12.1/wide-fr.png" width="61%" alt="Chemin complet du dossier Affiches dans une fenêtre large"></a>
  <a href="docs/2.12.1/compact-fr.png"><img src="docs/2.12.1/compact-fr.png" width="34%" alt="Dossier Affiches en fenêtre étroite avec menu des dossiers parents"></a>
</p>

## Icônes et dossiers

Ouvrez **Design → Apparence → Comparer les icônes**. Comparez les trois styles côte à côte, puis laissez Dolphin ajuster la taille des icônes en grille ou choisissez une taille de 32 à 128 px.

| **Fluent** · par défaut | **Minimal** | **Classique** |
| --- | --- | --- |
| Dossiers colorés et formats de fichiers bien visibles | Traits fins pour une grille plus légère | Formes familières et couleurs douces |

<p align="center">
  <img src="docs/2.12.1/icons-fr.png" width="62%" alt="Comparaison des trois styles dans Apparence, taille des icônes et couleur d’accentuation">
  <img src="docs/2.12.1/folder-fr.png" width="35%" alt="Choix de la couleur et du symbole avec aperçu d’un dossier violet marqué d’une étoile">
</p>

**Repérez un projet d’un coup d’œil.** Faites un clic droit sur un dossier, choisissez **Personnaliser le dossier** et associez une couleur à un symbole. Essayez une étoile pour les favoris ou une boîte pour les archives. Cliquez sur **Rétablir** pour retrouver l’icône d’origine.

## Thèmes

**Onyx** est le thème par défaut à la première installation. Les mises à jour conservent votre thème.

Chaque thème accepte les trois styles d’icônes. Cliquez sur une capture pour l’agrandir.

| **Onyx** · Adresse et commandes séparées | **Graphite** · Interface sombre et compacte |
| :---: | :---: |
| [![Onyx dans Documents](docs/2.12.1/onyx-fr.png)](docs/2.12.1/onyx-fr.png) | [![Graphite dans Documents](docs/2.12.1/graphite-fr.png)](docs/2.12.1/graphite-fr.png) |
| **Ardoise** · Tons bleu nuit | **Porcelaine** · Interface claire |
| [![Ardoise dans Documents](docs/2.12.1/slate-fr.png)](docs/2.12.1/slate-fr.png) | [![Porcelaine dans Documents](docs/2.12.1/porcelain-fr.png)](docs/2.12.1/porcelain-fr.png) |

## Transferts et lecteurs

| **Gardez vos copies à l’œil** | **Allégez la barre latérale** |
| --- | --- |
| Cliquez sur **Aucun transfert** en bas à droite, même au repos. Suivez les copies, les déplacements et les extractions signalées par Ark dans Dolphin. | Ouvrez **Ce PC → Gérer les lecteurs** pour masquer les appareils déconnectés ou réafficher un disque masqué manuellement. |
| [![Deux copies en pause dans le panneau des transferts](docs/2.12.1/transfers-fr.png)](docs/2.12.1/transfers-fr.png) | [![Lecteurs masqués et appareils récemment déconnectés dans Ce PC](docs/2.12.1/drives-fr.png)](docs/2.12.1/drives-fr.png) |

## Mises à jour et restauration

Après une mise à jour de KDE, consultez **Maintenance → Compatibilité**. En cas d’incompatibilité, le lanceur ouvre Dolphin en mode natif. [Comprendre le diagnostic et la réparation locale](docs/2.12.1/README.fr.md)

<details>
<summary>Voir le diagnostic avec Union</summary>

![Maintenance affiche les versions de Dolphin et Qt et le style Union](docs/2.12.1/maintenance-fr.png)

</details>

Ouvrez **Dolphin Design** depuis le menu des applications de Plasma. Les mises à jour sont manuelles par défaut. Vous pouvez choisir de recevoir une notification ou d’automatiser l’installation chaque jour ou chaque semaine. Pour revenir en arrière, ouvrez **Sauvegardes**, sélectionnez une version et cliquez sur **Restaurer**. Ces sauvegardes couvrent le design et ses réglages. Sauvegardez vos documents séparément.

[Modes de mise à jour](docs/guide.fr.md#mises-à-jour) · [Restaurer ou désinstaller](docs/guide.fr.md#restauration) · [Données locales](docs/guide.fr.md#données-locales)

---

Dolphin Design est un projet communautaire indépendant. Le code, les styles et les icônes du projet sont sous licence [GPL-2.0-or-later](LICENSE). Les palettes adaptées de KDE Breeze sont sous licence [LGPL-2.0-or-later](LICENSE.Breeze). Chaque palette inclut ses crédits.
