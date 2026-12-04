// visualiseur.cpp : visualiseur OpenGL 3.3 (GLFW) pour HalfEdgeMesh
//   charger un maillage, le tourner a la souris, selectionner, basculer / couper une arete.
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <GLFW/glfw3.h>

#include <Eigen/Dense>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "halfedge.hpp"
#include "lecture.hpp"
#include "selection.hpp"

// ===============================================================
// Console
// ===============================================================

void afficherStats(const HalfEdgeMesh& m, const std::string& titre) {
    const Stats s = m.stats();
    std::cout << "\n=== " << titre << " ===\n"
              << "V=" << s.V << "  E=" << s.E << "  F=" << s.F << "  V-E+F=" << s.euler << "\n"
              << "Demi-aretes de bord : " << s.sansTwin
              << (s.sansTwin == 0 ? "  -> maillage ferme\n" : "  -> maillage ouvert\n");
    if (m.aretesDupliquees())
        std::cout << "Attention : " << m.aretesDupliquees() << " aretes orientees dupliquees\n";
}

// ===============================================================
// Donnees envoyees a la carte graphique
// ===============================================================

struct GPUMesh {
    GLuint vao = 0, vbo = 0;
    GLsizei count = 0;                                    // nombre de sommets a dessiner
    Eigen::Vector3d centre = Eigen::Vector3d::Zero();     // le maillage est recentre ...
    double rayon = 1;                                     // ... et ramene a un rayon 1
};

// Copie "valeurs" (floats) dans le VBO ; chaque sommet occupe "taille" floats (3 = position, 6 = position + normale)
void envoyerBuffer(GPUMesh& g, const std::vector<float>& valeurs, int taille, GLenum usage) {
    if (!g.vao) glGenVertexArrays(1, &g.vao);
    if (!g.vbo) glGenBuffers(1, &g.vbo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(valeurs.size() * sizeof(float)), valeurs.data(), usage);

    const GLsizei pas = taille * sizeof(float);
    glEnableVertexAttribArray(0);                         // position
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, pas, (void*)0);
    if (taille == 6) {
        glEnableVertexAttribArray(1);                     // normale
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, pas, (void*)(3 * sizeof(float)));
    }
    g.count = GLsizei(valeurs.size() / taille);
}

// Normale d'un polygone (methode de Newell)
Eigen::Vector3d normale(const std::vector<Eigen::Vector3d>& p) {
    Eigen::Vector3d n = Eigen::Vector3d::Zero();
    for (size_t i = 0; i < p.size(); ++i) {
        const Eigen::Vector3d& a = p[i];
        const Eigen::Vector3d& b = p[(i + 1) % p.size()];
        n += Eigen::Vector3d((a.y() - b.y()) * (a.z() + b.z()),
                             (a.z() - b.z()) * (a.x() + b.x()),
                             (a.x() - b.x()) * (a.y() + b.y()));
    }
    if (n.norm() > 0) n.normalize();
    return n;
}

void ajouter(std::vector<float>& buf, const Eigen::Vector3d& v) {
    for (int k = 0; k < 3; ++k) buf.push_back(float(v[k]));
}

// Tout le maillage : chaque face est decoupee en triangles (position + normale)
void envoyerMaillage(const HalfEdgeMesh& m, GPUMesh& g) {
    if (m.sommets().empty()) return;

    Eigen::Vector3d mn = position(m.sommets()[0]), mx = mn;       // boite englobante
    for (const Vertex& v : m.sommets()) {
        mn = mn.cwiseMin(position(v));
        mx = mx.cwiseMax(position(v));
    }
    g.centre = (mn + mx) / 2;
    g.rayon = std::max((mx - mn).maxCoeff() / 2, 1e-12);

    std::vector<float> buf;
    for (const Face& f : m.faces()) {
        std::vector<Eigen::Vector3d> p;
        for (const Vertex* v : m.sommetsDeFace(&f)) p.push_back((position(*v) - g.centre) / g.rayon);
        const Eigen::Vector3d n = normale(p);

        for (size_t i = 1; i + 1 < p.size(); ++i)                  // triangles (p0, pi, pi+1)
            for (const Eigen::Vector3d* q : {&p[0], &p[i], &p[i + 1]}) {
                ajouter(buf, *q);
                ajouter(buf, n);
            }
    }
    envoyerBuffer(g, buf, 6, GL_STATIC_DRAW);
}

