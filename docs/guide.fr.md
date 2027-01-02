[← Dolphin Design](../README.fr.md) · [English](guide.md) · **Français**

# Installer et entretenir Dolphin Design 2.13.5

[Vérification](#vérifier-le-lanceur) · [Prérequis](#prérequis) · [Installation](#installation) · [Mises à jour](#mises-à-jour) · [Compilation](#compilation) · [Restauration](#restauration) · [Dépannage](#dépannage) · [Données locales](#données-locales)

## Vérifier le lanceur

Enregistrez les trois fichiers dans le même dossier local. **Vérifiez le lanceur avant sa première ouverture.** KDE peut modifier le fichier lorsque vous lui accordez votre confiance.

| Téléchargement | Rôle |
| --- | --- |
| [dolphin-design-2.13.5-kde.desktop](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-kde.desktop) | Lanceur KDE autonome avec le kit et les sources |
| [dolphin-design-2.13.5-kde.desktop.sig](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-kde.desktop.sig) | Signature Ed25519 du lanceur |
| [release.pub](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/release.pub) | Clé publique du projet |

Ouvrez un terminal dans ce dossier. Le premier contrôle compare l’empreinte SHA-256 de la clé avec celle publiée par le projet. Le second vérifie la signature du lanceur. Si vous avez déjà une copie de confiance de la clé, utilisez-la.

```bash
kit=dolphin-design-2.13.5-kde.desktop
echo '367d786e962449360dbf53e4c7dfe44ee4dfef0ef9d4a14273987b5216c09fc5  release.pub' | sha256sum --check - &&
openssl pkeyutl -verify -rawin -pubin -inkey release.pub -sigfile "$kit.sig" -in "$kit"
```

**Arrêtez-vous si l’un des contrôles échoue.** Téléchargez une nouvelle copie depuis [la page de la version](https://github.com/LeonhardtFR/dolphin-design/releases/tag/v2.13.5). Pour vérifier un autre fichier signé, donnez à `kit` son nom exact et utilisez le fichier `.sig` correspondant.

## Prérequis

- Linux avec une session **KDE Plasma 6** active et le **Dolphin natif** de votre distribution. Utilisez votre compte habituel. L’installateur bloque l’exécution en tant que root ainsi que dans Flatpak et Snap.
- Python 3.11 ou plus récent avec `tarfile.data_filter`, OpenSSL 3 ou plus récent, Qt 6 Widgets et le module de plateforme Qt pour Wayland ou X11.
- `ldd`, `kreadconfig6` et `kwriteconfig6`. Installez les dépendances manquantes avec le gestionnaire de paquets de votre distribution.

Le lanceur vérifie la compatibilité hors ligne. Les binaires inclus ciblent Fedora Kinoite 45 sur x86_64 avec Dolphin 26.12. Sur les autres systèmes, y compris ARM64, le lanceur peut [compiler et tester les sources incluses](#compilation) si nécessaire. L’installation exige la réussite des contrôles locaux. Le lanceur n’installe aucun paquet système.

## Installation

1. Double-cliquez sur le `.desktop` vérifié dans Dolphin. Si KDE le demande, choisissez **Lancer**, vérifiez que le programme s’appelle **Installer Dolphin Design**, puis cliquez sur **Continuer**.
2. Terminez les transferts et fermez toutes les fenêtres de Dolphin. Si le gestionnaire affiche encore **Dolphin est ouvert**, cliquez sur cette ligne pour relancer les contrôles.
3. Pour une première installation, sélectionnez un thème dans **Accueil**, cliquez sur **Installer**, choisissez le mode de mise à jour et confirmez. Pour appliquer un kit plus récent déjà téléchargé, utilisez **Mises à jour → Kit local → Appliquer**.
4. Rouvrez Dolphin depuis le menu des applications de Plasma. Retrouvez les icônes et les thèmes dans **Design → Apparence**. Ouvrez **Dolphin Design** depuis le menu des applications pour gérer les mises à jour et les sauvegardes.

Le lanceur autonome extrait son propre kit. Le fichier `install.desktop` du dépôt nécessite les autres fichiers du projet à ses côtés.

<details>
<summary>Installer depuis un terminal</summary>

Avec votre compte habituel, ouvrez un terminal dans le kit natif vérifié et extrait ou à la racine du projet après compilation.

```bash
python3 installer.py diagnose
python3 installer.py install --updates manual
python3 installer.py check
```

Une première installation utilise **Onyx** par défaut. Pour choisir un thème, ajoutez `--theme onyx`, `--theme graphite`, `--theme slate` ou `--theme porcelain` à la commande. Sans cette option, une mise à jour conserve votre thème.

</details>

## Mises à jour

Ouvrez **Dolphin Design → Mises à jour**. Cliquez sur **Vérifier** pour lancer une recherche immédiate ou sur **Préférences** pour choisir un canal et une fréquence.

| Mode | Fonctionnement |
| --- | --- |
| **Manuel** · par défaut | Le gestionnaire consulte GitHub à votre demande. Aucune tâche ne tourne en arrière-plan. |
| **Vérifier et me prévenir** | Plasma vous avertit lorsqu’une version est disponible. Vous choisissez quand l’installer. |
| **Installer automatiquement** | Le gestionnaire attend la fermeture de Dolphin, vérifie le kit et sauvegarde le design actuel avant la mise à jour. |

Les vérifications planifiées s’exécutent chaque jour ou chaque semaine pendant votre session et nécessitent `notify-send` ou KDialog. Choisissez **Stable** pour les versions publiées ou **Bêta** pour inclure les préversions. Le retour au mode manuel supprime l’entrée de démarrage automatique des mises à jour.

Le gestionnaire cherche un kit signé pour votre distribution, puis une archive Linux pour votre processeur, puis les sources signées. Il vérifie la taille, l’empreinte SHA-256, la signature et le contenu de l’archive. Si une compilation s’impose, elle doit réussir et tous les tests doivent passer, même en mode automatique.

## Compilation

Utilisez une copie du dépôt ou téléchargez [l’archive des sources](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-source.tar.gz) et sa [signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-source.tar.gz.sig). [Vérifiez](#vérifier-le-lanceur) l’archive avant de l’extraire. Compilez dans un environnement correspondant à votre bureau.

| Composant | Outils et fichiers de développement requis |
| --- | --- |
| Compilation | Bash, CMake 3.20+, CTest, Make ou Ninja, `strip`, compilateurs C11 et C++20 |
| Qt 6.8+ | Core, DBus, Gui, Widgets, Xml, Pdf et PdfWidgets |
| KDE Frameworks 6 | KIO, CoreAddons, Bookmarks et Solid |
| Tests d’intégration | Modules KIO de recherche de fichiers et WebDAV, dont le paquet KIO Extras correspondant |

À la racine du projet, exécutez `./build.sh`. Le script compile le gestionnaire et les deux modules, lance CTest et prépare un kit local dans `resources/`. Lancez `python3 installer.py gui` pour ouvrir le gestionnaire. Pour relancer les tests, utilisez `ctest --test-dir build --output-on-failure`.

<details>
<summary>Exemples de paquets de développement</summary>

- **Fedora** — `cmake make gcc gcc-c++ binutils qt6-qtbase-devel qt6-qtpdf-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-kbookmarks-devel kf6-solid-devel`
- **Debian 13** — `build-essential cmake qt6-base-dev qt6-pdf-dev libkf6kio-dev libkf6coreaddons-dev libkf6bookmarks-dev libkf6solid-dev`

Les noms des paquets varient selon la distribution. Pour utiliser des fichiers de développement déjà extraits, lancez `./build.sh -DDOLPHIN_SDK_ROOT=/chemin/vers/sdk/usr`.

</details>

> [!WARNING]
> Pour essayer un profil temporaire avant l’installation, lancez `python3 preview.py` pour Onyx ou `python3 preview.py --graphite` pour Graphite. L’aperçu peut accéder à **vos vrais disques et fichiers** avec les droits de votre compte. Gardez vos fichiers personnels hors du dossier temporaire, normalement supprimé à la fermeture.

## Après une mise à jour de KDE

Dans **Dolphin Design → Maintenance → Compatibilité**, vérifiez les versions de Dolphin et de Qt ainsi que le style utilisé. Le lanceur peut ouvrir Dolphin en mode natif pendant une réparation. [Diagnostic, mode natif et recompilation locale](2.13.5/README.fr.md)

## Restauration

Terminez les transferts et fermez Dolphin avant toute modification. Ouvrez le gestionnaire **Dolphin Design** depuis le menu des applications.

| Objectif | Marche à suivre |
| --- | --- |
| Conserver une version qui fonctionne | Dans **Sauvegardes**, créez une copie et épinglez-la. Les copies épinglées ne comptent pas dans la limite par défaut de trois copies récentes. |
| Restaurer une version enregistrée | **Sauvegardes → Restaurer** rétablit le design et ses préférences. Le gestionnaire actuel reste installé. |
| Revenir temporairement à Dolphin natif | **Maintenance → Repasser à Dolphin natif**. Choisissez **Réactiver le design** pour revenir. |
| Retirer le design | **Maintenance → Désinstaller le design** conserve le gestionnaire et les points de restauration. |
| Supprimer le gestionnaire et ses données | **Tout supprimer** efface aussi les préférences et toutes les sauvegardes, même épinglées. La confirmation exige de saisir `SUPPRIMER`. |

**Sauvegardez vos documents séparément.** Restaurer une copie, revenir à la version précédente ou désinstaller le design remet les mises à jour en mode manuel.

<details>
<summary>Restaurer depuis un terminal</summary>

Ouvrez le dossier du kit local avec `cd "${XDG_DATA_HOME:-$HOME/.local/share}/dolphin-design-kit"`. Choisissez la commande correspondant à votre situation.

| Objectif | Commande |
| --- | --- |
| Créer une copie épinglée | `python3 installer.py backup --name "Référence" --pinned` |
| Afficher les identifiants des copies | `python3 installer.py diagnose` |
| Vérifier une copie | `python3 installer.py verify-backup --id ID` |
| Restaurer cette copie | `python3 installer.py restore --id ID` |
| Annuler la dernière mise à jour compatible | `python3 installer.py rollback` |
| Repasser à Dolphin natif | `python3 installer.py safe` |
| Vérifier et réactiver le design | `python3 installer.py enable` |
| Récupérer une opération interrompue | `python3 installer.py recover` |

Remplacez `ID` par l’identifiant choisi. La commande distincte `rollback` utilise une copie à usage unique de la version précédente et conserve les préférences actuelles.

</details>

## Dépannage

- **Un dossier ralentit quand il contient un ancien installateur ?** Après l’installation, vous pouvez supprimer le fichier téléchargé `dolphin-design-…-kde.desktop`. Vos réglages et vos sauvegardes restent en place.
- **Le lanceur s’ouvre comme du texte ou ne réagit pas.** Enregistrez-le dans un dossier local et ouvrez-le depuis Dolphin. Vous pouvez aussi télécharger [l’installateur pour terminal](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-fedora45-x86_64.run) et sa [signature](https://github.com/LeonhardtFR/dolphin-design/releases/download/v2.13.5/dolphin-design-2.13.5-fedora45-x86_64.run.sig). [Vérifiez-le](#vérifier-le-lanceur) avec `kit=dolphin-design-2.13.5-fedora45-x86_64.run`, puis exécutez `python3 -I "$kit" --check && python3 -I "$kit"` dans le même terminal.
- **Un ancien gestionnaire propose seulement un lien GitHub.** Choisissez le canal stable et cliquez sur **Vérifier**. Si le kit reste indisponible, ouvrez le lanceur KDE vérifié et appliquez le kit local.
- **Le design a disparu après une mise à jour du système.** Le lanceur de votre compte `~/.local/bin/dolphin` utilise `LD_PRELOAD` pour charger deux modules qui dépendent d’interfaces privées de Dolphin. Si la vérification échoue, il lance Dolphin sans les modules. Repassez en mode natif pour restaurer aussi la palette et les icônes. Une nouvelle série de Dolphin peut nécessiter une recompilation.
- **Un fichier est endommagé.** Consultez **Maintenance**. Exécutez `python3 installer.py audit` depuis le kit local. La réparation exige le kit correspondant à la version installée.

## Collecte de fichiers

Ajoutez des fichiers avec **Maj + Espace** ou **Clic droit → Ajouter à la collecte**. La liste est temporaire et propre à la fenêtre. La vider ne supprime aucun fichier. Dans **Design → Barre d’outils**, vous pouvez modifier le raccourci, masquer la collecte vide ou désactiver la fonction.

## Données locales

Gardez les sauvegardes et rapports de diagnostic privés. Vérifiez les chemins et les informations permettant de vous identifier avant de signaler un problème. Les profils exportés excluent les favoris, chemins et couleurs de dossiers ainsi que les groupes d’onglets.

| Emplacement par défaut | Contenu |
| --- | --- |
| `~/.config/dolphin-design.json` | Réglages du design et choix de démarrage |
| `~/.config/dolphin-folder-colors.json` | Chemins, couleurs et emblèmes des dossiers. Déplacer un dossier peut rompre l’association. |
| `~/.config/dolphin-{favorites,drives,sections}.ini` | Favoris, préférences des lecteurs et sections de la barre latérale |
| `~/.local/state/dolphin-design/` | État de l’installation, historique des onglets, espaces de travail et sauvegardes dans `snapshots/` |
| `~/.local/share/dolphin-design-kit/` | Gestionnaire installé et kit local |

Faites un clic droit sur un onglet et choisissez **Dossiers récents → Effacer l’historique des dossiers** pour vider cette liste. Désactivez **Dossiers récents** pour arrêter l’enregistrement. KDE gère son propre historique séparément.
