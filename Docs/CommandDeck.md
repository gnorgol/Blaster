# Passerelle Orion

La carte de démarrage `/Game/Maps/CommandDeck` sert aussi de lobby multijoueur. La création ouvre la session sur place. Les invités y voient la sélection de l’hôte. Même quand la session est pleine, le départ reste manuel.

## Menu et retour au lobby

En partie, **Retour au lobby** ramène l'hôte et tous les invités sur la même passerelle. L'hôte peut lancer une autre partie sans recréer la session. Si un invité choisit **Quitter la partie**, seul cet invité se déconnecte.

Sur la passerelle, **Quitter le jeu** ferme Blaster. Pour quitter ou fermer la session en gardant le jeu ouvert, utilisez le radar.

## Commandes de proximité

En arrivant, regardez vers la baie vitrée. Avancez jusqu’à ce que les touches remplacent « APPROCHEZ » sur l’écran. Vous pouvez alors agir directement, sans cliquer sur l’écran. Les invites suivent le dernier périphérique utilisé. Sur manette, G/D indique la gauche et la droite de la croix directionnelle. X désigne le bouton de façade gauche.

| Poste | Clavier | Manette Xbox |
| --- | --- | --- |
| Créer, à gauche | Gauche / droite ou R pour régler les places, E pour créer | Croix gauche / droite pour régler les places, X pour créer |
| Radar, à droite | E pour rechercher puis rejoindre, gauche / droite pour parcourir, F pour actualiser | X pour rechercher puis rejoindre, croix gauche / droite pour parcourir, haut pour actualiser |
| Atlas, au centre | E ou gauche / droite pour la carte, R pour le mode, F pour les bots | Croix gauche / droite pour la carte, bas pour le mode, haut pour les bots |
| Décollage, à droite de la baie | E pour lancer | X pour lancer |

La capacité se règle de 2 à 12 joueurs avant la création. L’hôte peut ensuite modifier la carte, le mode et les bots. Lui seul déclenche le départ. Une fois connecté, le radar permet de quitter la session ou de la fermer pour le groupe si vous êtes l’hôte. Appuyez deux fois sur E ou X en moins de quatre secondes.

Sur la table Atlas, la maquette de la carte sélectionnée reste à plat et fait un tour en 30 secondes. Approchez-vous du bord de la table pour activer les commandes. L’écran est suspendu de l’autre côté du plateau. Il s’efface localement quand il passe entre votre personnage et la caméra.

## Vestiaire

Face à la baie vitrée, regardez à gauche de la table Atlas. Suivez les chevrons jusqu’au podium du [vestiaire](Skins.md). Appuyez sur E ou X dans la cabine pour essayer un personnage. Le panneau affiche les commandes de votre clavier ou de votre manette.

## À l’arrière du vaisseau

En tournant le dos à la baie, passez sous le portique derrière les points de départ. Dans la coursive, tournez à gauche pour les deux cabines puis le bureau du commandant. À droite, vous trouverez le stand de tir puis la salle des machines. Les cinq portes coulissantes s’ouvrent à l’approche et restent ouvertes tant qu’un joueur se trouve dans le passage. Le bureau et la salle des machines sont des pièces de décor.

### Stand de tir

Face aux cibles, choisissez un poste de gauche à droite et franchissez sa ligne lumineuse pour recevoir les armes. Reculez derrière la ligne pour les rendre et vous déplacer vers un autre poste. Les distances sont mesurées depuis le comptoir.

| Poste | Distance | Équipement |
| --- | --- | --- |
| 01 · Contact | 8 m | Fusil à pompe et pistolet |
| 02 · Rafale | 14 m | Pistolet-mitrailleur et pistolet |
| 03 · Précision | 40 m | Fusil d’assaut et fusil de précision |
| 04 · Explosifs | 9, 17 et 22 m | Lance-roquettes, lance-grenades et grenades à main |

Le panneau du poste affiche votre arme en main, les munitions du chargeur et de la réserve, et votre score personnel. Le fusil à pompe compte chaque plomb. Au poste 04, une détonation dans un rayon de 2,5 m autour de la cible de 22 m donne un point. Avec les grenades à main et le lance-grenades, vous pouvez également viser les deux cercles au sol à 9 et 17 m. Le score dépend du point de détonation après les rebonds. Les armes et les grenades sont rendues en quittant le poste. Le score repart à zéro à chaque entrée.

| Action | Clavier et souris par défaut | Manette Xbox |
| --- | --- | --- |
| Viser et tirer | Clic droit et clic gauche | LT et RT |
| Changer d’arme | Molette | Croix gauche / droite |
| Recharger | R | X |
| Lancer une grenade au poste 04 | G | B |
| Remettre le score à zéro | F | Croix haut |

Le stand utilise les commandes et le réticule dynamique de chaque arme comme en partie. Le réticule disparaît quand vous rendez les armes. Si vous avez personnalisé les touches, utilisez vos raccourcis habituels.

## Édition

La carte utilise `BP_LobbyGameMode` et le personnage du lobby. Les dossiers `Orion` de l’Outliner regroupent les éléments du décor. Conservez les tags des écrans, des maquettes et des portes quand vous les déplacez. Pour déplacer le stand, ajustez également les limites de `Deck::LaneAt` dans `CommandDeck.cpp`.

Les maquettes simplifient les volumes des objets de Hangar, Highrise et Solstice. Elles se trouvent dans `/Game/Maps/CommandDeck/SM_Atlas*`. Les packs nécessaires sont `CSDefender`, `ModularSciFiStation` et `StarSphere`. Le ciel local `MI_OrionSky` désactive le second astre du matériau StarSphere.

Les sons `SW_OrionDoorOpen` et `SW_OrionDoorClose` se trouvent dans `/Game/Maps/CommandDeck`. Chaque porte possède une source sonore au centre du passage. Les deux battants partagent ce son. Le mouvement dure environ 0,36 seconde. Si vous modifiez sa vitesse dans `UpdateRooms`, vérifiez que le bruit de butée reste synchronisé avec la fin de la course.

## Test local

Pour vérifier deux allers-retours sur Windows, lancez deux instances DebugGame avec le même dossier de sauvegarde et les options `-NoSteam -ini:Engine:[OnlineSubsystem]:DefaultPlatformService=Null -culture=fr -BlasterTestProfile -DeckRoundTrip -ExecCmds="Automation RunTests Blaster.Deck.RoundTrip"`. Démarrez la première sur CommandDeck. Une fois la session ouverte, démarrez la seconde avec `127.0.0.1` comme destination et `-DeckClient`. Le test utilise des profils isolés, Victor et Ada. Il vérifie les skins, le groupe, la capacité, les libellés et la rotation de la caméra. Ajoutez `-DeckTestQuit` aux deux instances pour tester aussi la fermeture par le menu.

Dans une partie autonome sur CommandDeck, la commande `Automation RunTests Blaster.Deck.Stations` vérifie les portes, les sept armes, les grenades, les entrées clavier et manette, la sélection de carte, le mode, les bots et la capacité. Pour le parcours réseau, lancer deux processus de jeu distincts avec `-NoSteam -DeckLAN -DeckLaunch` et cette même commande. Ajouter `-DeckClient` au second processus, démarré environ dix secondes après le premier. Pour vérifier aussi le score individuel du tireur invité, ajoutez `-DeckRangeLAN` aux deux processus. Le test suppose un seul hôte de test disponible en réseau local. Le départ vers Solstice en équipes est programmé uniquement dans ce test.
