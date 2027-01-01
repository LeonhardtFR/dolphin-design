<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.12.3/banner.svg" width="100%" alt="Dolphin Design 2.12.3 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Vos dossiers en couleur, vos transferts à portée de clic.</strong><br>
  Personnalisez Dolphin, le gestionnaire de fichiers de KDE. Gagnez de la place dans la grille,<br>
  ouvrez un disque dans un autre onglet et suivez vos copies en bas de la fenêtre.
</p>

<p align="center">
  <strong>4 thèmes &nbsp; · &nbsp; 3 styles d’icônes &nbsp; · &nbsp; Installation sur votre compte &nbsp; · &nbsp; Restauration intégrée</strong>
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.12.3/dolphin-design-2.12.3-kde.desktop"><strong>↓ Télécharger pour KDE Plasma 6 · 2.12.3 (.desktop)</strong></a> &nbsp;·&nbsp;
  <a href="docs/guide.fr.md#vérifier-le-lanceur">Vérifier la signature</a> &nbsp;·&nbsp;
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.12.3">Nouveautés</a>
</p>

<p align="center">
  <a href="docs/guide.fr.md#prérequis">Vérifier la compatibilité</a> &nbsp;·&nbsp;
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#navigation">Navigation</a> &nbsp;·&nbsp;
  <a href="#transferts-et-lecteurs">Transferts et lecteurs</a> &nbsp;·&nbsp;
  <a href="docs/guide.fr.md">Guide complet</a>
</p>

![Dolphin avec le thème Onyx, les icônes Fluent, des dossiers colorés et les formats de fichiers](docs/2.12.3/onyx-fr.png)

