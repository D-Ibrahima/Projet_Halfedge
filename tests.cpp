// tests.cpp : tests du noyau Half-Edge (cube du TD1, bords, entrees invalides, flip, split, export, selection)
#include <cstdio>
#include <iostream>
#include <random>

#include "halfedge.hpp"
#include "lecture.hpp"
#include "selection.hpp"

static int echecs = 0;
#define VERIFIE(c) do { if (!(c)) { ++echecs; std::cerr << "ECHEC ligne " << __LINE__ << " : " #c "\n"; } } while (0)

using Points = std::vector<Point3D>;
using Faces  = std::vector<std::vector<int>>;

// Premiere demi-arete de bord (bord = true) ou interieure (bord = false)
static const HalfEdge* trouver(const HalfEdgeMesh& m, bool bord) {
    for (const HalfEdge& h : m.demiAretes())
        if (HalfEdgeMesh::estBord(&h) == bord) return &h;
    return nullptr;
}

// ---------------------------------------------------------------
// Cube triangule du TD1 : V = 8, F = 12, E = 18, HE = 36
// ---------------------------------------------------------------
static void testCubeTD1() {
    const Points cube = {{-.5, -.5, -.5}, {.5, -.5, -.5}, {.5, .5, -.5}, {-.5, .5, -.5},
                         {-.5, -.5,  .5}, {.5, -.5,  .5}, {.5, .5,  .5}, {-.5, .5,  .5}};
    const Faces triangles = {{0, 3, 2}, {0, 2, 1},  {4, 5, 6}, {4, 6, 7},     // dessous, dessus
                             {0, 1, 5}, {0, 5, 4},  {3, 7, 6}, {3, 6, 2},     // avant, arriere
                             {0, 4, 7}, {0, 7, 3},  {1, 2, 6}, {1, 6, 5}};    // gauche, droite
    HalfEdgeMesh m;
    VERIFIE(m.construire(cube, triangles));

    const Stats s = m.stats();
    VERIFIE(s.V == 8 && s.E == 18 && s.F == 12);
    VERIFIE(m.demiAretes().size() == 36);              // HE = 2 x E
    VERIFIE(s.euler == 2 && s.sansTwin == 0);
    VERIFIE(m.checkIntegrity().empty());

    std::size_t sortantesTotal = 0;
    for (const Vertex& v : m.sommets()) {
        for (const HalfEdge* h : m.sortantes(&v)) VERIFIE(HalfEdgeMesh::origine(h) == &v);
        sortantesTotal += m.sortantes(&v).size();
    }
    VERIFIE(sortantesTotal == 36);                     // chaque demi-arete sort d'un seul sommet
    for (const Face& f : m.faces()) VERIFIE(m.sommetsDeFace(&f).size() == 3);
}

// ---------------------------------------------------------------
// Entrees invalides et pointeurs nuls
// ---------------------------------------------------------------
static void testEntreesInvalides() {
    const Points pts(4);
    HalfEdgeMesh m;
    VERIFIE(m.construire(pts, {{0, 1, 2}}));

    VERIFIE(!m.construire(pts, {{0, 1, 9}}));          // indice hors limites
    VERIFIE(!m.construire(pts, {{0, -1, 2}}));         // indice negatif
    VERIFIE(!m.construire(pts, {{0, 1}}));             // moins de 3 sommets
    VERIFIE(!m.construire(pts, {{0, 1, 1}}));          // arete de longueur nulle
    VERIFIE(m.faces().size() == 1);                    // l'echec n'a rien modifie

    VERIFIE(HalfEdgeMesh::precedente(nullptr) == nullptr);
    VERIFIE(HalfEdgeMesh::origine(nullptr) == nullptr);
    VERIFIE(!HalfEdgeMesh::estBord(nullptr));
    VERIFIE(m.sortantes(nullptr).empty());
    VERIFIE(m.sommetsDeFace(nullptr).empty());
    VERIFIE(m.sortantes(&m.sommets()[3]).empty());     // sommet isole
}

