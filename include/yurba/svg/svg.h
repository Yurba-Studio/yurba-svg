
#ifndef YURBA_SVG_H
#define YURBA_SVG_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

typedef struct plutovg_surface plutovg_surface_t;
typedef struct plutovg_matrix plutovg_matrix_t;

namespace yurba::svg {

using DestroyFunc = void (*)(void* closure);
using WriteFunc = void (*)(void* closure, void* data, int size);

// Fonts for text, on top of the system fonts. The data must stay valid until destroy(closure) is called.
bool addFontFaceFromFile(const std::string& family, bool bold, bool italic, const std::string& filename);
bool addFontFaceFromData(const std::string& family, bool bold, bool italic, const void* data, size_t length,
                         DestroyFunc destroy, void* closure);

// Drawing commands for a renderer of your own. Masks, patterns, filters, text and images can't be recorded: they set
// List::unsupported, and the document has to be drawn with render() instead.
namespace record {

struct List;

struct Paint {
    enum Type : uint8_t { Color, Linear, Radial };
    Type type = Color;
    uint8_t spread = 0;                    // 0 pad, 1 reflect, 2 repeat
    float color[4] = {0, 0, 0, 1};         // r g b a, not premultiplied
    float values[5] = {0, 0, 0, 0, 0};     // linear: x1 y1 x2 y2; radial: cx cy r fx fy
    float matrix[6] = {1, 0, 0, 1, 0, 0};  // gradient transform, applied inside the command's
    std::vector<float> stops;              // offset r g b a per stop
    mutable std::shared_ptr<void> cache;   // free for the renderer to use
};

struct Command {
    enum Type : uint8_t { Fill, Stroke, ClipPath, ClipRect, Save, Restore, Group };
    Type type = Fill;
    uint8_t rule = 0;                      // 0 nonzero, 1 evenodd
    uint8_t cap = 0;                       // 0 butt, 1 round, 2 square
    uint8_t join = 0;                      // 0 miter, 1 round, 2 bevel
    float matrix[6] = {1, 0, 0, 1, 0, 0};  // a b c d e f
    std::vector<uint8_t> verbs;            // 0 move (1 point), 1 line (1), 2 cubic (3), 3 close (0)
    std::vector<float> points;             // x y of each point
    float rect[4] = {0, 0, 0, 0};          // ClipRect: x y w h
    std::shared_ptr<const Paint> paint;
    float width = 1, miter = 4, dashOffset = 0;
    std::vector<float> dashes;
    std::shared_ptr<const List> group;     // Group: drawn into a layer, then with opacity
    float opacity = 1;
    mutable std::shared_ptr<void> cache;   // free for the renderer to use
};

struct List {
    std::vector<Command> commands;
    bool unsupported = false;
    size_t points = 0;                     // points in all paths, groups included
    size_t count = 0;                      // commands, groups included
};

} // namespace record

class Bitmap {
public:
    Bitmap() = default;
    Bitmap(int width, int height);
    Bitmap(uint8_t* data, int width, int height, int stride);
    Bitmap(const Bitmap& bitmap);
    Bitmap(Bitmap&& bitmap);
    Bitmap(plutovg_surface_t* surface) : m_surface(surface) {}
    ~Bitmap();
    Bitmap& operator=(const Bitmap& bitmap);
    Bitmap& operator=(Bitmap&& bitmap);
    void swap(Bitmap& bitmap);
    uint8_t* data() const;
    int width() const;
    int height() const;
    int stride() const;
    void clear(uint32_t value);
    void convertToRGBA();
    bool isNull() const { return m_surface == nullptr; }
    bool writeToPng(const std::string& filename) const;
    bool writeToPng(WriteFunc callback, void* closure) const;

