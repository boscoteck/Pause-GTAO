# Pause GTAO

Pause GTAO est un utilitaire léger pour Windows qui permet de suspendre et de reprendre **GTA V Legacy ou Enhanced** avec deux boutons ou des raccourcis clavier. Il fonctionne sans installation, même lorsque sa fenêtre est réduite.

**[Télécharger Pause GTAO pour Windows 64 bits](https://github.com/boscoteck/Pause-GTAO/releases/latest/download/Pause-GTAO.exe)** · [Voir les versions](https://github.com/boscoteck/Pause-GTAO/releases)

![Fenêtre de Pause GTAO avec les deux commandes et leurs raccourcis par défaut](docs/apercu.png)

## Utilisation

1. Ouvrez `Pause-GTAO.exe` et lancez GTA V dans l’ordre de votre choix.
2. Attendez que l’état **En cours** s’affiche. La détection peut prendre jusqu’à trois secondes.
3. Cliquez sur **Suspendre** pour arrêter temporairement l’exécution du jeu, puis sur **Reprendre** pour continuer.

| Commande | Raccourci par défaut |
|---|---|
| Suspendre | `Ctrl + Maj + F9` |
| Reprendre | `Ctrl + Maj + F10` |

Les raccourcis restent actifs dans les autres applications tant que le jeu est détecté. Vous pouvez choisir une touche seule, comme `$` ou `*`, une combinaison ou aucun raccourci.

## Options

Cliquez sur **Options** ou faites un clic droit dans la fenêtre ou sur l’icône près de l’horloge pour accéder aux réglages.

- **Exécutable du jeu** — détection automatique de `GTA5.exe` et `GTA5_Enhanced.exe`, sélection manuelle et ouverture du dossier dans l’Explorateur.
- **Réduire et Fermer** — choisissez séparément le comportement des deux boutons. Un clic gauche sur l’icône de notification réaffiche la fenêtre.
- **Langue** — passez du français à l’anglais sans redémarrer.
- **Rétablir les paramètres par défaut** — restaurez les réglages d’origine après confirmation.

## À savoir

Pause GTAO agit sur le processus du jeu déjà lancé. Masquer la fenêtre conserve la pause. La commande **Quitter** tente de reprendre le jeu si l’utilitaire l’a suspendu.

Utilisez-le de préférence en mode Histoire hors ligne et évitez les pauses pendant une sauvegarde. La compatibilité avec GTA Online et BattlEye n’est pas garantie.

## Compilation

Le programme est écrit en C++17 avec l’API Win32. Pour le compiler, installez les outils MSVC x64 de Visual Studio Build Tools et le SDK Windows 10 ou 11, puis exécutez `Compiler.cmd` à la racine du dépôt. Le script produit `Pause GTAO.exe`.

[Notice en français / English guide](Lisez-moi.txt)