// Selection : un point, un segment ou une face. Renvoie la primitive OpenGL a dessiner.
GLenum envoyerSelection(const Selection& sel, const GPUMesh& mesh, GPUMesh& g) {
    std::vector<float> buf;
    auto ajouterSommet = [&](const Vertex* v) { ajouter(buf, (position(*v) - mesh.centre) / mesh.rayon); };

    GLenum type = GL_POINTS;
    if (sel.sommet) ajouterSommet(sel.sommet);
    if (sel.arete) {
        type = GL_LINES;
        ajouterSommet(HalfEdgeMesh::origine(sel.arete));
        ajouterSommet(sel.arete->target);
    }
    if (sel.face) {
        type = GL_TRIANGLES;
        const HalfEdge* premiere = sel.face->he;
        for (const HalfEdge* h = premiere->next; h->next != premiere; h = h->next) {
            ajouterSommet(premiere->target);
            ajouterSommet(h->target);
            ajouterSommet(h->next->target);
        }
    }
    envoyerBuffer(g, buf, 3, GL_DYNAMIC_DRAW);
    return type;
}

// ===============================================================
// Shaders
// ===============================================================

enum Style { SURFACE = 0, FILAIRE = 1, SELECTION = 2 };

const char* VERT = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uMVP;
uniform mat3 uRot;
out vec3 vN;
void main() {
    vN = uRot * aNormal;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)GLSL";

const char* FRAG = R"GLSL(
#version 330 core
in vec3 vN;
uniform int uStyle;                  // 0 surface, 1 filaire, 2 selection
out vec4 color;
void main() {
    if (uStyle == 2) { color = vec4(1.0, 0.45, 0.0, 1.0); return; }
    if (uStyle == 1) { color = vec4(0.08, 0.08, 0.10, 1.0); return; }
    float d = abs(normalize(vN).z);                    // lumiere = camera, double face
    color = vec4(vec3(0.35, 0.55, 0.85) * (0.30 + 0.70 * d), 1.0);
}
)GLSL";

GLuint compiler(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::cerr << "Erreur shader :\n" << log << "\n";
    }
    return s;
}

