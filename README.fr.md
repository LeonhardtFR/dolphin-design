<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.11.0/banner.svg" width="100%" alt="Dolphin Design 2.11.0 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Un Dolphin à votre image.</strong><br>
  Choisissez un thème, personnalisez vos dossiers et suivez vos copies dans le gestionnaire de fichiers de KDE.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.11.0/dolphin-design-2.11.0-kde.desktop"><strong>↓ Télécharger pour KDE Plasma 6 (.desktop)</strong></a> &nbsp;·&nbsp;
  <a href="docs/guide.fr.md#vérifier-le-lanceur">Vérifier la signature</a> &nbsp;·&nbsp;
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.11.0">Nouveautés</a>
</p>

![Dolphin avec le thème Explorateur 11, les icônes Fluent, des dossiers colorés et les formats de fichiers](docs/2.11.0/explorer-fr.png)

<p align="center">
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#icônes-et-dossiers">Icônes et dossiers</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#transferts-et-lecteurs">Transferts et lecteurs</a> &nbsp;·&nbsp;
  <a href="docs/guide.fr.md">Guide complet</a>
</p>

## Premiers pas

**Dolphin Design est déjà installé ?** Ouvrez **Dolphin Design → Mises à jour → Vérifier**. Terminez vos transferts et fermez Dolphin avant d’appliquer la mise à jour.

1. **Téléchargez** le [lanceur KDE signé](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.11.0/dolphin-design-2.11.0-kde.desktop) et [vérifiez sa signature](docs/guide.fr.md#vérifier-le-lanceur) avant de l’ouvrir.
2. **Double-cliquez** sur le fichier dans Dolphin. Si KDE le demande, choisissez **Lancer**, puis **Continuer**. Terminez vos transferts et fermez Dolphin.
3. **Choisissez un thème** dans l’installateur, cliquez sur **Installer** et sélectionnez le mode de mise à jour. Rouvrez Dolphin. Le bouton **Design** se trouve à côté d’**Affichage**.

<details>
<summary><strong>Voir l’installateur et vérifier la compatibilité</strong></summary>

![L’installateur présente les quatre thèmes de départ et les contrôles de compatibilité](docs/2.11.0/start-fr.png)

Le même lanceur vérifie votre système hors ligne et installe le design sur votre compte. Il nécessite **Plasma 6 et Dolphin natif**. Les binaires fournis ciblent Fedora Kinoite 45 x86_64 avec Dolphin 26.12. D’autres systèmes peuvent nécessiter des outils de développement pour compiler les sources incluses. Sur ARM64, la compilation locale est nécessaire.

[Prérequis](docs/guide.fr.md#prérequis) · [Compilation](docs/guide.fr.md#compilation) · [Dépannage](docs/guide.fr.md#dépannage)

</details>

## Icônes et dossiers

Ouvrez **Design → Apparence → Comparer les icônes**. Comparez les trois styles côte à côte, puis laissez Dolphin ajuster la taille des icônes en grille ou choisissez une taille de 32 à 128 px.

| **Fluent** · par défaut | **Minimal** | **Classique** |
| --- | --- | --- |
| Dossiers colorés et formats de fichiers bien visibles | Traits fins pour une grille plus légère | Formes familières et couleurs douces |

<p align="center">
  <img src="docs/2.11.0/icons-fr.png" width="62%" alt="Comparaison des trois styles dans Apparence, taille des icônes et couleur d’accentuation">
  <img src="docs/2.11.0/folder-fr.png" width="35%" alt="Choix de la couleur et du symbole avec aperçu d’un dossier violet marqué d’une étoile">
</p>

**Repérez un projet d’un coup d’œil.** Faites un clic droit sur un dossier, choisissez **Personnaliser le dossier** et associez une couleur à un symbole. Essayez une étoile pour les favoris ou une boîte pour les archives. Cliquez sur **Rétablir** pour retrouver l’icône d’origine.

## Thèmes

Chaque thème accepte les trois styles d’icônes. Cliquez sur une capture pour l’agrandir.

| **Explorateur 11** · Adresse et commandes séparées | **Graphite** · Interface sombre et compacte |
| :---: | :---: |
| [![Explorateur 11 dans Documents](docs/2.11.0/explorer-fr.png)](docs/2.11.0/explorer-fr.png) | [![Graphite dans Documents](docs/2.11.0/graphite-fr.png)](docs/2.11.0/graphite-fr.png) |
| **Ardoise** · Tons bleu nuit | **Porcelaine** · Interface claire |
| [![Ardoise dans Documents](docs/2.11.0/slate-fr.png)](docs/2.11.0/slate-fr.png) | [![Porcelaine dans Documents](docs/2.11.0/porcelain-fr.png)](docs/2.11.0/porcelain-fr.png) |

## Transferts et lecteurs

| **Gardez vos copies à l’œil** | **Allégez la barre latérale** |
| --- | --- |
| Ouvrez **Transferts** en bas de la fenêtre pour suivre plusieurs opérations, suspendre les transferts compatibles ou consulter une erreur. | Ouvrez **Ce PC → Gérer les lecteurs** pour masquer les appareils déconnectés ou réafficher un disque masqué manuellement. |
| [![Deux copies en pause dans le panneau des transferts](docs/2.11.0/transfers-fr.png)](docs/2.11.0/transfers-fr.png) | [![Lecteurs masqués et appareils récemment déconnectés dans Ce PC](docs/2.11.0/drives-fr.png)](docs/2.11.0/drives-fr.png) |

## Mises à jour et restauration

Ouvrez **Dolphin Design** depuis le menu des applications de Plasma. Les mises à jour sont manuelles par défaut. Vous pouvez choisir de recevoir une notification ou d’automatiser l’installation chaque jour ou chaque semaine. Pour revenir en arrière, ouvrez **Sauvegardes**, sélectionnez une version et cliquez sur **Restaurer**. Ces sauvegardes couvrent le design et ses réglages. Sauvegardez vos documents séparément.

[Modes de mise à jour](docs/guide.fr.md#mises-à-jour) · [Restaurer ou désinstaller](docs/guide.fr.md#restauration) · [Données locales](docs/guide.fr.md#données-locales)

---

Dolphin Design est un projet communautaire indépendant. Le code, les styles et les icônes du projet sont sous licence [GPL-2.0-or-later](LICENSE). Les palettes adaptées de KDE Breeze sont sous licence [LGPL-2.0-or-later](LICENSE.Breeze). Chaque palette inclut ses crédits.
