# Créer un skin dans Blaster

Le menu **Outils → Blaster – Ajouter un skin** enregistre une entrée dans `/Game/Characters/Skins/DA_BlasterSkins`. Il est disponible dans l’éditeur de niveau, hors partie. Le sélecteur et les bots lisent ce même catalogue. Aucun changement de code n’est nécessaire.

## Personnaliser son personnage en jeu

Si tu lances plusieurs instances sous Windows dans le même dossier de sauvegarde, la première utilise `BlasterSkin.sav`, la deuxième `BlasterSkin_2.sav` et ainsi de suite. Chaque instance garde son profil jusqu'à sa fermeture. Pour retrouver les mêmes personnages lors du prochain test, ouvre les jeux dans le même ordre.

Dans `CommandDeck`, face à la baie vitrée, regarde à gauche de la table Atlas. Le **vestiaire** donne directement sur la passerelle. Entre et avance jusqu’au podium si tu le souhaites. Le choix du personnage est gratuit. La grille affiche huit personnages sur quatre rangées et le compteur indique la position de la sélection. S’il y a plus de huit personnages, utilise les flèches sous la grille pour changer de page. Le DLC Steam déverrouille la personnalisation des tenues, du visage et des accessoires.

Le panneau reste dans la cabine pendant l’essayage. Clique sur les flèches d’une ligne pour modifier la valeur ou utilise les commandes ci-dessous. La ligne active est surlignée. Sans DLC, clique directement sur un nom dans la grille pour essayer le personnage. Le bouton **Voir le DLC sur Steam** (P au clavier ou RB sur la manette) ouvre la fiche du pack dans Steam ou dans le navigateur, sans valider ton choix de personnage.

| Action | Clavier et souris | Manette Xbox |
| --- | --- | --- |
| Entrer dans le vestiaire | E ou Entrée | X |
| Choisir un personnage ou modifier la ligne active | Flèches gauche / droite | Stick gauche ou croix, gauche / droite |
| Sélectionner une ligne | Flèches haut / bas ou molette | Stick gauche ou croix, haut / bas |
| Passer de Tenue à Visage | Tab ou clic sur l’onglet | LB pour Tenue, RB pour Visage |
| Tourner le mannequin | C / V | Stick droit |
| Voir le visage ou la tenue | R | Y |
| Mélanger la tenue | M | Clic sur le stick gauche |
| Réinitialiser le style | Suppr | Clic sur le stick droit |
| Enregistrer et sortir | E ou Entrée | A ou X |
| Annuler et sortir | F ou Retour arrière | B |

La caméra zoome automatiquement sur le visage pour les coiffures et les accessoires. Pendant l’essayage, tu peux passer d’un personnage à l’autre sans perdre tes essais. Seule la tenue du personnage affiché est enregistrée et montrée aux autres joueurs quand tu valides. Annuler abandonne tous les essais. Les tenues enregistrées restent dans la sauvegarde locale `BlasterSkin`, même si le DLC devient indisponible.

## Configurer le DLC Steam

Le jeu **Blaster Multiplayer** conserve l’AppID `2731180` dans `Config/DefaultEngine.ini`. Le DLC **Blaster Multiplayer - Character Customization Pack** utilise `SteamDlcAppId=6059440` sous `[Blaster.Wardrobe]` dans `Config/DefaultGame.ini`. Les fichiers cosmétiques restent dans le jeu de base pour que tous les joueurs puissent voir les tenues des autres.

