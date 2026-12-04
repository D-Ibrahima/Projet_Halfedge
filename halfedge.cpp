// halfedge.cpp : definitions de HalfEdgeMesh
#include "halfedge.hpp"

#include <fstream>
#include <limits>
#include <map>
#include <unordered_map>
#include <unordered_set>

// ===============================================================
// Construction
// ===============================================================

// Chaque face a au moins 3 sommets, des indices valides et aucune arete de longueur nulle
static bool polygonesValides(const std::vector<std::vector<int>>& polygones, std::size_t nbPoints)
{
    for (const std::vector<int>& poly : polygones) {
        if (poly.size() < 3) return false;
        for (std::size_t k = 0; k < poly.size(); ++k) {
            const int a = poly[k];
            const int b = poly[(k + 1) % poly.size()];
            if (a < 0 || std::size_t(a) >= nbPoints || a == b) return false;
        }
    }
    return true;
}

bool HalfEdgeMesh::construire(const std::vector<Point3D>& points,
                              const std::vector<std::vector<int>>& polygones)
{
    // En cas d'echec, le maillage courant reste intact
    if (!polygonesValides(polygones, points.size())) return false;

    std::size_t totalHE = 0;
    for (const std::vector<int>& poly : polygones) totalHE += poly.size();

    vertices_.clear();
    for (const Point3D& p : points) nouveauSommet(p.x, p.y, p.z);
    faces_.assign(polygones.size(), Face());
    halfedges_.assign(totalHE, HalfEdge());
    aretesDupliquees_ = 0;

    std::map<std::pair<int, int>, HalfEdge*> aretes;   // (origine, cible) -> demi-arete
    std::size_t debut = 0;                             // indice de la 1re demi-arete de la face

    for (std::size_t f = 0; f < polygones.size(); ++f) {
        const std::vector<int>& poly = polygones[f];
        const std::size_t n = poly.size();
        faces_[f].he = &halfedges_[debut];

        for (std::size_t k = 0; k < n; ++k) {
            HalfEdge* h = &halfedges_[debut + k];
            const int from = poly[k];
            const int to   = poly[(k + 1) % n];

            h->target = &vertices_[to];
            h->face   = &faces_[f];
            h->next   = &halfedges_[debut + (k + 1) % n];
            vertices_[from].he = h;                      // h sort de "from"

            if (!aretes.emplace(std::make_pair(from, to), h).second) {
                ++aretesDupliquees_;                     // meme arete orientee deja vue
                continue;
            }
            auto oppose = aretes.find(std::make_pair(to, from));
            if (oppose != aretes.end()) lier(h, oppose->second);
        }
        debut += n;
    }
    return true;
}

// ===============================================================
// Navigation
// ===============================================================

const HalfEdge* HalfEdgeMesh::precedente(const HalfEdge* h)
{
    if (h == nullptr) return nullptr;
    const HalfEdge* p = h;
    while (p->next != h) p = p->next;      // un tour complet de la face
    return p;
}

const Vertex* HalfEdgeMesh::origine(const HalfEdge* h)
{
    const HalfEdge* p = precedente(h);
    return p ? p->target : nullptr;
}

bool HalfEdgeMesh::estBord(const HalfEdge* h)     { return h && h->twin == nullptr; }
bool HalfEdgeMesh::estTriangle(const HalfEdge* h) { return h && h->next->next->next == h; }

std::vector<const HalfEdge*> HalfEdgeMesh::sortantes(const Vertex* v) const
{
    std::vector<const HalfEdge*> res;
    if (v == nullptr || v->he == nullptr) return res;

    // 1) Sommet de bord : l'eventail est ouvert, on recule jusqu'a sa premiere demi-arete
    const HalfEdge* premiere = v->he;
    while (true) {
        const HalfEdge* p = precedente(premiere);
        if (p->twin == nullptr) break;
        premiere = p->twin;
        if (premiere == v->he) break;      // tour complet : sommet interieur
    }

    // 2) On tourne autour du sommet : la suivante est h->twin->next
    const HalfEdge* h = premiere;
    do {
        res.push_back(h);
        if (h->twin == nullptr) break;
        h = h->twin->next;
    } while (h != premiere);
    return res;
}

std::vector<const Vertex*> HalfEdgeMesh::sommetsDeFace(const Face* f) const
{
    std::vector<const Vertex*> res;
    if (f == nullptr || f->he == nullptr) return res;
    const HalfEdge* h = f->he;
    do {
        res.push_back(h->target);
        h = h->next;
    } while (h != f->he);
    return res;
}

// ===============================================================
// Verification et export
// ===============================================================

