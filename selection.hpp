// selection.hpp : trouve le sommet, l'arete ou la face sous un rayon (sans OpenGL)
#pragma once

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <limits>

#include "halfedge.hpp"

// Vertex -> vecteur Eigen : Eigen sert uniquement aux calculs de rendu / selection
inline Eigen::Vector3d position(const Vertex& v) { return Eigen::Vector3d(v.x, v.y, v.z); }

enum class Mode { Sommet, Arete, Face };

struct Selection {
    const Vertex* sommet = nullptr;
    const HalfEdge*  arete  = nullptr;
    const Face*   face   = nullptr;
};

// Moller-Trumbore, double face. s = parametre du point d'impact sur le rayon.
inline bool rayonTriangle(const Eigen::Vector3d& o, const Eigen::Vector3d& dir,
                          const Eigen::Vector3d& a, const Eigen::Vector3d& b,
                          const Eigen::Vector3d& c, double& s) {
    const Eigen::Vector3d e1 = b - a, e2 = c - a, p = dir.cross(e2);
    const double det = e1.dot(p);
    if (std::abs(det) <= 1e-12 * e1.norm() * e2.norm() * dir.norm()) return false;
    const Eigen::Vector3d tv = o - a, q = tv.cross(e1);
    const double u = tv.dot(p) / det, v = dir.dot(q) / det;
    if (u < 0 || v < 0 || u + v > 1) return false;
    s = e2.dot(q) / det;
    return s > 0;
}

inline double distanceSegment(const Eigen::Vector3d& p, const Eigen::Vector3d& a,
                              const Eigen::Vector3d& b) {
    const Eigen::Vector3d ab = b - a;
    const double l2 = ab.squaredNorm();
    const double k = l2 > 0 ? std::max(0.0, std::min(1.0, (p - a).dot(ab) / l2)) : 0.0;
    return (p - (a + k * ab)).norm();
}

// Face la plus proche touchee, puis son sommet ou son arete le plus proche de l'impact.
inline Selection selectionner(const HalfEdgeMesh& m, const Eigen::Vector3d& o,
                              const Eigen::Vector3d& dir, Mode mode) {
    Selection sel;
    double meilleur = std::numeric_limits<double>::max();
    const Face* touchee = nullptr;
    for (const Face& f : m.faces()) {
        const auto s = m.sommetsDeFace(&f);
        for (size_t i = 1; i + 1 < s.size(); ++i) {
            double d;
            if (rayonTriangle(o, dir, position(*s[0]), position(*s[i]), position(*s[i + 1]), d) && d < meilleur) {
                meilleur = d;
                touchee = &f;
            }
        }
    }
    if (!touchee) return sel;
    if (mode == Mode::Face) { sel.face = touchee; return sel; }

    const Eigen::Vector3d impact = o + meilleur * dir;
    double dmin = std::numeric_limits<double>::max();
    const HalfEdge* h = touchee->he;
    do {
        const double d = mode == Mode::Sommet
            ? (impact - position(*h->target)).norm()
            : distanceSegment(impact, position(*HalfEdgeMesh::origine(h)), position(*h->target));
        if (d < dmin) {
            dmin = d;
            if (mode == Mode::Sommet) sel.sommet = h->target;
            else                      sel.arete = h;
        }
        h = h->next;
    } while (h != touchee->he);
    return sel;
}