int main() {
    const Points carre = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    const Faces  deux  = {{0, 1, 2}, {0, 2, 3}};

    testCubeTD1();
    testEntreesInvalides();

    {   // maillage ouvert : le carre a 4 demi-aretes de bord
        HalfEdgeMesh m; m.construire(carre, deux);
        VERIFIE(m.stats().V == 4 && m.stats().E == 5 && m.stats().F == 2);
        VERIFIE(m.stats().euler == 1 && m.stats().sansTwin == 4);
        VERIFIE(m.sortantes(&m.sommets()[0]).size() == 2);   // eventail ouvert
        VERIFIE(m.sortantes(&m.sommets()[1]).size() == 1);
    }
    {   // flip sur l'arete interieure d'un carre
        HalfEdgeMesh m; m.construire(carre, deux);
        VERIFIE(m.checkIntegrity().empty());
        VERIFIE(!m.flipArete(trouver(m, true)));          // bord refuse
        VERIFIE(m.flipArete(trouver(m, false)));
        VERIFIE(m.checkIntegrity().empty());
        VERIFIE(m.existeArete(&m.sommets()[1], &m.sommets()[3]));
        VERIFIE(!m.existeArete(&m.sommets()[0], &m.sommets()[2]));
    }
    for (bool bord : {false, true}) {   // split interieur puis bord
        HalfEdgeMesh m; m.construire(carre, deux);
        const long euler = m.stats().euler;
        VERIFIE(m.splitArete(trouver(m, bord)) != nullptr);
        VERIFIE(m.checkIntegrity().empty());
        VERIFIE(m.stats().V == 5);
        VERIFIE(m.stats().F == (bord ? 3 : 4));
        VERIFIE(m.stats().euler == euler);
    }
    {   // tetraedre : tout flip creerait une arete en double
        HalfEdgeMesh m;
        m.construire({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
                     {{0, 2, 1}, {0, 1, 3}, {1, 2, 3}, {2, 0, 3}});
        for (const HalfEdge& h : m.demiAretes()) VERIFIE(!m.flipArete(&h));
        VERIFIE(m.checkIntegrity().empty());

        // sequence aleatoire de flips et de splits : la structure doit rester coherente
        std::mt19937 g(42);
        for (int i = 0; i < 400; ++i) {
            const HalfEdge* h = &m.demiAretes()[g() % m.demiAretes().size()];
            // alpha aleatoire : evite deux sommets au meme endroit (soudes a la relecture)
            if (i % 4 == 0) m.splitArete(h, 0.2 + 0.6 * (g() % 100000) / 100000.0);
            else            m.flipArete(h);
            const auto err = m.checkIntegrity();
            VERIFIE(err.empty());
            if (!err.empty()) break;
        }
        VERIFIE(m.stats().euler == 2 && m.stats().sansTwin == 0);

        // export puis relecture
        VERIFIE(m.exporterOBJ("test_export.obj"));
        MaillageBrut brut;
        VERIFIE(lireMaillage("test_export.obj", brut));
        HalfEdgeMesh r; r.construire(brut.points, brut.polygones);
        VERIFIE(r.checkIntegrity().empty());
        VERIFIE(r.stats().F == m.stats().F && r.stats().V == m.stats().V);
        std::remove("test_export.obj");
    }
    {   // l'integrite detecte un maillage incorrect (faces mal orientees)
        HalfEdgeMesh m; m.construire(carre, {{0, 1, 2}, {2, 0, 3}, {0, 2, 3}});
        VERIFIE(!m.checkIntegrity().empty());
        VERIFIE(m.aretesDupliquees() > 0);
    }
    {   // selection par rayon
        HalfEdgeMesh m; m.construire(carre, deux);
        const Eigen::Vector3d dir(0, 0, -1);
        VERIFIE(selectionner(m, {0.7, 0.2, 1}, dir, Mode::Face).face == &m.faces()[0]);
        VERIFIE(selectionner(m, {0.95, 0.05, 1}, dir, Mode::Sommet).sommet == &m.sommets()[1]);
        const HalfEdge* h = selectionner(m, {0.5, 0.02, 1}, dir, Mode::Arete).arete;
        VERIFIE(h && h->target == &m.sommets()[1]);
        VERIFIE(!selectionner(m, {5, 5, 1}, dir, Mode::Face).face);
    }

    std::cout << (echecs ? "Tests en echec" : "Tous les tests passent") << "\n";
    return echecs ? 1 : 0;
}