**Nouveau en 2.12.3** · Réduisez le volet gauche en un seul geste. Un clic molette sur un lecteur ouvre un onglet en arrière-plan. [Voir les deux gestes](#navigation)

## Premiers pas

**Il vous faut Plasma 6 et la version native de Dolphin fournie par votre distribution.** Le lanceur universel vérifie la compatibilité hors ligne. Sur certains systèmes, il doit compiler les sources incluses. [Vérifier les prérequis](docs/guide.fr.md#prérequis)

1. **Téléchargez** le [lanceur KDE signé](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.12.3/dolphin-design-2.12.3-kde.desktop) et [vérifiez sa signature](docs/guide.fr.md#vérifier-le-lanceur) avant de l’ouvrir.
2. **Double-cliquez** sur le fichier dans Dolphin. Si KDE le demande, choisissez **Lancer**, puis **Continuer**. Terminez vos transferts et fermez Dolphin.
3. **Choisissez un thème** dans l’installateur, cliquez sur **Installer** et sélectionnez le mode de mise à jour. Rouvrez Dolphin. Le bouton **Design** se trouve à côté d’**Affichage**.

**Dolphin Design est déjà installé ?** Ouvrez **Dolphin Design → Mises à jour → Vérifier**. Terminez vos transferts et fermez Dolphin avant d’appliquer la mise à jour.

<details>
<summary><strong>Aperçu de l’installateur et compatibilité par distribution</strong></summary>

**Pour aller plus loin**, ouvrez **Personnaliser**. Le mode **Simple** regroupe les réglages essentiels. Passez en **Avancé** pour ajuster les animations, les barres et les transferts.

<p align="center">
  <a href="docs/2.12.3/start-fr.png"><img src="docs/2.12.3/start-fr.png" width="49%" alt="Installation avec Onyx sélectionné"></a>
  <a href="docs/2.12.3/customize-fr.png"><img src="docs/2.12.3/customize-fr.png" width="49%" alt="Personnalisation du thème, des icônes et du démarrage"></a>
</p>

Les binaires fournis ciblent Fedora Kinoite 45 x86_64 avec Dolphin 26.12. D’autres systèmes peuvent nécessiter des outils de développement pour compiler les sources incluses. Sur ARM64, la compilation locale est nécessaire.

Sur les paquets Ubuntu et KDE neon testés, la compatibilité est partielle. Dolphin conserve le format de taille, le survol et la sélection de sa liste de fichiers.

[Prérequis](docs/guide.fr.md#prérequis) · [Compilation](docs/guide.fr.md#compilation) · [Dépannage](docs/guide.fr.md#dépannage)

</details>

## Thèmes

**Onyx** est le thème par défaut à la première installation. Les mises à jour conservent votre thème.

Le même dossier est présenté dans les quatre thèmes. Cliquez sur une capture pour l’agrandir.

| **Onyx** · Adresse et commandes séparées | **Graphite** · Interface sombre et compacte |
| :---: | :---: |
| [![Onyx dans Documents](docs/2.12.3/onyx-fr.png)](docs/2.12.3/onyx-fr.png) | [![Graphite dans Documents](docs/2.12.3/graphite-fr.png)](docs/2.12.3/graphite-fr.png) |
| **Ardoise** · Tons bleu nuit | **Porcelaine** · Interface claire |
| [![Ardoise dans Documents](docs/2.12.3/slate-fr.png)](docs/2.12.3/slate-fr.png) | [![Porcelaine dans Documents](docs/2.12.3/porcelain-fr.png)](docs/2.12.3/porcelain-fr.png) |

## Navigation

**Faites glisser le séparateur** vers la gauche. Les noms laissent place aux icônes dès que le volet devient trop étroit. Vous pouvez repartir dans l’autre sens sans relâcher la souris.

**Cliquez avec la molette sur Ce PC**, un disque ou un téléphone connecté via KDE Connect. La destination s’ouvre dans un onglet en arrière-plan. Votre dossier reste actif.

<p align="center">
  <a href="docs/2.12.3/wide-fr.png"><img src="docs/2.12.3/wide-fr.png" width="49%" alt="Volet ouvert et cinq colonnes dans Documents"></a>
  <a href="docs/2.12.3/compact-fr.png"><img src="docs/2.12.3/compact-fr.png" width="49%" alt="Volet réduit, six colonnes et Ce PC en arrière-plan"></a>
</p>

Même fenêtre, même dossier. À droite, la grille gagne une colonne et **Ce PC** attend dans le deuxième onglet.

## Icônes et dossiers

Ouvrez **Design → Apparence → Comparer les icônes**. Comparez les trois styles côte à côte, puis laissez Dolphin ajuster la taille des icônes en grille ou choisissez une taille de 32 à 128 px.

| **Fluent** · par défaut | **Minimal** | **Classique** |
| --- | --- | --- |
| Dossiers colorés et formats de fichiers bien visibles | Traits fins pour une grille plus légère | Formes familières et couleurs douces |

<p align="center">
  <img src="docs/2.12.3/icons-fr.png" width="62%" alt="Comparaison des trois styles dans Apparence, taille des icônes et couleur d’accentuation">
  <img src="docs/2.12.3/folder-fr.png" width="35%" alt="Choix de la couleur et du symbole avec aperçu d’un dossier violet marqué d’une étoile">
</p>

**Repérez un projet d’un coup d’œil.** Faites un clic droit sur un dossier, choisissez **Personnaliser le dossier** et associez une couleur à un symbole. Essayez une étoile pour les favoris ou une boîte pour les archives. Cliquez sur **Rétablir** pour retrouver l’icône d’origine.

## Transferts et lecteurs

| **Gardez vos copies à l’œil** | **Allégez la barre latérale** |
| --- | --- |
| Cliquez sur **Aucun transfert** en bas à droite, même au repos. Suivez les copies, les déplacements et les extractions signalées par Ark dans Dolphin. | Ouvrez **Ce PC → Gérer les lecteurs** pour masquer les appareils déconnectés ou réafficher un disque masqué manuellement. |
| [![Deux copies en pause dans le panneau des transferts](docs/2.12.3/transfers-fr.png)](docs/2.12.3/transfers-fr.png) | [![Lecteurs masqués et appareils récemment déconnectés dans Ce PC](docs/2.12.3/drives-fr.png)](docs/2.12.3/drives-fr.png) |

## Mises à jour et restauration

Ouvrez **Dolphin Design** depuis le menu des applications de Plasma. Les mises à jour sont manuelles par défaut. Vous pouvez choisir de recevoir une notification ou d’automatiser l’installation chaque jour ou chaque semaine. Pour revenir en arrière, ouvrez **Sauvegardes**, sélectionnez une version et cliquez sur **Restaurer**. Ces sauvegardes couvrent le design et ses réglages. Sauvegardez vos documents séparément.

Après une mise à jour de KDE, consultez **Maintenance → Compatibilité**. En cas d’incompatibilité, le lanceur ouvre Dolphin en mode natif. [Comprendre le diagnostic et la réparation locale](docs/2.12.3/README.fr.md)

<details>
<summary>Voir le diagnostic avec Union</summary>

![Maintenance affiche les versions de Dolphin et Qt et le style Union](docs/2.12.3/maintenance-fr.png)

</details>

[Modes de mise à jour](docs/guide.fr.md#mises-à-jour) · [Restaurer ou désinstaller](docs/guide.fr.md#restauration) · [Données locales](docs/guide.fr.md#données-locales)

---

Dolphin Design est un projet communautaire indépendant. Le code, les styles et les icônes du projet sont sous licence [GPL-2.0-or-later](LICENSE). Les palettes adaptées de KDE Breeze sont sous licence [LGPL-2.0-or-later](LICENSE.Breeze). Chaque palette inclut ses crédits.