Le client Windows consulte [BIsDlcInstalled](https://partner.steamgames.com/doc/api/ISteamApps#BIsDlcInstalled). L’hôte vérifie la licence des invités avec [UserHasLicenseForApp](https://partner.steamgames.com/doc/api/ISteamUser#UserHasLicenseForApp) après authentification Steam. Si la licence ne peut pas être vérifiée, le serveur conserve le personnage choisi avec son apparence d’origine. Avant publication, teste les deux rôles avec deux comptes Steam, dont un seul possède le DLC.

## Options de personnalisation

Choisis le haut, le bas et les chaussures séparément. Les boutons **Mélanger** et **Réinitialiser** ne modifient que l’aperçu. Le sac et le t-shirt sous une veste font partie du haut.

| Personnages | Hauts | Bas | Chaussures |
| --- | --- | --- | --- |
| Ettore, Myles, Victor et Walter | T-shirt, sweat, veste tech, sweat ample, parka, bomber, t-shirt relax | Chino, jean, pantalon tech, cargo, habillé, relax | Running, mocassins, tech, bottes, baskets, mules |
| Ada, Céleste, Vivian et Tuya | Veste tech, hoodie, parka, bomber, t-shirt relax | Pantalon tech, short, cargo, habillé, relax | Tech, street, bottes, baskets, mules |

- Sélectionne séparément une couleur pour le haut, le bas et les chaussures. **Origine** rétablit le matériau de la pièce.
- La ligne **Coiffure** propose la coupe d’origine et douze variantes MetaHuman. Utilise gauche et droite pour parcourir les coupes compatibles avec le personnage. Le choix d’une coupe réaffiche les cheveux si tu avais choisi **Rasé**.
- Essaie le bonnet ou la casquette portée dans les deux sens et choisis sa teinte. Pour éviter que les cheveux traversent le tissu, le couvre-chef masque la coiffure. **Aucun** la rétablit. Choisir une coiffure retire aussi le couvre-chef.
- Sur la ligne **Yeux**, la caméra cadre les iris de plus près. Les choix sont **Origine**, **Brun**, **Noisette**, **Vert**, **Bleu** et **Gris**. Sélectionne une autre ligne pour quitter le gros plan. Sur la ligne **Couleur cheveux**, **Origine** reprend la couleur du personnage, quelle que soit la coupe choisie. Une teinte personnalisée s’applique aussi aux sourcils et à la pilosité disponible. **Rasé** sur la ligne des cheveux masque la coiffure.
- Essaie les montures carrées, rondes ou azur. La ligne **Pilosité** propose **Moustache**, **Barbe** et **Rasé** pour les huit personnages. La moustache et la barbe reprennent la couleur des cheveux. **Origine** rétablit la pilosité propre au personnage. Pour une peau naturellement glabre, **Origine** et **Rasé** donnent le même résultat.
- **Réinitialiser** rétablit le style d’origine dans l’aperçu. **Annuler** abandonne le brouillon. **Enregistrer** applique le style et le rend visible aux autres joueurs. Chaque personnage a son propre style dans la sauvegarde locale `BlasterSkin`.

Pour modifier la morphologie, crée une variante dans Unreal avec le guide ci-dessous. Un nouveau personnage dispose par défaut de sa tenue d’origine et des réglages de couleur. Pour rendre les vêtements interchangeables, prépare les maillages décrits plus bas et complète les règles de compatibilité dans `FBlasterStyle::DefaultTop`, `FBlasterStyle::Available` et `FBlasterStyle::Selected` dans `BlasterSkins.cpp`.

Les anciennes sauvegardes sont converties à la lecture par `FBlasterStyle::Migrate`. Conserve les identifiants des pièces déjà publiées. Un choix de couleur ne change pas la géométrie.

### Qualité des cheveux

Dans le menu de pause, ouvre **Graphismes → Qualité des cheveux**. Le choix prend effet immédiatement et reste enregistré sur ce PC. Il concerne le vestiaire, ton personnage, les autres joueurs et les bots. Il ne modifie ni leur sauvegarde ni la couleur de la coiffure.

| Réglage | Rendu |
| --- | --- |
| Performance | Utilise des mèches sur plans texturés sur les modèles Creator. Ettore et Myles conservent leurs mèches individuelles à densité réduite. |
| Équilibré | Affiche les mèches individuelles de près et réduit le détail plus tôt à distance. C’est le réglage par défaut. |
| Ultra | Conserve les mèches individuelles plus loin sur les modèles Creator et augmente l’échantillonnage des contours. À privilégier si la carte graphique le permet. |

Les mouvements dépendent de la simulation prévue pour la coupe. Certaines coupes courtes restent fixes. En gros plan, Équilibré et Ultra utilisent le même niveau de détail géométrique.

### Coiffures selon le personnage

Les six premières coupes après **Origine** sont le plaqué, le dégradé bouclé, les nattes, la queue basse, le carré décoiffé et le chignon tressé.

| Personnage | Coupes de la deuxième rangée |
| --- | --- |
| Ada | Dégradé afro, pixie, carré bouclé, cheveux tirés en arrière, carré à frange, double chignon |
| Céleste | Pixie, carré bouclé, court ébouriffé, cheveux tirés en arrière, carré à frange, double chignon |
| Ettore | Coupe militaire, court ébouriffé, crête souple, court naturel, volume sur le dessus, tempes dégagées |
| Myles | Coupe militaire, vagues 360, court ébouriffé, crête souple, court naturel, volume sur le dessus |
| Victor | Coupe militaire, vagues 360, dégradé afro, court ébouriffé, crête souple, volume sur le dessus |
| Vivian | Pixie, carré bouclé, crête souple, cheveux tirés en arrière, carré à frange, double chignon |
| Tuya | Dégradé afro, pixie, court ébouriffé, cheveux tirés en arrière, carré à frange, double chignon |
| Walter | Coupe militaire, vagues 360, dégradé afro, court ébouriffé, court naturel, boucles serrées |

Dans l’éditeur, Unreal prépare la liaison au premier essayage d’une coupe. Pendant ce chargement, l’aperçu conserve la dernière image et affiche **Préparation de la coiffure…**.

### Compatibilité des nouveaux personnages

Les pièces séparées utilisent les composants `Torso`, `Legs` et `Feet`. Pour une tenue complète sur `Torso`, le vestiaire reconnaît les emplacements contenant `Pant` ou `Short` pour le bas et `Shoe`, `Boot` ou `Slipper` pour les chaussures. Le sac et les sous-couches des vestes gardent leur texture d’origine. Les autres emplacements correspondent au haut. Conserve les paramètres de couleur des matériaux MetaHuman ou reprends le principe de `Studio/M_StreetFabric` avec `BlasterTint` et `BlasterTintWeight`. Les lunettes utilisent les os `head`, `FACIAL_L_Eye` et `FACIAL_R_Eye`. Vérifie le résultat après assemblage, notamment sur un visage très différent.

Pour les yeux de Myles et d’Ettore, `DyeEyes` règle la palette du matériau réfractif. Les autres personnages utilisent la texture d’iris précalculée. Dans `M_eye_eyeball_unified`, `BlasterIrisTint` conserve le motif de cette texture et remplace sa teinte quand l’alpha vaut 1. Par défaut, l’alpha vaut 0 et le matériau conserve les couleurs d’origine. Si tu réimportes les matériaux communs MetaHuman, vérifie ce paramètre.

### Langues du vestiaire et du menu graphique

Le vestiaire et le réglage de qualité des cheveux utilisent la langue du jeu. Le démarrage sur CommandDeck prend en compte la langue du jeu choisie dans Steam. Les paramètres de lancement explicites comme `-culture=fr` ou `-culture=ja` restent prioritaires. Le choix graphique est enregistré par indice, indépendamment du texte affiché.

Pour ajouter une traduction, utilise la cible **Game** du tableau de bord de localisation d’Unreal. Les textes du vestiaire sont dans `BlasterWardrobe` et ceux des cheveux dans `BlasterMenu`. Après la compilation des langues, vérifie la grille avec `-NoWardrobeDLC` et les options de personnalisation avec le profil de test ci-dessous.

### Vérifier le vestiaire après une modification

- Lance CommandDeck en mode jeu avec `-BlasterTestProfile`, puis exécute `Automation RunTests Blaster.Skins`. Le profil de test `BlasterSkinAutomation` isole les essais de la sauvegarde du joueur. L’option `-StudioShots` ajoute les vues de la cabine, de la tenue et du visage dans `Saved/Screenshots/WindowsEditor`.
- Hors Steam, le vestiaire permet de choisir son personnage et garde les styles verrouillés. Pour simuler la personnalisation dans l’éditeur en mode jeu, ajoute `-ini:Game:[Blaster.Wardrobe]:SteamDlcAppId=0` pour cette session. Ajoute `-NoWardrobeDLC` pour forcer le profil sans licence. Ces simulations ne vérifient aucune licence Steam réelle.
- Le test `Blaster.Skins.HairQuality` vérifie le sélecteur, la sauvegarde de test et le changement de détail en jeu. Avec `-StudioShots -GroomShots`, vérifie aussi les captures de face et de profil des huit personnages et compare les modes Performance et Ultra sur Céleste, Tuya et Ettore.
- Pour comparer les iris, ajoute `-IrisShots -StudioShots` au profil de test et exécute `Automation RunTests Blaster.Skins.Studio` avec la personnalisation active. Les captures `IrisMyles0` à `IrisMyles5` montrent la palette dans l’ordre du panneau.
- Pour vérifier la pilosité, lance le même test avec `-FacialShots -StudioShots`. Les captures `FaceHair<SkinId>1`, `2`, `3` et `0` montrent la moustache, la barbe, le visage rasé et le retour à l’apparence d’origine. Le test vérifie les associations aux maillages de visage dans `Studio/Hair/GB_<SkinId>_Mustache_S_Full` et `Studio/Hair/GB_<SkinId>_Beard_S_Full`.
- Pour le contrôle réseau, démarre un hôte sur `/Game/Maps/CommandDeck?listen` et un client sur `127.0.0.1`, tous deux avec `-game -NoSteam -ini:Engine:[OnlineSubsystem]:DefaultPlatformService=Null -ini:Game:[Blaster.Wardrobe]:SteamDlcAppId=0 -BlasterTestProfile -StudioNetwork`. Lance `Automation RunTests Blaster.Skins.Network` sur les deux instances. Le test vérifie les tenues, coiffures, lunettes et couvre-chefs d’Ada et de Victor, puis une mise à jour de la teinte de Victor côté client.

## Essai rapide avec une variante d’Ada

1. Dans le navigateur de contenu, ouvre `Content/Characters/Skins/Outfits`. Duplique `MI_Ada_Jacket` et appelle la copie `MI_Ada_Bronze`.
2. Ouvre la copie. Essaie les paramètres vectoriels `diffuse_color_2` et `B_diffuse_color_1` pour changer les empiècements de la veste. Vérifie la matière sur le personnage et enregistre la copie.
3. Dans `Content/Characters`, recherche `BP_Ada OR T_Portrait_Ada OR MI_Ada_Bronze`. Sélectionne ensemble avec Ctrl le Blueprint **BP_Ada** du dossier Assembled, la texture **T_Portrait_Ada** et l’instance de matériau **MI_Ada_Bronze**.
4. Choisis **Outils → Blaster – Ajouter un skin**. La nouvelle entrée reçoit l’identifiant `Ada_Bronze` et le nom « Ada Bronze ». Le bouton enregistre le catalogue immédiatement.
5. Relance la partie. Ouvre le menu du jeu et parcours les personnages avec les flèches. Vérifie la veste de près et à distance. La préférence du joueur est enregistrée localement.

Pour cet essai, le portrait reste celui d’Ada. Remplace-le ensuite par une capture de ta variante dans le champ **Portrait** du catalogue. Pour Walter, duplique `MI_Walter_Slate` dans le même dossier. Le nom de la copie doit être unique. Pour Victor, utilise `BP_VictorGameplay`, un portrait et une copie de `MI_Victor_Jacket`. Les tenues qui utilisent plusieurs matériaux différents pour le haut nécessitent une modification directement dans le catalogue.

## Tenues du projet

Les vêtements importés sont dans `Content/Fab/MetaHuman`. Dans Creator, choisis l’élément de garde-robe dont le nom commence par `WI_`, dans la catégorie **Outfits**, puis assemble le personnage. Les nouvelles tenues se trouvent aussi dans le vestiaire des huit personnages.

| Personnage ou tenue | Tenue Fab | Ressource de garde-robe |
| --- | --- | --- |
| Ada et Victor | [Techwear, Epic Games](https://www.fab.com/listings/9e04c752-1979-4723-b78f-6d24afc532bc) | `WI_OA_techwearOutfit` |
| Céleste | [Streetwear 12, Paradoox](https://www.fab.com/listings/cb85da0d-4b8e-4ef1-8844-d04a7e02ddad) | `WI_Street_Wear_12` |
| Expédition | [Survivor Outfit, polycornStudio](https://www.fab.com/listings/230a9d3e-f502-4ad2-924d-ee7995693710) | `WI_OA_SurvivorOutfit` |
| Bomber | [Streetwear Parametric Outfit 01, Paradoox](https://www.fab.com/listings/5691adb6-a02c-4fe9-b67b-b4b468baf36b) | `WI_Street_Wear_01` |
| Détente | [Casual Wear homme, Wizark Studios](https://www.fab.com/listings/c556fd02-6daa-46a8-b8d9-9994a781905e) | `WI_Casual_M_Outfit` |
| Détente | [Casual Wear femme, Wizark Studios](https://www.fab.com/listings/575d159d-f0ad-44e1-982c-bf36274f97a7) | `WI_Casual_F_Outfit` |


La [tenue tactique de RMDavid](https://www.fab.com/listings/8547291f-699f-45b3-87ca-3fdf2db85bb7) est aussi disponible dans le dossier Fab. Les gants se déforment avec l’assemblage Medium testé. Elle est exclue du catalogue jouable.

La fiche **Victor** conserve son identifiant de sauvegarde. Elle utilise la copie **VictorGameplay**. Pour créer une variante à partir de ses proportions de jeu, duplique **VictorGameplay** dans Creator. L’original **Victor** est conservé séparément. Le corps et la tenue de Walter sont composés directement dans le catalogue à partir de pièces du projet.

## Adapter les tenues et les coiffures

Les trois ensembles ajoutés utilisent des assemblages **UE Optimized Medium** dans `Characters/Skins/Studio/Wardrobe`. Les dossiers `Trail`, `Metro` et `Coast` portent le suffixe `F` pour le corps d’Ada ou `M` pour celui de VictorGameplay. Les deux vestes de Walter ont leurs propres assemblages avec le suffixe `W`. Garde ensemble le corps et le vêtement du même assemblage pour conserver les découpes sous le tissu. Les matériaux de `Studio/Textiles` exposent `BlasterTint` et `BlasterTintWeight`. Une valeur de zéro conserve la texture d’origine.

Le jeu charge les pièces ajustées dans `Studio/Pieces/<SkinId>/SK_<SkinId>_<zone>_<numéro>`. Les zones 0, 1 et 2 correspondent au haut, au bas et aux chaussures. Le corps d’origine pilote les animations. Chaque pièce contient les surfaces de peau découvertes dans la section `ExposedSkin`, qui reprend le matériau du personnage. Les trois niveaux de détail utilisent son squelette.

Pour régénérer les pièces après une modification des sources, compile **BlasterEditor** et lance le code suivant dans un script Python via `UnrealEditor-Cmd -run=pythonscript -script=<fichier.py> -nullrhi`. Cette commande remplace les pièces générées pour le personnage indiqué. Remplace `Ada` par un autre identifiant ou par `All` pour reconstruire les huit séries.

```python
import unreal as u
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world, "Blaster.FitGarments Ada")
```

Pour régénérer uniquement le bomber de Céleste et d’Ada, utilise `Blaster.FitGarments Celeste Ada Bomber` dans la commande ci-dessus. L’outil répare automatiquement le sommet du col lié au pied droit dans la source `MetroF_Outfits`. Le test `Blaster.Skins.SwitchAll` signale les arêtes de plus de 60 cm sur les trois niveaux de détail des pièces générées.

Le choix des sources et les marges aux raccords se trouvent dans `Source/Blaster/Editor/FitGarments.cpp`. Vérifie les raccords du col, de la taille et des chevilles en mouvement avant de publier une nouvelle pièce.

Pour ouvrir ou compiler le projet, installe **MetaHuman Creator Core Data** dans les options d’Unreal Engine 5.9. Les coiffures proviennent du contenu MetaHuman de ce module. Pour chaque visage, le dossier `Studio/Hair` contient une liaison **Groom Binding** nommée `GB_<SkinId>_<Coupe>`. Pour étendre la liste, lie le groom au maillage facial de chaque personnage concerné avec le maillage source de la liaison Epic. Ajoute son numéro aux profils concernés dans `FBlasterStyle::Available`. Ajoute la coupe à la fin de `Cuts` dans `BlasterStyle.cpp`, complète les libellés de `DeckWardrobe.cpp` et augmente `LastHaircut` dans `BlasterSkins.h`. Garde les indices existants pour préserver les sauvegardes.

## Ajouter un nouveau visage

1. Dans `Content/Characters/Creator`, crée un **MetaHuman Character** ou duplique un personnage existant sous un nouveau nom, par exemple `Nora`. Travaille sur la copie. Personnalise le visage, les cheveux et la silhouette dans MetaHuman Creator.
2. Pour un premier essai, conserve la tenue standard avec t-shirt et short. Dans Creator, génère le rig et télécharge les textures demandées. Cette étape utilise les services MetaHuman d’Epic et peut demander une connexion.
3. Lance l’assemblage **UE Optimized**, qualité **Medium**, avec `/Game/Characters/Assembled` comme dossier de destination. Vérifie que le dossier du personnage est distinct, puis enregistre les ressources créées. Tu dois obtenir un Blueprint, par exemple `BP_Nora`.
4. Importe dans `Content/Characters/Skins` une capture PNG cadrée aux épaules, au format paysage 3:2, par exemple 768 × 512. Nomme la texture `T_Portrait_Nora`. Pour garder une image nette, utilise le groupe de textures **UI** et la compression **UserInterface2D**. Tu peux aussi choisir un portrait provisoire et le remplacer après ton premier essai.
5. Dans `Content/Characters`, recherche `BP_Nora OR T_Portrait_Nora`. Sélectionne ces deux ressources ensemble, sans matériau supplémentaire, puis utilise **Outils → Blaster – Ajouter un skin**. Choisis le Blueprint assemblé, pas le fichier source de Creator.
6. Relance la partie. Vérifie le visage, les vêtements et les cheveux de près et de loin, puis teste le recul et les pas de côté dans le lobby.

Pour une coiffure Creator reconnue sur un assemblage Medium, l’outil crée ou réutilise la liaison de la coupe complète dans `Studio/Hair`. Il conserve les matériaux du personnage. Si la coupe est personnalisée ou ses emplacements de matériaux diffèrent, le vestiaire garde la coiffure et les niveaux de détail de l’assemblage. Pour activer les mèches individuelles manuellement, lie la coupe Creator complète au visage, affecte le Groom et son Binding dans la fiche, puis règle la correspondance **Hair** sur `0, 3, 5`. Vérifie le résultat dans les trois modes avant de publier.

## Personnaliser la fiche

Ouvre `DA_BlasterSkins`, déplie **Skins** et la dernière entrée. Modifie **Display Name** pour le nom visible, **Accent** pour sa couleur et **Portrait** pour l’image. Enregistre le catalogue avant de lancer une partie.

Conserve **Skin Id** une fois le personnage publié. Il sert à la sauvegarde et à la sélection en réseau. Un doublon est refusé, même si seule la casse change. Les bots privilégient les visages les moins représentés, peuvent changer de tenue et de coupe et gardent leur apparence à la réapparition. Les joueurs et le serveur doivent utiliser la même version du catalogue.

## Si l’ajout est refusé

- **Commande absente** — Vérifie que le plugin Python Editor Script est actif, redémarre le projet et ouvre le menu Outils de l’éditeur de niveau. Le script de démarrage est dans `Content/Python/init_unreal.py`.
- **Sélection incorrecte** — Sélectionne une texture 2D et un seul Blueprint assemblé. La troisième ressource facultative doit être une instance de matériau du haut. Le message d’erreur est aussi dans le journal sous `BlasterTools`.
- **Tenue ou coiffure incompatible** — Les assemblages optimisés Medium avec la tenue standard et les tenues du tableau ont été vérifiés. Les accessoires supplémentaires, vêtements en tissu simulé ou coiffures sans liaison peuvent demander une adaptation. L’outil lit les composants du Blueprint au moment de l’ajout. Si tu réassembles le personnage en changeant les composants, vérifie les références de sa fiche.