GLuint creerProgramme() {
    GLuint p = glCreateProgram();
    GLuint v = compiler(GL_VERTEX_SHADER, VERT), f = compiler(GL_FRAGMENT_SHADER, FRAG);
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

// ===============================================================
// Camera orbitale et evenements GLFW
// ===============================================================

static float  gYaw = 0.6f, gPitch = 0.4f, gDist = 3.0f;
static bool   gDrag = false, gWire = true;
static double gLastX = 0, gLastY = 0, gPressX = 0, gPressY = 0;
static bool   gClic = false;           // clic sans glisser : selection demandee
static Mode   gMode = Mode::Arete;
static unsigned int gCommande = 0;     // lettre tapee, traitee dans la boucle principale
static std::string  gPending;          // fichier depose dans la fenetre

void onMouseButton(GLFWwindow* w, int button, int action, int) {
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    gDrag = (action == GLFW_PRESS);
    glfwGetCursorPos(w, &gLastX, &gLastY);
    if (action == GLFW_PRESS) { gPressX = gLastX; gPressY = gLastY; }
    else if (std::hypot(gLastX - gPressX, gLastY - gPressY) < 4) gClic = true;
}

void onCursor(GLFWwindow*, double x, double y) {
    if (gDrag) {
        gYaw   += float(x - gLastX) * 0.01f;
        gPitch += float(y - gLastY) * 0.01f;
        gPitch = std::max(-1.5f, std::min(1.5f, gPitch));
    }
    gLastX = x;
    gLastY = y;
}

void onScroll(GLFWwindow*, double, double dy) {
    gDist *= (dy > 0) ? 0.9f : 1.1f;
    gDist = std::max(1.2f, std::min(20.0f, gDist));
}

void onKey(GLFWwindow* w, int key, int, int action, int) {
    if (action == GLFW_PRESS && key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(w, GLFW_TRUE);
}

// onChar respecte la disposition du clavier (AZERTY compris)
void onChar(GLFWwindow*, unsigned int c) {
    if (c < 128) gCommande = static_cast<unsigned int>(std::tolower(int(c)));
}

void onDrop(GLFWwindow*, int count, const char** paths) {
    if (count > 0) gPending = paths[0];
}

Eigen::Matrix3f rotationCamera() {
    return (Eigen::AngleAxisf(gPitch, Eigen::Vector3f::UnitX()) *
            Eigen::AngleAxisf(gYaw, Eigen::Vector3f::UnitY())).toRotationMatrix();
}

Eigen::Matrix4f matriceMVP(float aspect) {
    Eigen::Matrix4f vue = Eigen::Matrix4f::Identity();
    vue.block<3, 3>(0, 0) = rotationCamera();
    vue(2, 3) = -gDist;

    const float fovy = 0.8f, n = 0.1f, f = 100.0f, t = std::tan(fovy / 2);
    Eigen::Matrix4f proj = Eigen::Matrix4f::Zero();
    proj(0, 0) = 1 / (aspect * t);
    proj(1, 1) = 1 / t;
    proj(2, 2) = -(f + n) / (f - n);
    proj(2, 3) = -2 * f * n / (f - n);
    proj(3, 2) = -1;
    return proj * vue;
}

// Element du maillage sous le curseur : on lance un rayon du plan proche au plan lointain
Selection cliquer(GLFWwindow* w, const HalfEdgeMesh& m, const GPUMesh& g) {
    int largeur, hauteur;
    glfwGetWindowSize(w, &largeur, &hauteur);          // memes unites que le curseur
    double x, y;
    glfwGetCursorPos(w, &x, &y);

    const Eigen::Matrix4d inverse = matriceMVP(float(largeur) / float(hauteur)).cast<double>().inverse();
    const double nx = 2 * x / largeur - 1, ny = 1 - 2 * y / hauteur;
    auto pointDuRayon = [&](double z) {               // z = -1 : plan proche, 1 : plan lointain
        const Eigen::Vector4d p = inverse * Eigen::Vector4d(nx, ny, z, 1);
        return Eigen::Vector3d(p.head<3>() / p.w() * g.rayon + g.centre);
    };
    const Eigen::Vector3d proche = pointDuRayon(-1), loin = pointDuRayon(1);
    return selectionner(m, proche, loin - proche, gMode);
}

// ===============================================================
// Application
// ===============================================================

// Tout ce que le visualiseur manipule
struct Appli {
    GLFWwindow* fenetre = nullptr;
    HalfEdgeMesh mesh;
    Selection sel;
    GPUMesh gpu, gpuSel;
    GLenum typeSel = GL_POINTS;
    GLuint prog = 0;

    void oublierSelection() {      // apres un chargement ou une modification, les pointeurs ne sont plus a jour
        sel = Selection();
        gpuSel.count = 0;
    }

    void charger(const std::string& path) {
        MaillageBrut brut;
        if (!lireMaillage(path, brut)) {
            std::cerr << "Impossible de charger " << path << "\n";
            return;
        }
        if (brut.facesIgnorees) std::cout << brut.facesIgnorees << " faces ignorees (points, segments, degenerees)\n";
        if (!mesh.construire(brut.points, brut.polygones)) {
            std::cerr << "Maillage invalide (face < 3 sommets, indice hors limites ou arete nulle) : " << path << "\n";
            return;
        }
        oublierSelection();
        afficherStats(mesh, path);
        envoyerMaillage(mesh, gpu);
        glfwSetWindowTitle(fenetre, ("Half-edge viewer - " + path).c_str());
    }

    // Une touche = une commande
    void executerCommande(unsigned int touche) {
        bool modifie = false;
        switch (touche) {
            case 'v': gMode = Mode::Sommet; std::cout << "Mode sommet\n"; break;
            case 'a': gMode = Mode::Arete;  std::cout << "Mode arete\n";  break;
            case 'p': gMode = Mode::Face;   std::cout << "Mode face\n";   break;
            case 'w': gWire = !gWire; break;
            case 'b':
                modifie = mesh.flipArete(sel.arete);
                std::cout << (modifie ? "Flip effectue\n" : "Flip impossible (choisir une arete interieure valide)\n");
                break;
            case 'd':
                modifie = mesh.splitArete(sel.arete) != nullptr;
                std::cout << (modifie ? "Split effectue\n" : "Split impossible (choisir une arete)\n");
                break;
            case 'i': {
                const std::vector<std::string> erreurs = mesh.checkIntegrity();
                std::cout << "Integrite : " << (erreurs.empty() ? "OK" : std::to_string(erreurs.size()) + " erreur(s)") << "\n";
                for (const std::string& e : erreurs) std::cout << "  " << e << "\n";
                break;
            }
            case 'e':
                if (!mesh.faces().empty())
                    std::cout << (mesh.exporterOBJ("export.obj") ? "export.obj ecrit\n" : "Echec de l'export\n");
                break;
        }
        if (modifie) {
            envoyerMaillage(mesh, gpu);
            afficherStats(mesh, "maillage modifie");
            oublierSelection();
        }
    }

    void dessiner(int largeur, int hauteur) {
        glViewport(0, 0, largeur, hauteur);
        glClearColor(0.95f, 0.95f, 0.97f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (gpu.count == 0) return;

        const Eigen::Matrix4f mvp = matriceMVP(float(largeur) / float(hauteur));
        const Eigen::Matrix3f rot = rotationCamera();
        glUseProgram(prog);
        glUniformMatrix4fv(glGetUniformLocation(prog, "uMVP"), 1, GL_FALSE, mvp.data());
        glUniformMatrix3fv(glGetUniformLocation(prog, "uRot"), 1, GL_FALSE, rot.data());
        const GLint uStyle = glGetUniformLocation(prog, "uStyle");

        // 1) surface (legerement reculee pour que le filaire passe devant)
        glBindVertexArray(gpu.vao);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
        glUniform1i(uStyle, SURFACE);
        glDrawArrays(GL_TRIANGLES, 0, gpu.count);
        glDisable(GL_POLYGON_OFFSET_FILL);

        // 2) aretes
        if (gWire) {
            glUniform1i(uStyle, FILAIRE);
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glDrawArrays(GL_TRIANGLES, 0, gpu.count);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        // 3) selection, par-dessus tout
        if (gpuSel.count > 0) {
            glDisable(GL_DEPTH_TEST);
            glUniform1i(uStyle, SELECTION);
            glBindVertexArray(gpuSel.vao);
            glDrawArrays(typeSel, 0, gpuSel.count);
            if (typeSel == GL_LINES) glDrawArrays(GL_POINTS, 0, gpuSel.count);   // extremites visibles
            glEnable(GL_DEPTH_TEST);
        }
    }
};

GLFWwindow* creerFenetre() {
    if (!glfwInit()) { std::cerr << "GLFW : echec d'initialisation\n"; return nullptr; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* fenetre = glfwCreateWindow(1000, 800, "Half-edge viewer", nullptr, nullptr);
    if (!fenetre) { std::cerr << "Impossible de creer la fenetre OpenGL 3.3\n"; glfwTerminate(); return nullptr; }
    glfwMakeContextCurrent(fenetre);
    glfwSwapInterval(1);

    glfwSetMouseButtonCallback(fenetre, onMouseButton);
    glfwSetCursorPosCallback(fenetre, onCursor);
    glfwSetScrollCallback(fenetre, onScroll);
    glfwSetKeyCallback(fenetre, onKey);
    glfwSetDropCallback(fenetre, onDrop);
    glfwSetCharCallback(fenetre, onChar);
    return fenetre;
}

int main(int argc, char** argv) {
    Appli app;
    app.fenetre = creerFenetre();
    if (!app.fenetre) return 1;

    app.prog = creerProgramme();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glPointSize(10);

    if (argc > 1) app.charger(argv[1]);
    else std::cout << "Glisse un fichier 3D dans la fenetre (ou : ./visualiseur fichier.obj)\n";
    std::cout << "Selection : v = sommet, a = arete, p = face, puis clic\n"
              << "b = basculer (flip), d = decouper (split), i = integrite,\n"
              << "e = exporter (export.obj), w = filaire, Echap = quitter\n";

    while (!glfwWindowShouldClose(app.fenetre)) {
        glfwPollEvents();

        if (!gPending.empty()) { app.charger(gPending); gPending.clear(); }
        if (gCommande)         { app.executerCommande(gCommande); gCommande = 0; }
        if (gClic && !app.mesh.faces().empty()) {
            app.sel = cliquer(app.fenetre, app.mesh, app.gpu);
            app.typeSel = envoyerSelection(app.sel, app.gpu, app.gpuSel);
        }
        gClic = false;

        int largeur, hauteur;
        glfwGetFramebufferSize(app.fenetre, &largeur, &hauteur);
        if (largeur > 0 && hauteur > 0) app.dessiner(largeur, hauteur);   // fenetre reduite : rien a dessiner
        glfwSwapBuffers(app.fenetre);
    }

    glfwDestroyWindow(app.fenetre);
    glfwTerminate();
    return 0;
}
