// lecture.hpp : lecture de fichiers 3D (.obj, .off, .ply, ...) avec Assimp.
//               Le resultat est une liste de points + une liste de polygones
//               (indices depuis 0), que HalfEdgeMesh::construire() transforme
//               ensuite en structure Half-Edge.
//
// Le lecteur ne connait pas la topologie : il ne fait que remplir MaillageBrut.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "halfedge.hpp"   // Point3D

struct MaillageBrut {
    std::vector<Point3D>          points;
    std::vector<std::vector<int>> polygones;
    std::size_t                   facesIgnorees = 0;   // points, segments, faces degenerees
};

// path : lecture seule d'une chaine -> const&.   brut : sortie -> reference (remise a zero au debut).
// Renvoie false si le fichier est illisible ou ne contient ni point ni face.
bool lireMaillage(const std::string& path, MaillageBrut& brut);