std::vector<std::string> HalfEdgeMesh::checkIntegrity() const
{
    std::vector<std::string> err;
    auto signale = [&](const std::string& quoi, std::size_t i) {
        err.push_back(quoi + " (indice " + std::to_string(i) + ")");
    };

    // Ensembles des adresses valides : un pointeur hors de ces ensembles est corrompu
    std::unordered_set<const Vertex*>   sv;
    std::unordered_set<const Face*>     sf;
    std::unordered_set<const HalfEdge*> sh;
    for (const Vertex& v   : vertices_)  sv.insert(&v);
    for (const Face& f     : faces_)     sf.insert(&f);
    for (const HalfEdge& h : halfedges_) sh.insert(&h);

    // 1. Tous les pointeurs designent des elements de CE maillage
    std::unordered_set<const HalfEdge*> suivantes;
    for (std::size_t i = 0; i < halfedges_.size(); ++i) {
        const HalfEdge& h = halfedges_[i];
        if (!sv.count(h.target)) signale("target invalide", i);
        if (!sf.count(h.face))   signale("face invalide", i);
        if (!sh.count(h.next))   signale("next invalide", i);
        else if (!suivantes.insert(h.next).second) signale("next partage par deux demi-aretes", i);
        if (h.twin && !sh.count(h.twin)) signale("twin invalide", i);
    }
    for (std::size_t i = 0; i < faces_.size(); ++i)
        if (!sh.count(faces_[i].he)) signale("face->he invalide", i);
    for (std::size_t i = 0; i < vertices_.size(); ++i)
        if (vertices_[i].he && !sh.count(vertices_[i].he)) signale("sommet->he invalide", i);
    if (!err.empty()) return err;      // la suite suppose des pointeurs valides

    // 2. Chaque boucle next forme une face de 3 cotes ou plus, et toutes les demi-aretes sont utilisees
    std::size_t parcourues = 0;
    for (std::size_t i = 0; i < faces_.size(); ++i) {
        const HalfEdge* h = faces_[i].he;
        std::size_t n = 0;
        do {
            if (h->face != &faces_[i]) signale("boucle melant plusieurs faces", i);
            h = h->next;
            ++n;
        } while (h != faces_[i].he && n <= halfedges_.size());
        if (n < 3) signale("face de moins de 3 cotes", i);
        parcourues += n;
    }
    if (parcourues != halfedges_.size()) err.push_back("demi-aretes hors de toute boucle de face");
    if (!err.empty()) return err;

    // 3. Aretes, twins et sommets
    std::map<std::pair<const Vertex*, const Vertex*>, int> vues;   // (origine, cible) deja rencontrees
    for (std::size_t i = 0; i < halfedges_.size(); ++i) {
        const HalfEdge& h = halfedges_[i];
        const Vertex* o = origine(&h);
        if (o == h.target) signale("arete reduite a un point", i);
        if (++vues[{o, h.target}] > 1) signale("arete orientee dupliquee", i);
        if (h.twin) {
            if (h.twin == &h || h.twin->twin != &h) signale("twin non reciproque", i);
            else if (h.twin->target != o || origine(h.twin) != h.target)
                signale("twin ne relie pas les memes sommets", i);
        }
    }
    for (std::size_t i = 0; i < vertices_.size(); ++i)
        if (vertices_[i].he && origine(vertices_[i].he) != &vertices_[i])
            signale("sommet->he ne part pas du sommet", i);
    return err;
}

bool HalfEdgeMesh::exporterOBJ(const std::string& chemin) const
{
    std::ofstream out(chemin);
    if (!out) return false;
    out.precision(std::numeric_limits<double>::max_digits10);

    std::unordered_map<const Vertex*, std::size_t> numero;   // OBJ numerote depuis 1
    for (const Vertex& v : vertices_) {
        numero.emplace(&v, numero.size() + 1);
        out << "v " << v.x << ' ' << v.y << ' ' << v.z << '\n';
    }
    for (const Face& f : faces_) {
        out << 'f';
        const HalfEdge* h = f.he;
        do {
            out << ' ' << numero.at(origine(h));
            h = h->next;
        } while (h != f.he);
        out << '\n';
    }
    return bool(out);
}

// ===============================================================
// Operations topologiques
// ===============================================================

bool HalfEdgeMesh::existeArete(const Vertex* a, const Vertex* b) const
{
    for (const HalfEdge& h : halfedges_) {
        const Vertex* o = origine(&h);
        if ((o == a && h.target == b) || (o == b && h.target == a)) return true;
    }
    return false;
}

