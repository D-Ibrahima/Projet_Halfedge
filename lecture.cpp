// lecture.cpp : definition de lireMaillage (Assimp)
#include "lecture.hpp"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <utility>

// Un polygone est degenere si un meme sommet y apparait deux fois
static bool estDegenere(std::vector<int> poly)
{
    std::sort(poly.begin(), poly.end());
    return std::adjacent_find(poly.begin(), poly.end()) != poly.end();
}

bool lireMaillage(const std::string& path, MaillageBrut& brut)
{
    brut = MaillageBrut();   // on repart de zero

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(
        path,
        aiProcess_PreTransformVertices |   // applique les transformations des noeuds
        aiProcess_Triangulate |            // tout en triangles
        aiProcess_JoinIdenticalVertices);

    if (!scene || scene->mNumMeshes == 0) {
        std::cerr << "Assimp : " << importer.GetErrorString() << "\n";
        return false;
    }

    // Soudure : deux sommets a la meme position (arrondie au 1e-5) n'en font qu'un
    std::map<std::array<long long, 3>, int> indexSoude;

    for (unsigned m = 0; m < scene->mNumMeshes; ++m) {
        const aiMesh* mesh = scene->mMeshes[m];

        // indice Assimp -> indice dans brut.points
        std::vector<int> nouvelIndice(mesh->mNumVertices);
        for (unsigned i = 0; i < mesh->mNumVertices; ++i) {
            const aiVector3D& p = mesh->mVertices[i];
            const std::array<long long, 3> cle = {std::llround(p.x * 1e5),
                                                  std::llround(p.y * 1e5),
                                                  std::llround(p.z * 1e5)};
            const auto ajout = indexSoude.emplace(cle, int(brut.points.size()));
            if (ajout.second) {
                Point3D q;
                q.x = p.x;
                q.y = p.y;
                q.z = p.z;
                brut.points.push_back(q);
            }
            nouvelIndice[i] = ajout.first->second;
        }

        for (unsigned f = 0; f < mesh->mNumFaces; ++f) {
            const aiFace& face = mesh->mFaces[f];
            std::vector<int> poly;
            for (unsigned k = 0; k < face.mNumIndices; ++k) poly.push_back(nouvelIndice[face.mIndices[k]]);

            if (poly.size() < 3 || estDegenere(poly)) ++brut.facesIgnorees;   // point, segment ou face ecrasee
            else                                      brut.polygones.push_back(std::move(poly));
        }
    }
    return !brut.points.empty() && !brut.polygones.empty();
}
