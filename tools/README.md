# Release signing

For new releases, publish `-kde.desktop` as the primary installer. The platform-specific launcher remains available. The manager and the modules must pass local checks. A different CPU or incompatible libraries trigger a local build from signed sources, followed by another check.

To add a launcher to an existing release, use its original signed native kit and the adjacent `.sig` with the matching checkout and public key. Use a fresh output directory.

```bash
python3 tools/package.py --key "$SIGNING_KEY" --kde-from "$NATIVE_KIT" --output "$NEW_ASSETS"
(cd "$NEW_ASSETS" && sha256sum --check SHA256SUMS-kde)
```

Upload only the new KDE launcher, its detached signature and `SHA256SUMS-kde`. Keep all existing assets and tags intact.

Keep every generated asset and its exact name. The packager signs the platform kit and the architecture-independent `-source.tar.gz` archive. It copies each signed pair to the appropriate `-linux-ARCH.tar.gz` name for older managers. The host architecture gets the native kit with source fallback. The other compatibility names (x86_64 and aarch64) contain sources only. A copy has the same digest and detached signature as its original. Always test discovery from an older manager. Never rename a foreign binary to match a different architecture.

The packager also creates a standalone `.desktop` and its detached signature. It embeds the signed `.run` in short comment lines so KDE can skip the data when listing the folder. The kit includes only the current eight theme previews. Keep older screenshots in the Git repository. The launcher checks its SHA-256 digest and passes it to Python in isolated mode. The inner installer verifies the signed kit before extraction. No web download is needed at launch. Verify the outer signature before KDE marks the file as trusted, since KDE can add a line to the file. The embedded checks alone cannot authenticate a replacement launcher.

Test a copy with mode `0644` under a regular KDE Plasma 6 account. Double-click it in Dolphin, confirm the KDE prompts and check that the manager opens without installing. Keep the platform and architecture in release filenames. Only advertise builds actually tested with the target Dolphin series.

After a clean build and test run, create the release outside the repository. Keep the matching Ed25519 signing key outside the checkout with owner-only permissions. Do not commit the signing key or upload it with the release.

```bash
python3 tools/package.py --key "$SIGNING_KEY" --output "$ARTIFACTS"
(cd "$ARTIFACTS" && sha256sum --check SHA256SUMS)
```

The output directory must be new. The build host determines the target distribution and architecture. Check the installer with `./<filename>.run --check` and test it in a disposable Plasma profile before publishing. Ship the `.desktop`, `.run` and `.tar.gz` files with their matching detached `.sig` files and `SHA256SUMS` under the exact version tag. The manager uses the signed `.tar.gz` and the digest from GitHub Releases. A missing signature disables installation from that release. Keep a trusted offline copy of the public key for verifying the outer installer before its first run.

# Signature des versions

Pour une nouvelle version, proposez `-kde.desktop` en premier. Le lanceur propre à la plateforme reste disponible. Le lanceur KDE contrôle le gestionnaire et les modules. Si le processeur ou les bibliothèques diffèrent, il peut compiler et tester les sources signées.

Pour ajouter un lanceur à une version existante, utilisez la commande `--kde-from` ci-dessus avec le kit natif signé d’origine, son fichier `.sig` voisin et la clé publique correspondante. Publiez le nouveau lanceur KDE, sa signature et `SHA256SUMS-kde` sans remplacer les fichiers existants ni déplacer le tag.

Conservez tous les fichiers produits et leurs noms exacts. Le script signe le kit natif et les sources indépendantes de l’architecture (`-source.tar.gz`). Il copie les archives et leurs signatures sous les noms `-linux-ARCH.tar.gz` reconnus par les anciens gestionnaires. L’architecture de compilation reçoit le kit natif avec les sources de secours. Les autres noms de compatibilité (x86_64 et aarch64) contiennent uniquement les sources. Une copie conserve l’empreinte et la signature de l’original. Testez la détection depuis une version précédente. Ne renommez jamais un binaire pour cibler une autre architecture.

Le script produit aussi un `.desktop` autonome et sa signature détachée. Le lanceur répartit le `.run` signé sur de courtes lignes de commentaires que KDE peut ignorer pendant l’affichage du dossier. Il vérifie son empreinte SHA-256 et le transmet à Python en mode isolé. Le kit inclut uniquement les huit aperçus des thèmes actuels. Les anciennes captures restent dans le dépôt Git. L’installateur vérifie la signature du kit avant extraction. L’ouverture fonctionne hors ligne. Vérifiez la signature externe avant la première ouverture, car KDE peut ajouter une ligne au fichier lors de l’autorisation. Les vérifications internes seules ne permettent pas d’authentifier un lanceur remplacé.

Testez une copie avec les droits `0644` sur un compte ordinaire sous KDE Plasma 6. Double-cliquez dessus dans Dolphin, confirmez les demandes de KDE et vérifiez que le gestionnaire s’ouvre sans rien installer. Conservez la plateforme et l’architecture dans le nom des fichiers publiés. Annoncez uniquement les versions réellement testées avec la série de Dolphin visée.

Après compilation et validation sur une copie de travail propre, utilisez la commande ci-dessus. La clé privée Ed25519 doit correspondre à `resources/release.pub`. Conservez-la hors du dépôt avec des droits réservés à son propriétaire. Gardez une copie de secours sécurisée.

Le répertoire de sortie doit être nouveau. La distribution et l’architecture correspondent à la machine de compilation. Testez le fichier `.run` avec `--check`, puis sur un profil Plasma jetable. Joignez les fichiers `.desktop` et `.run`, l’archive `.tar.gz`, leurs signatures `.sig` et `SHA256SUMS` à la version GitHub correspondante. Le gestionnaire exige la signature et l’empreinte de l’archive pour l’installer. Vérifiez le lanceur choisi avec une copie de confiance de la clé publique avant la première exécution.
