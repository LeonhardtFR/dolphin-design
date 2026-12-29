# Release signing

After a clean build and test run, create the release outside the repository. Keep the matching Ed25519 signing key outside the checkout with owner-only permissions. Do not commit the signing key or upload it with the release.

```bash
python3 tools/package.py --key "$SIGNING_KEY" --output "$ARTIFACTS"
(cd "$ARTIFACTS" && sha256sum --check SHA256SUMS)
```

The output directory must be new. The build host determines the target distribution and architecture. Check the installer with `./<filename>.run --check` and test it in a disposable Plasma profile before publishing. Ship both files with their matching detached `.sig` files and `SHA256SUMS` under the exact version tag. The manager uses the signed `.tar.gz` and the digest from GitHub Releases. A missing signature disables installation from that release. Keep a trusted offline copy of the public key for verifying the outer installer before its first run.

# Signature des versions

Après compilation et validation sur une copie de travail propre, utilisez la commande ci-dessus. La clé privée Ed25519 doit correspondre à `resources/release.pub`. Conservez-la hors du dépôt avec des droits réservés à son propriétaire. Gardez une copie de secours sécurisée.

Le répertoire de sortie doit être nouveau. La distribution et l’architecture correspondent à la machine de compilation. Testez le fichier `.run` avec `--check`, puis sur un profil Plasma jetable. Joignez le fichier `.run`, l’archive `.tar.gz`, leurs deux signatures `.sig` et `SHA256SUMS` à la version GitHub correspondante. Le gestionnaire exige la signature et l’empreinte de l’archive pour l’installer. Vérifiez le fichier `.run` avec une copie de confiance de la clé publique avant la première exécution.
