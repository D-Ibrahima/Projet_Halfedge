// halfedge.hpp : structure Half-Edge du TD1 (pointeurs bruts) + conteneur HalfEdgeMesh
//
// Conventions du cours (Y. Fougerolle) :
//  - Vertex / Face / HalfEdge sont de simples structs, celles du TD1 ;
//  - une demi-arete ne stocke que 4 pointeurs : target, twin, next, face ;
//  - HalfEdgeMesh est l'unique proprietaire des donnees (RAII via std::deque) ;
//    les pointeurs des structs sont des observateurs non proprietaires ;
//  - parametres : const& pour lire un gros objet, & pour une sortie, pointeur quand
//    nullptr est une valeur permise (cf. "How to pass (and return) parameters in C++").
#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <vector>

struct Vertex;
struct Face;
struct HalfEdge;

struct Vertex {
    double x = 0.0, y = 0.0, z = 0.0;
    HalfEdge* he = nullptr;     // une demi-arete SORTANTE de ce sommet
};

struct Face {
    HalfEdge* he = nullptr;     // une demi-arete appartenant a cette face
};

struct HalfEdge {
    Vertex*   target = nullptr; // sommet d'arrivee
    HalfEdge* twin   = nullptr; // demi-arete opposee (nullptr sur un bord)
    HalfEdge* next   = nullptr; // suivante dans la face, sens anti-horaire (CCW)
    Face*     face   = nullptr; // face a gauche de la demi-arete
};

// Position 3D brute (avant construction), cf. Point2D du cours
struct Point3D {
    double x = 0.0, y = 0.0, z = 0.0;
};

// Plusieurs valeurs de retour : on les regroupe dans une structure
struct Stats {
    long        V = 0, E = 0, F = 0;
    long        euler = 0;      // V - E + F
    std::size_t sansTwin = 0;   // demi-aretes de bord (twin == nullptr)
};

class HalfEdgeMesh {
public:
    HalfEdgeMesh() = default;

    // Regle de trois : les pointeurs internes visent les conteneurs de CET objet,
    // une copie par defaut serait superficielle. Pas de destructeur a ecrire (RAII).
    HalfEdgeMesh(const HalfEdgeMesh&) = delete;
    HalfEdgeMesh& operator=(const HalfEdgeMesh&) = delete;

    // Reconstruit la structure (indices depuis 0, sens anti-horaire).
    // Renvoie false, sans modifier le maillage courant, si une face a moins de
    // 3 sommets, un indice est hors limites ou deux sommets consecutifs sont egaux.
    bool construire(const std::vector<Point3D>& points,
                    const std::vector<std::vector<int>>& polygones);

    // --- navigation (nullptr accepte : renvoie nullptr / false) ---
    static const HalfEdge* precedente(const HalfEdge* h);
    static const Vertex*   origine(const HalfEdge* h);
    static bool            estBord(const HalfEdge* h);
    static bool            estTriangle(const HalfEdge* h);

    std::vector<const HalfEdge*> sortantes(const Vertex* v) const;
    std::vector<const Vertex*>   sommetsDeFace(const Face* f) const;

    // Liste des erreurs de coherence (vide = structure correcte).
    std::vector<std::string> checkIntegrity() const;

    // Export OBJ (indices a partir de 1). false si l'ecriture echoue.
    bool exporterOBJ(const std::string& chemin) const;

    // --- operations topologiques ---
    bool existeArete(const Vertex* a, const Vertex* b) const;

    // Bascule l'arete a-b en c-d. Retourne false, sans rien modifier, si impossible
    // (bord, face non triangulaire, arete c-d deja presente). L'arete doit appartenir a ce maillage.
    bool flipArete(const HalfEdge* arete);

    // Insere un sommet sur l'arete (alpha = 0.5 : milieu) et coupe les triangles voisins.
    // Retourne le nouveau sommet ou nullptr si impossible.
    const Vertex* splitArete(const HalfEdge* arete, double alpha = 0.5);

    // --- accesseurs const ---
    const std::deque<Vertex>&   sommets()    const { return vertices_; }
    const std::deque<Face>&     faces()      const { return faces_; }
    const std::deque<HalfEdge>& demiAretes() const { return halfedges_; }
    std::size_t aretesDupliquees() const { return aretesDupliquees_; }

    Stats stats() const;

private:
    Vertex*   nouveauSommet(double x, double y, double z);
    Face*     nouvelleFace();
    HalfEdge* nouvelleDemiArete(Vertex* cible, Face* f);
    HalfEdge* decouperTriangle(HalfEdge* h, Vertex* m);   // utilitaire de splitArete
    static void lier(HalfEdge* x, HalfEdge* y) { x->twin = y; y->twin = x; }

    // std::deque : push_back ne deplace pas les elements existants, donc les
    // pointeurs restent valides apres un ajout (contrairement a std::vector).
    std::deque<Vertex>   vertices_;
    std::deque<Face>     faces_;
    std::deque<HalfEdge> halfedges_;
    std::size_t aretesDupliquees_ = 0;
};
