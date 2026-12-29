# Boîte Prompt

Une boîte imprimée en 3D qui s'ouvre quand un Short joue un code lumineux. On pose le téléphone face en bas sur la casquette de Prompt, un capteur lit le clignotement de l'écran, et son visage bascule vers l'avant.

Elle sert aussi de tirelire : les pièces et les billets pliés en quatre entrent par la fente du dessus, et le bon code les rend.

![La boîte Prompt fermée, puis ouverte](images/prompt.png)

> **État du projet :** prototype. La lecture du code et le mécanisme ont été vérifiés en simulation seulement. Le programme tourne sur une vraie carte et le sens du servo y a été réglé. La lecture du code et l'ouverture de la boîte montée restent à confirmer en vrai.

> ⚠️ **Photosensibilité :** les vidéos de test clignotent en noir et blanc, jusqu'à 2,5 fois par seconde. Ne les regarde pas si tu y es sensible.

## Contenu

| Dossier | Contenu |
|---|---|
| [`programmes/BoitePrompt`](programmes/BoitePrompt) | Le programme de la boîte, avec le servo |
| [`programmes/CodeLumiere`](programmes/CodeLumiere) | Le test du capteur seul, sans servo ni bibliothèque |
| [`videos`](videos) | Les vidéos qui contiennent le code `0x4C` |
| [`impression`](impression) | Les pièces à imprimer : un 3MF avec tout, et un STL par pièce |
| [`modele`](modele) | Le modèle complet en STEP, et ses sources |

## Matériel

- 1 ESP32 D1 Mini (39 × 31,5 mm)
- 1 capteur de lumière VEML7700 (carte de 17 mm de large)
- 1 servo SG90, modèle 180°
- 1 condensateur de 470 µF, 10 V ou plus
- 2 vis M4 × 10 et 2 vis M4 × 20, à tête bombée de 8 mm au maximum
- 2 bandes de feutre adhésif de 90 × 15 mm, épaisseur 1 mm
- Du fil souple, de la colle cyanoacrylate et de la colle chaude
- Un câble USB et un chargeur 5 V, 2 A

Outils : imprimante 3D, fer à souder, foret de 3,3 mm et taraud M4.

## Branchement

| Élément | ESP32 D1 Mini |
|---|---|
| VEML7700 VIN | 3V3 |
| VEML7700 GND | GND |
| VEML7700 SDA | GPIO21 |
| VEML7700 SCL | GPIO22 |
| Servo, fil rouge | 5V |
| Servo, fil marron | GND |
| Servo, fil orange | GPIO16 |
| Condensateur 470 µF | entre 5V et GND, bande « − » sur GND |

## Commencer par le test sur table

1. Branche seulement le capteur.
2. Dans l'IDE Arduino, choisis la carte « WEMOS D1 MINI ESP32 » et téléverse `CodeLumiere.ino`.
3. Ouvre le moniteur série à 115200 bauds.
4. Lance `Test_tous_telephones.mp4` en plein écran, luminosité à fond, et pose le téléphone face en bas à environ 5 mm au-dessus du capteur.
5. `CODE RECU : 0x4C` doit s'afficher et la LED s'allumer.

Si rien ne vient :

| Message | Cause probable |
|---|---|
| `VEML7700 introuvable` | Le câblage |
| `pas de clignotement` | Le capteur est mal placé ou l'écran trop sombre |
| `Message rejete` | La lumière de la pièce gêne, ou le téléphone bouge |

`Test_code_lumineux.mp4` est la première version, avec un petit carré. Dans la boîte, utilise `Test_tous_telephones.mp4`.

## Impression

Environ 300 g de PLA pour le tout. Chaque pièce est d'une seule couleur.

| Pièce | Couleur | Remarque |
|---|---|---|
| `coque` (la tête) | jaune | 4 parois au moins, pour tarauder |
| `visage` | violet très foncé ou noir | 5 parois et 40 % de remplissage |
| `casquette` | violet | à l'envers, sans support |
| `visiere` | violet foncé | |
| `badge` | jaune | |
| `sourire` | vert menthe | |
| `languette` | au choix | plutôt en PETG, car elle plie |
| `pouce`, `cerveau`, `coffre` + `tresor` | au choix | les objets interchangeables |

Mesure tes deux cartes avant d'imprimer la casquette : ses logements sont prévus pour 17 mm et 31,5 mm.

## Montage

1. Colle le sourire derrière le visage, puis le pied de la languette. Sa lame doit rester libre.
2. Taraude en M4 les 2 trous du visage et les 2 trous du haut de la tête.
3. Pose le pouce dans son cadre, sans colle.
4. Monte le visage avec les 2 vis M4 × 20, puis desserre d'un quart de tour pour qu'il tombe librement.
5. Colle la visière et le badge sur la casquette.
6. Colle le capteur sous le trou de lumière, puce vers le trou, sans mettre de colle sur la puce.
7. Visse le servo, câble la carte et glisse-la dans ses rails, prise USB vers l'arrière.
8. Installe la bibliothèque `ESP32Servo`, téléverse `BoitePrompt.ino`, puis visse le bras du servo en position fermée.
9. Visse la casquette avec les 2 vis M4 × 10 et colle les feutres, sans couvrir le trou de lumière.

Dans le moniteur série, `o` ouvre le loquet et `f` le ferme. Si le servo part du mauvais côté, remplace `ANGLE_OUVERT = 25` par `155`.

Pour refermer, pousse le haut du visage jusqu'au clic. **N'appuie pas sur le visage ouvert** : en simulation, la charnière casse vers 1,7 kg.

## Le code lumineux

| Étape | Durée |
|---|---|
| Départ : blanc | 600 ms |
| Départ : noir | 600 ms |
| 12 bits en Manchester : 8 bits de code, 4 bits de contrôle (CRC-4) | 400 ms par bit |

Un message dure 6 s. Un bit à 1 est blanc puis noir, un bit à 0 est noir puis blanc.

Le code attendu est la constante `CODE_ATTENDU` du programme. Il est public, comme la vidéo : c'est une tirelire amusante, pas un coffre-fort.

## Licence

[MIT](LICENSE) : tu peux fabriquer, modifier et partager cette boîte, en gardant la mention de licence.
