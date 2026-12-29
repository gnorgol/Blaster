# Créer un skin dans Blaster

Le menu **Outils → Blaster – Ajouter un skin** enregistre une entrée dans `/Game/Characters/Skins/DA_BlasterSkins`. Il est disponible dans l’éditeur de niveau, hors partie. Le sélecteur et les bots lisent ce même catalogue. Aucun changement de code n’est nécessaire.

## Essai rapide avec une variante d’Ada

1. Dans le navigateur de contenu, ouvre `Content/Characters/Skins/Outfits`. Duplique `MI_Ada_Jacket` et appelle la copie `MI_Ada_Bronze`.
2. Ouvre la copie. Essaie les paramètres vectoriels `diffuse_color_2` et `B_diffuse_color_1` pour changer les empiècements de la veste. Vérifie la matière sur le personnage et enregistre la copie.
3. Dans `Content/Characters`, recherche `BP_Ada OR T_Portrait_Ada OR MI_Ada_Bronze`. Sélectionne ensemble avec Ctrl le Blueprint **BP_Ada** du dossier Assembled, la texture **T_Portrait_Ada** et l’instance de matériau **MI_Ada_Bronze**.
4. Choisis **Outils → Blaster – Ajouter un skin**. La nouvelle entrée reçoit l’identifiant `Ada_Bronze` et le nom « Ada Bronze ». Le bouton enregistre le catalogue immédiatement.
5. Relance la partie. Ouvre le menu du jeu et parcours les personnages avec les flèches. Vérifie la veste de près et à distance. La préférence du joueur est enregistrée localement.

Pour cet essai, le portrait reste celui d’Ada. Remplace-le ensuite par une capture de ta variante dans le champ **Portrait** du catalogue. Pour Walter, duplique `MI_Walter_Slate` dans le même dossier. Le nom de la copie doit être unique. Pour Victor, utilise `BP_VictorGameplay`, un portrait et une copie de `MI_Victor_Jacket`. Les tenues qui utilisent plusieurs matériaux différents pour le haut nécessitent une modification directement dans le catalogue.

## Tenues du projet

Les vêtements importés sont dans `Content/Fab/MetaHuman`. Dans Creator, choisis l’élément de garde-robe dont le nom commence par `WI_`, dans la catégorie **Outfits**, puis assemble le personnage. Le projet utilise ces deux tenues.

| Personnage | Tenue Fab | Ressource de garde-robe |
| --- | --- | --- |
| Ada et Victor | [Techwear, Epic Games](https://www.fab.com/listings/9e04c752-1979-4723-b78f-6d24afc532bc) | `WI_OA_techwearOutfit` |
| Céleste | [Streetwear 12, Paradoox](https://www.fab.com/listings/cb85da0d-4b8e-4ef1-8844-d04a7e02ddad) | `WI_Street_Wear_12` |


La [tenue tactique de RMDavid](https://www.fab.com/listings/8547291f-699f-45b3-87ca-3fdf2db85bb7) est aussi disponible dans le dossier Fab. Les gants se déforment avec l’assemblage Medium testé. Elle est exclue du catalogue jouable.

La fiche **Victor** conserve son identifiant de sauvegarde. Elle utilise la copie **VictorGameplay**. Pour créer une variante à partir de ses proportions de jeu, duplique **VictorGameplay** dans Creator. L’original **Victor** est conservé séparément. Le corps et la tenue de Walter sont composés directement dans le catalogue à partir de pièces du projet.

## Ajouter un nouveau visage

1. Dans `Content/Characters/Creator`, crée un **MetaHuman Character** ou duplique un personnage existant sous un nouveau nom, par exemple `Nora`. Travaille sur la copie. Personnalise le visage, les cheveux et la silhouette dans MetaHuman Creator.
2. Pour un premier essai, conserve la tenue standard avec t-shirt et short. Dans Creator, génère le rig et télécharge les textures demandées. Cette étape utilise les services MetaHuman d’Epic et peut demander une connexion.
3. Lance l’assemblage **UE Optimized**, qualité **Medium**, avec `/Game/Characters/Assembled` comme dossier de destination. Vérifie que le dossier du personnage est distinct, puis enregistre les ressources créées. Tu dois obtenir un Blueprint, par exemple `BP_Nora`.
4. Importe dans `Content/Characters/Skins` une capture PNG cadrée aux épaules, au format paysage 3:2, par exemple 768 × 512. Nomme la texture `T_Portrait_Nora`. Pour garder une image nette, utilise le groupe de textures **UI** et la compression **UserInterface2D**. Tu peux aussi choisir un portrait provisoire et le remplacer après ton premier essai.
5. Dans `Content/Characters`, recherche `BP_Nora OR T_Portrait_Nora`. Sélectionne ces deux ressources ensemble, sans matériau supplémentaire, puis utilise **Outils → Blaster – Ajouter un skin**. Choisis le Blueprint assemblé, pas le fichier source de Creator.
6. Relance la partie. Vérifie le visage, les vêtements et les cheveux de près et de loin, puis teste le recul et les pas de côté dans le lobby.

## Personnaliser la fiche

Ouvre `DA_BlasterSkins`, déplie **Skins** et la dernière entrée. Modifie **Display Name** pour le nom visible, **Accent** pour sa couleur, **Portrait** pour l’image et **Catchphrase** pour une réplique facultative. Vise une phrase de moins de 45 caractères. Enregistre le catalogue avant de lancer une partie.

Conserve **Skin Id** une fois le personnage publié. Il sert à la sauvegarde et à la sélection en réseau. Un doublon est refusé, même si seule la casse change. Les bots privilégient les apparences les moins représentées et gardent leur choix à la réapparition. Les joueurs et le serveur doivent utiliser la même version du catalogue.

## Si l’ajout est refusé

- **Commande absente** — Vérifie que le plugin Python Editor Script est actif, redémarre le projet et ouvre le menu Outils de l’éditeur de niveau. Le script de démarrage est dans `Content/Python/init_unreal.py`.
- **Sélection incorrecte** — Sélectionne une texture 2D et un seul Blueprint assemblé. La troisième ressource facultative doit être une instance de matériau du haut. Le message d’erreur est aussi dans le journal sous `BlasterTools`.
- **Tenue ou coiffure incompatible** — Les assemblages optimisés Medium avec la tenue standard et les tenues du tableau ont été vérifiés. Les accessoires supplémentaires, vêtements en tissu simulé ou coiffures sans liaison peuvent demander une adaptation. L’outil lit les composants du Blueprint au moment de l’ajout. Si tu réassembles le personnage en changeant les composants, vérifie les références de sa fiche.
