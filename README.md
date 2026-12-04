Projet Half-Edge

Éditeur de maillage 3D interactif en C++17, basé sur la structure de données Half-Edge (demi-arêtes).

Projet réalisé dans le cadre du module C++ & Software Engineering — Université Bourgogne Europe, 2025–2026.

À propos

Un maillage triangulaire est un graphe plongé dans ℝ³ : les sommets portent des positions 3D et les arêtes décrivent la connectivité de la surface. La structure Half-Edge permet de parcourir efficacement les voisinages et, à terme, d'appliquer des modifications topologiques en temps réel : insertion de sommet, découpe d'arête, bascule d'arête, suppression de face.

Chaque arête est découpée en deux demi-arêtes orientées (une par face adjacente). Chaque demi-arête ne stocke que quatre pointeurs :

Champ	Description
target	Sommet d'arrivée
face	Face située à sa gauche
next	Demi-arête suivante dans la même face (sens anti-horaire)
twin	Demi-arête opposée (nullptr sur un bord du maillage)

L'origine d'une demi-arête n'est pas stockée : elle se retrouve via la cible de la demi-arête précédente dans la face (pour un triangle : h->next->next->target).

Fonctionnalités
Lecture de fichiers 3D via Assimp (.obj, .off, etc.) avec triangulation, soudure des sommets dupliqués (tolérance 10⁻⁵) et rejet des faces dégénérées
Construction du Half-Edge à partir des listes de sommets et de faces
Détection des arêtes dupliquées (maillage non orientable ou non-manifold)
Parcours des faces et du voisinage d'un sommet (sommets intérieurs et de bord)
Statistiques et vérification d'Euler (V, E, F, V − E + F, demi-arêtes de bord)
Vérification de cohérence (checkIntegrity) et export OBJ
Bascule (flip) et découpe (split) d'arête
Visualiseur OpenGL/GLFW : caméra orbitale, rendu filaire et ombré, sélection d'un sommet, d'une arête ou d'une face
Prérequis
Compilateur C++17 (GCC, Clang ou MSVC)
CMake
Eigen
OpenGL
GLFW
Assimp
Installation
bash
git clone https://github.com/D-Ibrahima/Projet_Halfedge.git
cd Projet_Halfedge
cmake -S . -B build
cmake --build build

Le noyau Half-Edge (halfedge.hpp / halfedge.cpp) n'a aucune dépendance externe.

bash
cmake -S . -B build && cmake --build build && ./build/tests
./run.sh data/cube.obj      # visualiseur (ou : ./build/visualiseur data/cube.obj)

Opérations disponibles : flipArete, splitArete, checkIntegrity, exporterOBJ (touches b, d, i, e dans le visualiseur).

Avec CMake : ctest depuis le dossier build.
Utilisation

Lancez ./build/visualiseur fichier.obj (ou glissez un fichier dans la fenêtre). Le programme charge le maillage, affiche ses statistiques en console et l'affiche en 3D.

Exemple de sortie pour le cube :

V = 8, E = 18, F = 12
V - E + F = 2
Demi-arêtes sans jumelle : 0
Structure du projet
── halfedge.hpp / .cpp     # Vertex, Face, HalfEdge (structs du TD1) et conteneur HalfEdgeMesh
── lecture.hpp / .cpp      # Lecture de fichiers 3D (Assimp) vers MaillageBrut (Point3D + polygones)
── selection.hpp           # Sélection sommet/arête/face par rayon (Möller-Trumbore, sans OpenGL)
── visualiseur.cpp        # Visualiseur OpenGL/GLFW + main (Eigen uniquement pour le rendu)
── tests.cpp              # Tests : cube du TD1, bord, entrées invalides, flip, split, intégrité, export, sélection
── CMakeLists.txt         # Configuration CMake (C++17)
── run.sh                 # Lance le visualiseur sans les variables du VS Code snap
── data/cube.obj          # Maillage d'exemple
── docs/                  # rapport.pdf, roadmap.pdf, roadmap_mentale.jpeg, gantt.jpeg,
                          # diagramme_uml_mesh.md, lien_uml_lucidchart.txt, prototype_cube3d.html
Architecture
Un seul propriétaire : HalfEdgeMesh possède tous les sommets, faces et demi-arêtes dans trois std::deque. Les autres structures ne portent que des pointeurs bruts non propriétaires.
Stockage en std::deque : un push_back ne déplace pas les éléments existants, les pointeurs restent donc valides après un split (contrepartie : éléments non contigus, pas de soustraction de pointeurs).
Types du TD1 : Vertex {x, y, z, he}, Face {he}, HalfEdge {target, twin, next, face} ; he d'un sommet = demi-arête sortante ; twin == nullptr sur un bord.
Passage des paramètres : const& en lecture, & en sortie, pointeur quand nullptr est permis ; construire() valide les entrées et renvoie false sans modifier le maillage.
Copie interdite : constructeur et affectation par copie supprimés (= delete).
Lecture séparée de la topologie : lireMaillage remplit une structure intermédiaire (points + polygones), puis construire() câble le Half-Edge.

À terme, le rendu et la sélection n'accéderont au maillage qu'en lecture (const), et toute modification passera par une commande (patron Command) enregistrée dans un historique pour fournir l'annulation et le rétablissement.

Feuille de route
 M0 — Dépôt, UML, roadmap, CMake
 M1 — Parsing et construction du graphe Half-Edge (en grande partie)
 M1 — Export de fichier, checkIntegrity(), tests unitaires
 M2a — Fenêtre OpenGL/GLFW, rendu filaire et ombré, caméra orbitale
 M2b — Sélection de sommets, arêtes et faces
 M3 — Création de face, découpe et bascule d'arête, suppression
 M4 — Undo/Redo, séparation données / rendu / interaction
 Rendu final — Rapport LaTeX, manuel, dépôt propre
Limitations connues
Pas d'annulation (undo/redo) pour l'instant. Les identifiants de fonctions sont en français (construire, sortantes, sommetsDeFace...).
Auteurs
DIAKITE Ibrahima Sory
Tania
Licence

À définir.