    plutovg_surface_t* surface() const { return m_surface; }

private:
    plutovg_surface_t* release();
    plutovg_surface_t* m_surface{nullptr};
};

class Rect;
class Matrix;

class Box {
public:
    Box() = default;
    Box(float x, float y, float w, float h);
    Box(const Rect& rect);
    Box& transform(const Matrix& matrix);
    Box transformed(const Matrix& matrix) const;
    float x{0};
    float y{0};
    float w{0};
    float h{0};
};

class Transform;

class Matrix {
public:
    Matrix() = default;
    Matrix(float a, float b, float c, float d, float e, float f);
    Matrix(const plutovg_matrix_t& matrix);
    Matrix(const Transform& transform);
    Matrix operator*(const Matrix& matrix) const;
    Matrix& operator*=(const Matrix& matrix);
    Matrix& multiply(const Matrix& matrix);
    Matrix& translate(float tx, float ty);
    Matrix& scale(float sx, float sy);
    Matrix& rotate(float angle, float cx = 0.f, float cy = 0.f);
    Matrix& shear(float shx, float shy);
    Matrix& invert();
    Matrix inverse() const;
    void reset();
    static Matrix translated(float tx, float ty);
    static Matrix scaled(float sx, float sy);
    static Matrix rotated(float angle, float cx = 0.f, float cy = 0.f);
    static Matrix sheared(float shx, float shy);
    float a{1};
    float b{0};
    float c{0};
    float d{1};
    float e{0};
    float f{0};
};

class SVGNode;
class SVGTextNode;
class SVGElement;

class Element;
class TextNode;

class Node {
public:
    Node() = default;
    bool isTextNode() const;
    bool isElement() const;
    TextNode toTextNode() const;
    Element toElement() const;
    Element parentElement() const;
    bool isNull() const { return m_node == nullptr; }
    operator bool() const { return !isNull(); }
    bool operator==(const Node& node) const { return m_node == node.m_node; }
    bool operator!=(const Node& node) const { return m_node != node.m_node; }

protected:
    Node(SVGNode* node);
    SVGNode* node() const { return m_node; }
    SVGNode* m_node{nullptr};
    friend class Element;
};

using NodeList = std::vector<Node>;

class TextNode : public Node {
public:
    TextNode() = default;
    const std::string& data() const;
    void setData(const std::string& data);

private:
    TextNode(SVGTextNode* text);
    SVGTextNode* text() const;
    friend class Node;
};

class Element : public Node {
public:
    Element() = default;
    bool hasAttribute(const std::string& name) const;
    const std::string& getAttribute(const std::string& name) const;
    void setAttribute(const std::string& name, const std::string& value);
    void render(Bitmap& bitmap, const Matrix& matrix = Matrix()) const;
    Bitmap renderToBitmap(int width = -1, int height = -1, uint32_t backgroundColor = 0x00000000) const;
    Matrix getLocalMatrix() const;
    Matrix getGlobalMatrix() const;
    Box getLocalBoundingBox() const;
    Box getGlobalBoundingBox() const;
    Box getBoundingBox() const;
    // without stroke and markers, like getBBox() in browsers
    Box getFillBoundingBox() const;
    // offset of the element's tag in the loaded text; -1 for elements created by <use>
    int sourceOffset() const;

    // Building without markup: Document::create(), these, then Document::finishBuild().
    // Returns a null element for an unknown tag.
    Element appendChild(const std::string& tagName);
    // for <text>, <tspan>, <textPath> and <style>
    void appendText(const std::string& text);
    // like an attribute in markup: style sheets override it
    void setMarkupAttribute(const std::string& name, const std::string& value);
    void setSourceOffset(int offset);
    // kept for <use> to reference, but not drawn or hit
    void setSkipped(bool skipped);

    // For drawing <foreignObject> content yourself.
    bool foreignObjectBox(Box& box) const;
    // the element's clip-path as SVG path data, transformed by toTarget; false if it has none
    bool clipPathData(const Matrix& toTarget, std::string& data, bool& evenodd) const;
    float opacity() const;
    // false if it or an ancestor isn't drawn
    bool rendered() const;
    enum class Filter { None, Blur, Other };
    // Blur: a single Gaussian blur of the element, with deviations blurX and blurY
    Filter filter(float& blurX, float& blurY) const;
    NodeList children() const;

private:
    Element(SVGElement* element);
    SVGElement* element(bool layoutIfNeeded = false) const;
    friend class Node;
    friend class Document;
};

using ElementList = std::vector<Element>;

class SVGRootElement;

class Document {
public:
    static std::unique_ptr<Document> loadFromFile(const std::string& filename);
    static std::unique_ptr<Document> loadFromData(const std::string& string);
    static std::unique_ptr<Document> loadFromData(const char* data);
    static std::unique_ptr<Document> loadFromData(const char* data, size_t length);

    // an empty <svg> to fill with Element::appendChild()
    static std::unique_ptr<Document> create();
    void finishBuild();
    void applyStyleSheet(const std::string& content);
    ElementList querySelectorAll(const std::string& content) const;
    float width() const;
    float height() const;
    Box boundingBox() const;
    void updateLayout();
    void forceLayout();
    void render(Bitmap& bitmap, const Matrix& matrix = Matrix()) const;
    Bitmap renderToBitmap(int width = -1, int height = -1, uint32_t backgroundColor = 0x00000000) const;
    // in document units: width() x height()
    std::shared_ptr<const record::List> record() const;
    Element elementFromPoint(float x, float y) const;
    Element getElementById(const std::string& id) const;
    Element documentElement() const;
    Document(Document&&);
    Document& operator=(Document&&);
    ~Document();

private:
    Document();
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;
    SVGRootElement* rootElement(bool layoutIfNeeded = false) const;
    bool parse(const char* data, size_t length);
    std::unique_ptr<SVGRootElement> m_rootElement;
    std::string m_builtStyleSheet;
    friend class SVGURIReference;
    friend class SVGNode;
    friend class Element;
};

} // namespace yurba::svg

#endif // YURBA_SVG_H
