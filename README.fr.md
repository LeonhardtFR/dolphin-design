<p align="center">
  <a href="README.md" lang="en">English</a> &nbsp;·&nbsp; <strong>Français</strong>
</p>

<h1 align="center"><img src="docs/2.9.3/banner.svg" width="100%" alt="Dolphin Design 2.9.3 pour KDE Plasma sous Linux"></h1>

<p align="center">
  <strong>Quatre thèmes pour Dolphin, le gestionnaire de fichiers de KDE.</strong><br>
  Personnalisez la barre d’outils, les animations et les couleurs directement dans Dolphin.
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.9.3"><strong>Version 2.9.3</strong></a> &nbsp;·&nbsp;
  <a href="#premiers-pas">Premiers pas</a> &nbsp;·&nbsp;
  <a href="#design">Design</a> &nbsp;·&nbsp;
  <a href="#le-gestionnaire">Gestionnaire</a> &nbsp;·&nbsp;
  <a href="#thèmes">Thèmes</a> &nbsp;·&nbsp;
  <a href="#compilation">Compilation</a> &nbsp;·&nbsp;
  <a href="#restauration">Restauration</a>
</p>

<p align="center">
  <a href="https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-kde.desktop"><strong>Télécharger l’installateur KDE Plasma 6 (.desktop)</strong></a> &nbsp;·&nbsp; <a href="#premiers-pas">Vérifier et installer</a>
</p>

## Nouveautés de la 2.9.3

Ouvrez **Design** à côté d’**Affichage** pour essayer les quatre thèmes. Les huit rubriques ont maintenant des icônes assorties et la barre latérale se compacte quand la fenêtre rétrécit.

[![Apparence et couleurs dans Explorateur 11](docs/2.9.3/appearance-fr.png)](docs/2.9.3/appearance-fr.png)

<p align="center"><sub>Les captures utilisent des fichiers, des lecteurs et des sauvegardes de démonstration.</sub></p>

- **Retrouver un réglage.** Appuyez sur <kbd>Ctrl</kbd> + <kbd>F</kbd> dans Design. La recherche accepte les mots sans accents.
- **Comparer avant d’enregistrer.** Essayez une couleur, puis cliquez sur **Voir la fenêtre**. Les deux flèches permettent d’annuler et de rétablir une modification. Validez avec **Enregistrer** ou quittez avec **Annuler**.
- **Naviguer plus vite.** Survolez un onglet pour voir son aperçu. Un clic droit sur **Précédent** ou **Suivant** ouvre l’historique. Dans la corbeille, vérifiez le résumé et confirmez la restauration des éléments sélectionnés ou, sans sélection, des éléments affichés.

**Déjà installé ?** Ouvrez **Dolphin Design → Mises à jour → Vérifier**. Terminez vos transferts et fermez Dolphin avant d’appliquer la mise à jour.

## Premiers pas

**[Télécharger l’installateur KDE Plasma 6 (.desktop)](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-kde.desktop)** &nbsp;·&nbsp; [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-kde.desktop.sig) &nbsp;·&nbsp; [Clé publique](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/release.pub) &nbsp;·&nbsp; [Tous les fichiers de la V2.9.3](https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.9.3)

**Un seul lanceur pour les distributions Linux sous KDE Plasma 6.** Téléchargez `dolphin-design-2.9.3-kde.desktop`, quelle que soit votre distribution. Il vérifie la session, Dolphin, le processeur et les bibliothèques. La détection fonctionne hors ligne.