// Bascule l'arete a-b en c-d : triangles (a,b,c) et (b,a,d) -> (d,c,a) et (c,d,b)
bool HalfEdgeMesh::flipArete(const HalfEdge* arete)
{
    if (!arete || !arete->twin) return false;                  // arete de bord
    HalfEdge* h = const_cast<HalfEdge*>(arete);
    HalfEdge* t = h->twin;
    if (!estTriangle(h) || !estTriangle(t)) return false;

    HalfEdge *h1 = h->next, *h2 = h1->next;                    // b->c, c->a
    HalfEdge *t1 = t->next, *t2 = t1->next;                    // a->d, d->b
    Vertex *a = t->target, *b = h->target, *c = h1->target, *d = t1->target;
    if (c == d || existeArete(c, d)) return false;             // creerait un doublon

    Face *f1 = h->face, *f2 = t->face;

    h->target = c;  h->next = h2;  h2->next = t1;  t1->next = h;
    t->target = d;  t->next = t2;  t2->next = h1;  h1->next = t;
    t1->face = f1;
    h1->face = f2;
    f1->he = h;
    f2->he = t;
    if (a->he == h) a->he = t1;                                // a ne doit plus pointer vers h
    if (b->he == t) b->he = h1;
    return true;
}

// Coupe le triangle de h : h devient a->m, puis on relie m au sommet oppose c.
// Renvoie la nouvelle demi-arete m->b (b = ancienne cible de h).
HalfEdge* HalfEdgeMesh::decouperTriangle(HalfEdge* h, Vertex* m)
{
    HalfEdge *h1 = h->next, *h2 = h1->next;                    // b->c, c->a
    Vertex *b = h->target, *c = h1->target;
    Face* ancienne = h->face;                                  // garde le triangle (a,m,c)
    Face* nouvelle = nouvelleFace();                           // recoit le triangle (m,b,c)

    HalfEdge* n  = nouvelleDemiArete(b, nouvelle);             // m->b
    HalfEdge* e1 = nouvelleDemiArete(c, ancienne);             // m->c
    HalfEdge* e2 = nouvelleDemiArete(m, nouvelle);             // c->m

    h->target = m;
    h->next = e1;  e1->next = h2;                              // (a,m,c) : h, e1, h2
    n->next = h1;  h1->next = e2;  e2->next = n;               // (m,b,c) : n, h1, e2
    h1->face = nouvelle;
    ancienne->he = h;
    nouvelle->he = n;
    lier(e1, e2);
    return n;
}

// Insere un sommet m sur l'arete (alpha = 0.5 : milieu) et coupe les triangles voisins
const Vertex* HalfEdgeMesh::splitArete(const HalfEdge* arete, double alpha)
{
    if (!arete || alpha <= 0.0 || alpha >= 1.0) return nullptr;
    HalfEdge* h = const_cast<HalfEdge*>(arete);
    HalfEdge* t = h->twin;                                     // nullptr sur un bord
    if (!estTriangle(h) || (t && !estTriangle(t))) return nullptr;

    const Vertex *a = origine(h), *b = h->target;
    Vertex* m = nouveauSommet((1 - alpha) * a->x + alpha * b->x,
                              (1 - alpha) * a->y + alpha * b->y,
                              (1 - alpha) * a->z + alpha * b->z);

    HalfEdge* n = decouperTriangle(h, m);                      // cote de h : m->b
    m->he = n;
    if (t) {
        HalfEdge* u = decouperTriangle(t, m);                  // cote de t : m->a
        lier(h, u);                                            // a->m  <->  m->a
        lier(t, n);                                            // b->m  <->  m->b
    }
    return m;
}

// ===============================================================
// Statistiques et ajouts d'elements
// ===============================================================

Stats HalfEdgeMesh::stats() const
{
    Stats s;
    for (const HalfEdge& h : halfedges_)
        if (h.twin == nullptr) ++s.sansTwin;
    s.V = long(vertices_.size());
    s.F = long(faces_.size());
    s.E = (long(halfedges_.size()) + long(s.sansTwin)) / 2;    // une arete de bord n'a qu'une demi-arete
    s.euler = s.V - s.E + s.F;
    return s;
}

Vertex* HalfEdgeMesh::nouveauSommet(double x, double y, double z)
{
    Vertex v;
    v.x = x;
    v.y = y;
    v.z = z;
    vertices_.push_back(v);
    return &vertices_.back();
}

Face* HalfEdgeMesh::nouvelleFace()
{
    faces_.push_back(Face());
    return &faces_.back();
}

HalfEdge* HalfEdgeMesh::nouvelleDemiArete(Vertex* cible, Face* f)
{
    HalfEdge h;
    h.target = cible;
    h.face = f;
    halfedges_.push_back(h);
    return &halfedges_.back();
}