- **Si les binaires conviennent**, le gestionnaire s’ouvre directement. Le kit intégré a été compilé sous Fedora Kinoite 45 x86_64 avec Dolphin 26.12.
- **Si une compilation est nécessaire**, notamment sur ARM64, le lanceur utilise les sources incluses. Il faut les [outils de développement](#compilation). La compilation et les tests prennent quelques minutes. Aucun paquet système n’est installé.
- **Prérequis** · Dolphin natif, Python 3.11+ avec `tarfile.data_filter`, OpenSSL 3+, Qt 6 et les outils KDE. Les sessions hors Plasma 6 et les versions Flatpak ou Snap de Dolphin sont bloquées. Une installation reste soumise aux contrôles locaux.

### Installer ou mettre à jour

1. **Enregistrez le fichier `.desktop`** dans un dossier local. Vérifiez sa signature avant la première ouverture avec les commandes ci-dessous. Le fichier contient le kit et les sources. Aucune extraction ni commande `sudo` n’est nécessaire.
2. **Double-cliquez dans Dolphin.** Si KDE affiche ces deux fenêtres, choisissez **Lancer**, vérifiez que le programme s’appelle **Installer Dolphin Design**, puis cliquez sur **Continuer**.
3. **Terminez vos transferts et fermez les fenêtres de Dolphin.** Si le gestionnaire affiche **Dolphin est ouvert**, cliquez sur cette ligne pour terminer les contrôles. L’installation concerne uniquement votre compte et attend votre confirmation.

| 1 · Lancer | 2 · Continuer |
| :---: | :---: |
| [![Dolphin propose d’ouvrir le fichier ou de le lancer](docs/2.9.3/choose-fr.png)](docs/2.9.3/choose-fr.png) | [![KDE demande de confirmer le lancement d’Installer Dolphin Design](docs/2.9.3/trust-fr.png)](docs/2.9.3/trust-fr.png) |

KDE peut modifier le fichier lorsque vous lui accordez votre confiance. Gardez une copie intacte pour revérifier sa signature. Le fichier `install.desktop` du dépôt, lui, doit rester avec les autres fichiers du projet.

<details>
<summary><strong>Le gestionnaire indique que Dolphin est ouvert</strong></summary>

[![Le gestionnaire propose de terminer les contrôles après la fermeture de Dolphin](docs/2.9.3/open-fr.png)](docs/2.9.3/open-fr.png)

</details>

[![Premier lancement de Dolphin Design 2.9.3 avec les quatre thèmes, les contrôles de compatibilité et le bouton Installer](docs/2.9.3/start-fr.png)](docs/2.9.3/start-fr.png)

<p align="center"><sub>Premier lancement · Graphite sélectionné · Contrôles de compatibilité réussis</sub></p>

| Première installation | Depuis une version précédente |
| --- | --- |
| Dans **Accueil**, choisissez un thème, puis **Installer**. Sélectionnez votre mode de mise à jour et confirmez. | Dans le nouveau gestionnaire, choisissez **Mises à jour → Kit local → Appliquer**. Le gestionnaire conserve vos réglages et sauvegarde le design actuel si ses fichiers sont intacts. |

Le mode **Manuel** est sélectionné par défaut. Pour vérifier le résultat, relancez Dolphin depuis le menu des applications KDE. Ouvrez **Dolphin Design** pour changer de thème, modifier la fréquence des mises à jour ou [restaurer une sauvegarde](#restauration).

<details>
<summary><strong>Vérifier la signature du fichier .desktop avant de l’ouvrir</strong></summary>

[Empreintes du lanceur KDE](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/SHA256SUMS)

Enregistrez le lanceur, sa signature et la clé publique dans le même dossier. Exécutez ces commandes depuis ce dossier pour contrôler l’empreinte de la clé puis la signature du lanceur.

```bash
kit=dolphin-design-2.9.3-kde.desktop
echo '367d786e962449360dbf53e4c7dfe44ee4dfef0ef9d4a14273987b5216c09fc5  release.pub' | sha256sum --check - &&
openssl pkeyutl -verify -rawin -pubin -inkey release.pub -sigfile "$kit.sig" -in "$kit"
```

Si une vérification échoue, interrompez l’installation. Pour vérifier l’archive ou les sources, adaptez le nom du fichier et utilisez la signature correspondante avec la même commande OpenSSL.

</details>

<details>
<summary><strong>Autres téléchargements · .run, kits Linux et sources</strong></summary>

| Fichier | Utilisation |
| --- | --- |
| [Lanceur Fedora 45 x86_64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.desktop) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.desktop.sig) | Copie du lanceur KDE pour les liens propres à Fedora. |
| [Option terminal · .run](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.run) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.run.sig) | Si KDE ne lance pas le fichier `.desktop`, vérifiez la signature du `.run` avec les commandes ci-dessus en adaptant `kit`, puis exécutez `python3 -I "$kit" --check && python3 -I "$kit"`. |
| [Sources V2.9.3](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-source.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-source.tar.gz.sig) | Pour une autre distribution, architecture ou série de Dolphin, [compilez localement](#compilation). |
| [Archive Fedora 45](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-fedora45-x86_64.tar.gz.sig) | Pour examiner les fichiers ou utiliser le terminal, extrayez le kit vérifié puis lancez `python3 installer.py gui`. |
| [Linux x86_64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-x86_64.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-x86_64.tar.gz.sig) | Kit Fedora avec sources de secours. Le gestionnaire vérifie les bibliothèques et lance une compilation locale si nécessaire. |
| [Linux aarch64](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-aarch64.tar.gz) · [Signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-linux-aarch64.tar.gz.sig) | Sources signées pour ARM64. La compilation sur la machine cible nécessite les outils de développement. |
| [Empreintes SHA-256](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/SHA256SUMS) | Enregistrez ce fichier à côté des téléchargements et lancez `sha256sum --check --ignore-missing SHA256SUMS`. Vérifiez que le fichier attendu est bien contrôlé. |

Pour utiliser les commandes qui suivent, extrayez le kit vérifié. Si vous avez choisi les sources, [compilez-les](#compilation) avant de lancer le gestionnaire.

</details>

<details>
<summary><strong>Essayer avec un profil temporaire avant installation</strong></summary>

```bash
python3 preview.py --explorer
```

La démonstration ouvre **Ce PC** et **Documents** dans le thème Explorateur 11. Pour essayer Graphite, le thème par défaut, lancez `python3 preview.py`. Dans l’onglet du dossier personnel, sélectionnez `Bienvenue.txt` et appuyez sur <kbd>Espace</kbd> pour afficher l’aperçu rapide.

> [!WARNING]
> La démonstration affiche vos **vrais lecteurs** avec les droits de votre compte. Les modifications effectuées ailleurs touchent vos fichiers réels. Ne placez aucun fichier personnel dans le dossier temporaire. Il est normalement supprimé à la fermeture et peut disparaître au redémarrage.

</details>

<details>
<summary><strong>Installer depuis un terminal</strong></summary>

```bash
python3 installer.py diagnose
python3 installer.py install --updates manual
python3 installer.py check
```

Utilisez `--updates notify --frequency daily` pour les notifications quotidiennes ou `--updates auto --frequency weekly` pour l’installation automatique hebdomadaire. La commande `python3 installer.py preferences --updates manual` arrête les vérifications planifiées.

Lors de la première installation, ajoutez `--theme graphite`, `--theme slate`, `--theme porcelain` ou `--theme explorer` à la commande `install`. Le gestionnaire ajoute un lanceur, un raccourci, la palette et les icônes pour votre compte. Il conserve les réglages natifs de Dolphin pour le dossier de départ, la restauration des onglets et la confirmation de fermeture.

</details>

## Le gestionnaire

![Accueil de Dolphin Design avec l’aperçu d’Explorateur 11, les quatre thèmes et un point de restauration local](docs/2.9.3/manager-fr.png)

<p align="center"><sub>Accueil du gestionnaire · Explorateur 11 actif · Profil de démonstration</sub></p>

Utilisez <kbd>Alt</kbd> + <kbd>1</kbd> pour revenir à **Accueil**. Sélectionnez un thème pour le prévisualiser, puis choisissez **Appliquer le thème**. Le gestionnaire peut reprendre la palette du thème ou conserver Graphite.

| Mises à jour · Alt + 2 | Sauvegardes · Alt + 3 | Maintenance · Alt + 4 |
| :---: | :---: | :---: |
| [![Mode manuel et canal stable avec les nouveautés en français](docs/2.9.3/updates-fr.png)](docs/2.9.3/updates-fr.png) | [![Deux sauvegardes locales dont la copie Atelier épinglée](docs/2.9.3/backups-fr.png)](docs/2.9.3/backups-fr.png) | [![Analyse, réparation et retour à Dolphin natif](docs/2.9.3/maintenance-fr.png)](docs/2.9.3/maintenance-fr.png) |
| Choisissez un mode de mise à jour et lisez les nouveautés en français ou en anglais. | Nommez une copie et épinglez-la pour la conserver au-delà de la limite choisie. | Analysez les modules, consultez le rapport local ou réparez le design. |

### Choisir le mode de mise à jour

À l’installation ou dans **Mises à jour → Préférences**, choisissez le canal stable ou bêta et un mode.

| Manuel · par défaut | Vérifier et me prévenir | Installer automatiquement |
| :---: | :---: | :---: |
| [![Installation manuelle sur le canal stable](docs/2.9.3/install-fr.png)](docs/2.9.3/install-fr.png) | [![Notification quotidienne dans Plasma](docs/2.9.3/notify-fr.png)](docs/2.9.3/notify-fr.png) | [![Installation automatique hebdomadaire](docs/2.9.3/auto-fr.png)](docs/2.9.3/auto-fr.png) |
| Aucune tâche en arrière-plan. Cliquez sur **Vérifier** pour consulter GitHub. | Plasma vous prévient dès qu’une version est disponible. Vous choisissez quand l’installer. | Le gestionnaire attend la fermeture de Dolphin, vérifie le kit, sauvegarde le design et installe la mise à jour. |

Les deux derniers modes proposent une vérification **tous les jours** ou **toutes les semaines** et nécessitent `notify-send` ou KDialog. La première vérification a lieu peu après l’activation ou la connexion à Plasma. Une erreur peut déclencher une nouvelle tentative au bout d’une heure. Si la session est fermée, la prochaine vérification attend la reconnexion. Repasser en manuel supprime le démarrage automatique. Restaurer une sauvegarde ou désinstaller le design rétablit le mode manuel.

Si le test de démarrage échoue, le gestionnaire rétablit la version précédente. Il vérifie la taille, l’empreinte SHA-256, la signature Ed25519 et le contenu du kit. Il faut OpenSSL 3 ou supérieur et un Python disposant de `tarfile.data_filter`. Les notes de version se lisent directement en français ou en anglais, sans balisage Markdown apparent.

**Mises à jour sur d’autres distributions KDE Plasma 6**

1. Le gestionnaire cherche un kit signé pour votre distribution, sa version et votre architecture. À défaut, il cherche le kit Linux de cette architecture, puis les sources signées. Pour ARM64, l’archive Linux contient uniquement les sources.
2. Après fermeture de Dolphin, le kit vérifie les bibliothèques, la série de Dolphin et le démarrage des modules et du gestionnaire. Si la compilation locale est nécessaire, elle s’exécute avant la sauvegarde et l’installation, y compris en mode automatique. Les fichiers altérés sont refusés.
3. En cas d’outil manquant, consultez **Mises à jour** et la section [Compilation](#compilation). Installez les dépendances adaptées à votre distribution puis relancez **Vérifier**. Le gestionnaire ne modifie aucun paquet système. Une incompatibilité de Dolphin ou un test en échec interrompt l’opération.

Si votre gestionnaire propose uniquement le lien GitHub, vérifiez que vous êtes sur le canal stable et relancez la recherche. Si aucun kit ne convient, utilisez les [sources signées](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.9.3/dolphin-design-2.9.3-source.tar.gz) et suivez le guide de [compilation](#compilation).

Un clic droit sur le fond d’un dossier ouvre un menu sans la rangée de couleurs. Pour changer la couleur, utilisez **Affichage → Couleur du dossier** ou le clic droit sur l’icône du dossier si le module KDE est actif.

## Design

Dans **Barre d’outils**, cochez les commandes utiles puis faites-les glisser pour changer leur ordre. Dans **Animations**, lancez chacun des huit effets avec le bouton ▶. Les durées tiennent compte de la vitesse choisie dans KDE Plasma.

| Personnalisation | Barre d’outils | Animations |
| :---: | :---: | :---: |
| [![Personnalisation](docs/2.9.3/customize-fr.png)](docs/2.9.3/customize-fr.png) | [![Barre d’outils](docs/2.9.3/toolbar-fr.png)](docs/2.9.3/toolbar-fr.png) | [![Animations](docs/2.9.3/motion-fr.png)](docs/2.9.3/motion-fr.png) |

Les **Profils** permettent de partager les réglages sans les chemins personnels. Pour gérer les mises à jour et les sauvegardes, choisissez **À propos → Ouvrir le gestionnaire**.

| Fonctionnalités | Profils | À propos |
| :---: | :---: | :---: |
| [![Fonctionnalités](docs/2.9.3/features-fr.png)](docs/2.9.3/features-fr.png) | [![Profils](docs/2.9.3/profiles-fr.png)](docs/2.9.3/profiles-fr.png) | [![À propos](docs/2.9.3/about-fr.png)](docs/2.9.3/about-fr.png) |

<details>
<summary>Comparer les trois autres thèmes dans Apparence</summary>

| Graphite | Ardoise | Porcelaine |
| :---: | :---: | :---: |
| [![Graphite](docs/2.9.3/appearance-graphite-fr.png)](docs/2.9.3/appearance-graphite-fr.png) | [![Ardoise](docs/2.9.3/appearance-slate-fr.png)](docs/2.9.3/appearance-slate-fr.png) | [![Porcelaine](docs/2.9.3/appearance-porcelain-fr.png)](docs/2.9.3/appearance-porcelain-fr.png) |

</details>


## Thèmes

Comparez le volet **Gérer les lecteurs** dans les quatre thèmes. Cliquez sur une capture pour l’agrandir.

| Graphite · par défaut | Explorateur 11 |
| :---: | :---: |
| [![Gérer les lecteurs sous Graphite](docs/2.9.3/graphite-fr.png)](docs/2.9.3/graphite-fr.png) | [![Gérer les lecteurs sous Explorateur 11](docs/2.9.3/explorer-fr.png)](docs/2.9.3/explorer-fr.png) |
| **Ardoise** | **Porcelaine** |
| [![Gérer les lecteurs sous Ardoise](docs/2.9.3/slate-fr.png)](docs/2.9.3/slate-fr.png) | [![Gérer les lecteurs sous Porcelaine](docs/2.9.3/porcelain-fr.png)](docs/2.9.3/porcelain-fr.png) |

Choisissez votre thème dans **Design → Apparence**. Explorateur 11 conserve les onglets, l’adresse, la recherche et les commandes au même endroit dans **Ce PC** et les dossiers. Pour retrouver cette disposition dans les trois autres thèmes, activez **Design → Général → Barre d’outils unifiée**.

Dans **Personnalisation**, ajustez la densité des barres, la hauteur des lignes et le rayon des coins. **Apparence** regroupe les couleurs d’accentuation. Dans **Animations**, choisissez une vitesse ou désactivez les transitions. Les profils JSON de la version 2.3 restent compatibles.

### Choisir le dossier de démarrage

Dans **Design → Général → Au démarrage**, choisissez **Ce PC** (par défaut), **Dossier personnel**, **Selon Dolphin** ou **Choisir un dossier…**. Validez avec **Enregistrer**. Ce choix s’applique au prochain lancement sans destination et au bouton **Ouvrir Dolphin** du gestionnaire. Un raccourci vers un dossier ou un fichier reste prioritaire.

Si le dossier est inaccessible, **Ce PC** s’ouvre à sa place. Le choix reste enregistré pour le prochain démarrage. Il est inclus dans les sauvegardes locales et exclu des profils JSON exportés.

| Choix du dossier de démarrage | Documents en vue Icônes |
| :---: | :---: |
| [![Choix du dossier de démarrage](docs/2.9.3/startup-fr.png)](docs/2.9.3/startup-fr.png) | [![Documents en vue Icônes](docs/2.9.3/documents-fr.png)](docs/2.9.3/documents-fr.png) |

### Gérer les lecteurs

Dans **Ce PC**, un clic ouvre un lecteur connecté. Pour le retirer de la vue et de la barre latérale, faites un clic droit et choisissez **Masquer le lecteur**. Le disque système reste visible. Cliquez sur **Annuler** juste après le masquage ou utilisez **Gérer les lecteurs → Réafficher**. **Tout réafficher** annule tous les masquages manuels.

- Par défaut, les clés débranchées et les téléphones que KDE Connect signale hors ligne disparaissent et reviennent à la reconnexion. Les partages réseau enregistrés restent disponibles.
- **Déconnectés récemment** garde en mémoire au maximum cinq entrées pendant 24 heures, au plus tard jusqu’à la fermeture de la fenêtre. Désactivez **Masquer les lecteurs absents** pour les voir en grisé.
- Les masquages manuels restent enregistrés localement pour les lecteurs identifiables. Pour un support sans identifiant stable, le masquage prend fin au débranchement. Masquer un lecteur préserve les fichiers, les montages et les associations KDE Connect.

Depuis la 2.8.1, le masquage d’une clé USB dépend à la fois du volume et du matériel. Deux copies du même volume sur des clés identifiables peuvent ainsi être masquées séparément. Si une clé avait été masquée en 2.8.0, masquez-la de nouveau pour confirmer le choix sur le bon support.

Dans les quatre thèmes, **Gérer les lecteurs** se referme avec la croix, le bouton de la barre d’outils ou la touche <kbd>Échap</kbd>. Les cartes reprennent progressivement leur place. Dans une fenêtre étroite, cliquez aussi en dehors du volet pour le fermer. Le mouvement suit la vitesse choisie dans Dolphin Design et respecte la désactivation des animations dans Plasma.

| Ce PC avec le volet fermé | Volet en fenêtre étroite |
| :---: | :---: |
| [![Ce PC avec le volet fermé](docs/2.9.3/overview-fr.png)](docs/2.9.3/overview-fr.png) | [![Volet en fenêtre étroite](docs/2.9.3/compact-fr.png)](docs/2.9.3/compact-fr.png) |

**Taille des fichiers.** En vue **Détails**, Dolphin Design choisit automatiquement l’unité selon la taille de chaque fichier (o, Ko, Mo, Go, To). Pour afficher toute la colonne en Ko, ouvrez **Design → Général → Taille des fichiers**, choisissez **Toujours en Ko** et enregistrez.

| Automatique · par défaut | Toujours en Ko |
| :---: | :---: |
| [![Automatique · par défaut](docs/2.9.3/automatic-fr.png)](docs/2.9.3/automatic-fr.png) | [![Toujours en Ko](docs/2.9.3/kilobytes-fr.png)](docs/2.9.3/kilobytes-fr.png) |

Le mode automatique utilise des unités décimales (1 Ko = 1 000 octets). **Toujours en Ko** arrondit au multiple supérieur de 1 024 octets. Un fichier vide affiche 0 Ko. Le tri conserve la taille exacte et les dossiers gardent leur nombre d’éléments.

## Sélectionner des fichiers

Passez en vue **Détails** avec <kbd>Ctrl</kbd> + <kbd>3</kbd>. Faites glisser la souris dans la marge à gauche des icônes ou utilisez <kbd>Ctrl</kbd> + <kbd>A</kbd> pour tout sélectionner.

- **Pour sélectionner**, faites glisser la souris dans la marge ou dans l’espace après les noms, même sur une ligne déjà sélectionnée. Les flèches <kbd>→</kbd> et <kbd>←</kbd> permettent toujours de déplier et replier les dossiers lorsque cette fonction est activée.
- **Pour déplacer un élément**, saisissez son icône ou son nom. La barre flottante permet de copier les éléments sélectionnés, de les mettre à la corbeille ou de vider la sélection. Son compteur se raccourcit dans les volets étroits.

| Sélection multiple | Envoyer vers |
| :---: | :---: |
| Dès le deuxième élément sélectionné, la barre apparaît au-dessus de la liste. Elle suit le volet actif sans décaler les fichiers ni réserver de bande en bas. | Dans les sous-menus, un espace sépare les noms longs comme **Dossier personnel** et **Dossier racine** de la flèche qui ouvre le niveau suivant. |

## Raccourcis et gestes utiles

| Menu contextuel | Onglets et espaces de travail | Aperçu rapide |
| :---: | :---: | :---: |
| Un clic droit affiche les actions courantes. **Maj+F10** ouvre le menu KDE complet. | Faites un clic droit sur un onglet pour l’épingler, le grouper ou enregistrer une disposition. | Sélectionnez un fichier local et appuyez sur **Espace**. Parcourez la liste avec **←** et **→**. |

Dans les réglages du design, activez **Fonctionnalités → Menus classiques de KDE** pour les retrouver. Pour vérifier la destination d’un glisser-déposer, survolez un dossier. Maintenez **Ctrl** pour copier ou **Maj** pour déplacer.

Rouvrir un espace ajoute ses onglets à ceux déjà ouverts. Chaque espace retient jusqu’à 64 dossiers locaux, dont Ce PC. Les recherches et les URL distantes sont exclues. Le fichier privé `$XDG_STATE_HOME/dolphin-design/workspaces.json` contient des chemins de dossiers et reste séparé des préréglages exportés.

| Action | Comment faire |
| --- | --- |
| Réorganiser la barre latérale | Maintenez le bouton gauche sur un titre pour soulever la section. Relâchez à la position voulue ou appuyez sur <kbd>Échap</kbd> pour annuler. Au clavier, placez le focus sur le titre, puis utilisez <kbd>Maj</kbd> + <kbd>↑</kbd> ou <kbd>↓</kbd>. |
| Filtrer les lecteurs | Dans **Ce PC**, <kbd>Ctrl</kbd> + <kbd>F</kbd> recherche aussi dans les groupes repliés. Effacez le filtre pour rétablir leur disposition. |
| Examiner une partition | Dépliez **Volumes non montés**. Cliquez sur un volume pour consulter ses informations. Seul le bouton **Monter** demande le montage. |
| Consulter un fichier local | <kbd>Espace</kbd> ouvre l’aperçu des images, PDF et des 256 premiers Kio des fichiers texte UTF-8 ou JSON. <kbd>Échap</kbd> le ferme. <kbd>F11</kbd> affiche ou masque le panneau d’aperçu séparé. |
| Comparer deux dossiers | <kbd>F3</kbd> bascule en vue scindée. Si vous ouvrez **Ce PC** depuis cette vue, les deux dossiers restent dans l’onglet précédent. |
| Changer la présentation des lecteurs | Dans **Ce PC**, utilisez <kbd>Ctrl</kbd> + <kbd>1</kbd> pour la grille ou <kbd>Ctrl</kbd> + <kbd>3</kbd> pour la liste. Le tri des lecteurs est indépendant de celui des dossiers. |
| Organiser les onglets | Faites un clic droit sur un onglet pour l’épingler, créer un groupe ou réorganiser les groupes. Les commandes de fermeture groupée du design préservent les onglets épinglés. |
| Colorer un dossier | Sélectionnez un dossier local et ouvrez **Affichage → Couleur du dossier**. Vérifiez la cible indiquée en haut du menu. Pour annuler, choisissez **Rétablir l’icône du dossier**. |
| Affiner une recherche | Filtrez par type, date et taille. Un clic droit sur la sélection permet de copier les chemins, de renommer les fichiers ou de les mettre à la corbeille. Revérifiez la sélection si les résultats changent. |

## Compilation

Depuis la racine du projet extrait ou du dépôt Git, exécutez ces commandes dans un environnement correspondant au bureau cible.

```bash
./build.sh
python3 preview.py
```

Le script compile le gestionnaire Qt et les deux modules, exécute CTest et prépare le kit dans `resources/`. Fermez l’aperçu puis exécutez `python3 installer.py gui` pour ouvrir le gestionnaire compilé.

<details>
<summary><strong>Dépendances, exemples de paquets et tests</strong></summary>

- Dolphin natif sous Linux, Bash, Python 3.11 ou supérieur, CMake 3.20 ou supérieur, Make ou Ninja et compilateurs C11 et C++20.
- Fichiers de développement de Qt 6.8 ou supérieur pour Core, Gui, Widgets, Xml, Pdf et PdfWidgets. Bibliothèques de développement KIO et Solid de KDE Frameworks 6.
- Modules KIO de recherche de fichiers et WebDAV pour les tests, dont le paquet KIO Extras de votre distribution. Le lanceur et l’installation utilisent `ldd`, `kreadconfig6` et `kwriteconfig6`. KDialog et FFprobe sont facultatifs.

| Système | Exemples de paquets de développement |
| --- | --- |
| Fedora | `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel` |
| Debian 13 | `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev` |

Pour un SDK extrait, utilisez `./build.sh -DDOLPHIN_SDK_ROOT=/chemin/vers/sdk/usr`. Relancez les tests avec `ctest --test-dir build --output-on-failure`.

**Validation locale** · 19 suites CTest réussies, dont 93 tests Python, sous Fedora Kinoite 45, x86_64, Plasma 6 et Dolphin natif 26.12. La compilation de secours a été testée sur cette machine. La détection des autres distributions et architectures a été simulée. La compatibilité de chaque combinaison nécessite un test local.

</details>

## Restauration

- **Revenir à une sauvegarde** — Dans **Sauvegardes**, choisissez la copie puis **Restaurer**. Le gestionnaire vérifie les fichiers, puis rétablit le design et ses préférences. Le gestionnaire actuel reste en place.
- **Retrouver l’interface d’origine** — Dans **Maintenance**, choisissez **Repasser à Dolphin natif**. Utilisez ensuite **Réactiver le design** pour retrouver votre thème.
- **Désinstaller** — **Désinstaller le design** conserve le gestionnaire et les sauvegardes. **Tout supprimer** efface aussi les copies épinglées et exige de saisir `SUPPRIMER`.

> [!IMPORTANT]
> Les sauvegardes du design peuvent contenir les chemins de vos favoris et dossiers personnalisés. Gardez-les privées. Elles ne couvrent pas les documents. Le gestionnaire conserve par défaut les trois dernières copies, en plus des copies épinglées. Vous pouvez choisir une, trois ou cinq copies récentes.

<details>
<summary><strong>Commandes de récupération et de maintenance</strong></summary>

Fermez Dolphin avant de changer de mode. Exécutez la commande voulue depuis le kit, puis rouvrez Dolphin.

| Objectif | Commande |
| --- | --- |
| Retrouver l’interface native en gardant le design disponible | `python3 installer.py safe` |
| Vérifier la compatibilité et réactiver le design | `python3 installer.py enable` |
| Contrôler les modules installés | `python3 installer.py check` |
| Rétablir la version précédente vérifiée | `python3 installer.py rollback` |
| Désinstaller le design | `python3 installer.py uninstall` |
| Créer une copie épinglée | `python3 installer.py backup --name "Référence" --pinned` |
| Afficher les identifiants de sauvegarde | `python3 installer.py diagnose` |
| Vérifier et restaurer une copie | `python3 installer.py restore --id ID` |
| Vérifier puis réparer avec le kit de même version | `python3 installer.py audit` puis `python3 installer.py repair` |

La commande distincte `rollback` utilise une copie des modules créée lors d’une mise à jour compatible. La restauration vérifie les fichiers et leur démarrage, conserve le gestionnaire et les préférences et utilise cette copie une seule fois. Le mode natif rétablit les réglages gérés sans désinstaller le design. Si une opération est interrompue, utilisez **Récupérer** ou `python3 installer.py recover`. Après désinstallation, le kit local et le gestionnaire restent disponibles.

</details>

<details>
<summary><strong>Fonctionnement du lanceur et contrôles de compatibilité</strong></summary>

Le lanceur de votre compte, `~/.local/bin/dolphin`, charge deux modules dans Dolphin avec `LD_PRELOAD`. Ils dépendent d’interfaces internes. L’exécutable système reste dans `/usr/bin/dolphin`. Le lanceur vérifie les empreintes des modules, la série de Dolphin et les dépendances. Il répète un essai hors écran après les changements pertinents. Ce contrôle au démarrage ne couvre pas toutes les interactions.

En cas d’échec, Dolphin démarre sans les modules. Les couleurs et les icônes peuvent rester actives. Le mode de secours les rétablit également. Après un changement de série de Dolphin, recompilez et réinstallez le design. Pour le style facultatif Union, utilisez `QT_STYLE_OVERRIDE=Union python3 installer.py check`.

</details>

<details>
<summary><strong>Données locales, partage des profils et effacement de l’historique</strong></summary>

Un profil JSON exporté contient les choix d’affichage et les options activées. Il exclut les chemins récents, les couleurs des dossiers, les groupes d’onglets et les favoris. Voici les emplacements XDG par défaut.

| Emplacement | Contenu |
| --- | --- |
| `~/.config/autostart/dolphin-design-updates.desktop` | Présent uniquement si les vérifications planifiées sont activées. |
| `~/.config/dolphin-design.json` | Préférences du design. |
| `~/.config/dolphin-folder-colors.json` | Chemins locaux et couleurs. Déplacer un dossier peut rompre l’association. |
| `~/.config/dolphin-{favorites,drives,sections}.ini` | Fichiers distincts pour les favoris, les lecteurs et les sections de la barre latérale. |
| `~/.local/state/dolphin-design/tabs.ini` | Jusqu’à 15 chemins locaux récents en clair, épingles et noms de groupes. La restauration des groupes dépend de la réouverture des mêmes onglets dans le même ordre. |
| `~/.local/state/dolphin-design/` | État de l’installation, journal des opérations et archives des conflits dans `backups/`. |
| `~/.local/state/dolphin-design/snapshots/` | Copies du design et des préférences. |
| `~/.local/share/dolphin-design-kit/` | Copie locale du kit. |

Faites un clic droit sur un onglet, puis choisissez **Dossiers récents → Effacer l’historique des dossiers**. Désactivez **Dossiers récents** dans les réglages pour arrêter l’enregistrement de nouveaux chemins. KDE gère son propre historique séparément. La désinstallation conserve le kit, les préférences, l’historique et le raccourci du gestionnaire.

Le design suit la langue de la session. Utilisez `DOLPHIN_DESIGN_LANGUAGE=fr` ou `en` pour la remplacer. Les traductions natives de Dolphin dépendent des paquets de langue KDE.

</details>

---

**Dolphin Design** est un projet communautaire indépendant. Le code, les styles et les icônes du projet sont sous licence [GPL-2.0-or-later](LICENSE). Les palettes adaptées de KDE Breeze sont sous licence [LGPL-2.0-or-later](LICENSE.Breeze). Les crédits figurent dans chaque palette.
