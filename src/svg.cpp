#include <yurba/svg/svg.h>
#include "svgelement.h"
#include "svgrenderstate.h"
#include "svggeometryelement.h"

#include <cstring>
#include <fstream>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace yurba::svg {

bool addFontFaceFromFile(const std::string& family, bool bold, bool italic, const std::string& filename)
{
    return fontFaceCache()->addFontFace(family, bold, italic, FontFace(filename.c_str()));
}

bool addFontFaceFromData(const std::string& family, bool bold, bool italic, const void* data, size_t length,
                         DestroyFunc destroy, void* closure)
{
    return fontFaceCache()->addFontFace(family, bold, italic, FontFace(data, length, destroy, closure));
}

Bitmap::Bitmap(int width, int height)
    : m_surface(plutovg_surface_create(width, height))
{
}

Bitmap::Bitmap(uint8_t* data, int width, int height, int stride)
    : m_surface(plutovg_surface_create_for_data(data, width, height, stride))
{
}

Bitmap::Bitmap(const Bitmap& bitmap)
    : m_surface(plutovg_surface_reference(bitmap.surface()))
{
}

Bitmap::Bitmap(Bitmap&& bitmap)
    : m_surface(bitmap.release())
{
}

Bitmap::~Bitmap()
{
    plutovg_surface_destroy(m_surface);
}

Bitmap& Bitmap::operator=(const Bitmap& bitmap)
{
    Bitmap(bitmap).swap(*this);
    return *this;
}

void Bitmap::swap(Bitmap& bitmap)
{
    std::swap(m_surface, bitmap.m_surface);
}

uint8_t* Bitmap::data() const
{
    if(m_surface)
        return plutovg_surface_get_data(m_surface);
    return nullptr;
}

int Bitmap::width() const
{
    if(m_surface)
        return plutovg_surface_get_width(m_surface);
    return 0;
}

int Bitmap::height() const
{
    if(m_surface)
        return plutovg_surface_get_height(m_surface);
    return 0;
}

int Bitmap::stride() const
{
    if(m_surface)
        return plutovg_surface_get_stride(m_surface);
    return 0;
}

void Bitmap::clear(uint32_t value)
{
    if(m_surface == nullptr)
        return;
    plutovg_color_t color;
    plutovg_color_init_rgba32(&color, value);
    plutovg_surface_clear(m_surface, &color);
}

void Bitmap::convertToRGBA()
{
    if(m_surface == nullptr)
        return;
    auto data = plutovg_surface_get_data(m_surface);
    auto width = plutovg_surface_get_width(m_surface);
    auto height = plutovg_surface_get_height(m_surface);
    auto stride = plutovg_surface_get_stride(m_surface);
    plutovg_convert_argb_to_rgba(data, data, width, height, stride);
}

Bitmap& Bitmap::operator=(Bitmap&& bitmap)
{
    Bitmap(std::move(bitmap)).swap(*this);
    return *this;
}

bool Bitmap::writeToPng(const std::string& filename) const
{
    if(m_surface)
        return plutovg_surface_write_to_png(m_surface, filename.data());
    return false;
}

bool Bitmap::writeToPng(WriteFunc callback, void* closure) const
{
    if(m_surface)
        return plutovg_surface_write_to_png_stream(m_surface, callback, closure);
    return false;
}

plutovg_surface_t* Bitmap::release()
{
    return std::exchange(m_surface, nullptr);
}

Box::Box(float x, float y, float w, float h)
    : x(x), y(y), w(w), h(h)
{
}

Box::Box(const Rect& rect)
    : x(rect.x), y(rect.y), w(rect.w), h(rect.h)
{
}

Box& Box::transform(const Matrix &matrix)
{
    *this = transformed(matrix);
    return *this;
}

Box Box::transformed(const Matrix& matrix) const
{
    return Transform(matrix).mapRect(*this);
}

Matrix::Matrix(float a, float b, float c, float d, float e, float f)
    : a(a), b(b), c(c), d(d), e(e), f(f)
{
}

Matrix::Matrix(const plutovg_matrix_t& matrix)
    : a(matrix.a), b(matrix.b), c(matrix.c), d(matrix.d), e(matrix.e), f(matrix.f)
{
}

Matrix::Matrix(const Transform& transform)
    : Matrix(transform.matrix())
{
}

Matrix Matrix::operator*(const Matrix& matrix) const
{
    return Transform(*this) * Transform(matrix);
}

Matrix& Matrix::operator*=(const Matrix &matrix)
{
    return (*this = *this * matrix);
}

Matrix& Matrix::multiply(const Matrix& matrix)
{
    return (*this *= matrix);
}

Matrix& Matrix::scale(float sx, float sy)
{
    return multiply(scaled(sx, sy));
}

Matrix& Matrix::translate(float tx, float ty)
{
    return multiply(translated(tx, ty));
}

Matrix& Matrix::rotate(float angle, float cx, float cy)
{
    return multiply(rotated(angle, cx, cy));
}

Matrix& Matrix::shear(float shx, float shy)
{
    return multiply(sheared(shx, shy));
}

Matrix Matrix::inverse() const
{
    return Transform(*this).inverse();
}

Matrix& Matrix::invert()
{
    return (*this = inverse());
}

void Matrix::reset()
{
    *this = Matrix(1, 0, 0, 1, 0, 0);
}

Matrix Matrix::translated(float tx, float ty)
{
    return Transform::translated(tx, ty);
}

Matrix Matrix::scaled(float sx, float sy)
{
    return Transform::scaled(sx, sy);
}

Matrix Matrix::rotated(float angle, float cx, float cy)
{
    return Transform::rotated(angle, cx, cy);
}

Matrix Matrix::sheared(float shx, float shy)
{
    return Transform::sheared(shx, shy);
}

Node::Node(SVGNode* node)
    : m_node(node)
{
}

bool Node::isTextNode() const
{
    return m_node && m_node->isTextNode();
}

bool Node::isElement() const
{
    return m_node && m_node->isElement();
}

TextNode Node::toTextNode() const
{
    if(m_node && m_node->isTextNode())
        return static_cast<SVGTextNode*>(m_node);
    return TextNode();
}

Element Node::toElement() const
{
    if(m_node && m_node->isElement())
        return static_cast<SVGElement*>(m_node);
    return Element();
}

Element Node::parentElement() const
{
    if(m_node)
        return m_node->parentElement();
    return Element();
}

TextNode::TextNode(SVGTextNode* text)
    : Node(text)
{
}

const std::string& TextNode::data() const
{
    if(m_node)
        return text()->data();
    return emptyString;
}

void TextNode::setData(const std::string& data)
{
    if(m_node) {
        text()->setData(data);
    }
}

SVGTextNode* TextNode::text() const
{
    return static_cast<SVGTextNode*>(m_node);
}

Element::Element(SVGElement* element)
    : Node(element)
{
}

bool Element::hasAttribute(const std::string& name) const
{
    if(m_node)
        return element()->hasAttribute(name);
    return false;
}

const std::string& Element::getAttribute(const std::string& name) const
{
    if(m_node)
        return element()->getAttribute(name);
    return emptyString;
}

void Element::setAttribute(const std::string& name, const std::string& value)
{
    if(m_node) {
        element()->setAttribute(name, value);
    }
}

void Element::render(Bitmap& bitmap, const Matrix& matrix) const
{
    if(m_node == nullptr || bitmap.isNull())
        return;
    auto canvas = Canvas::create(bitmap);
    SVGRenderState state(nullptr, nullptr, matrix, SVGRenderMode::Painting, canvas);
    element(true)->render(state);
}

Bitmap Element::renderToBitmap(int width, int height, uint32_t backgroundColor) const
{
    if(m_node == nullptr)
        return Bitmap();
    auto elementBounds = element(true)->localTransform().mapRect(element()->paintBoundingBox());
    if(elementBounds.isEmpty())
        return Bitmap();
    if(width <= 0 && height <= 0) {
        width = static_cast<int>(std::ceil(elementBounds.w));
        height = static_cast<int>(std::ceil(elementBounds.h));
    } else if(width > 0 && height <= 0) {
        height = static_cast<int>(std::ceil(width * elementBounds.h / elementBounds.w));
    } else if(height > 0 && width <= 0) {
        width = static_cast<int>(std::ceil(height * elementBounds.w / elementBounds.h));
    }

    auto xScale = width / elementBounds.w;
    auto yScale = height / elementBounds.h;

    Matrix matrix(xScale, 0, 0, yScale, -elementBounds.x * xScale, -elementBounds.y * yScale);
    Bitmap bitmap(width, height);
    if(backgroundColor) bitmap.clear(backgroundColor);
    render(bitmap, matrix);
    return bitmap;
}

Matrix Element::getLocalMatrix() const
{
    if(m_node)
        return element(true)->localTransform();
    return Matrix();
}

Matrix Element::getGlobalMatrix() const
{
    if(m_node == nullptr)
        return Matrix();
    auto transform = element(true)->localTransform();
    for(auto parent = element()->parentElement(); parent; parent = parent->parentElement())
        transform.postMultiply(parent->localTransform());
    return transform;
}

int Element::sourceOffset() const
{
    return m_node ? element()->sourceOffset() : -1;
}

Box Element::getFillBoundingBox() const
{
    if(m_node)
        return element(true)->fillBoundingBox();
    return Box();
}

void Element::setSourceOffset(int offset)
{
    if(m_node)
        element()->setSourceOffset(offset);
}

void Element::setSkipped(bool skipped)
{
    if(m_node)
        element()->setSkipped(skipped);
}

bool Element::foreignObjectBox(Box& box) const
{
    if(m_node == nullptr || element()->id() != ElementID::ForeignObject)
        return false;
    box = element(true)->fillBoundingBox();
    return true;
}

static void appendPathNumber(std::string& out, float value)
{
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.4g ", value);
    out += buffer;
}

bool Element::clipPathData(const Matrix& toTarget, std::string& data, bool& evenodd) const
{
    data.clear();
    evenodd = false;
    if(m_node == nullptr)
        return false;
    auto target = element(true);
    auto clipper = target->clipper();
    if(clipper == nullptr)
        return false;
    // only the first shape of a multi-shape clip
    auto clipTransform = clipper->localTransform();
    if(clipper->clipPathUnits().value() == Units::ObjectBoundingBox) {
        auto bbox = target->fillBoundingBox();
        clipTransform.translate(bbox.x, bbox.y);
        clipTransform.scale(bbox.w, bbox.h);
    }

    const Transform outer(toTarget);
    for(const auto& child : clipper->children()) {
        auto shape = toSVGElement(child);
        if(shape == nullptr || shape->isDisplayNone())
            continue;
        Transform shapeTransform(clipTransform);
        if(!shape->isGeometryElement()) {
            if(shape->id() != ElementID::Use)
                continue;
            shapeTransform.multiply(shape->localTransform());
            shape = toSVGElement(shape->firstChild());
            if(shape == nullptr || !shape->isGeometryElement())
                continue;
        }

        auto geometry = static_cast<const SVGGeometryElement*>(shape);
        if(!geometry->isRenderable())
            continue;
        evenodd = geometry->clip_rule() == FillRule::EvenOdd;
        const auto transform = shapeTransform * geometry->localTransform();
        plutovg_path_iterator_t it;
        plutovg_path_iterator_init(&it, geometry->path().data());
        plutovg_point_t points[3];
        while(plutovg_path_iterator_has_next(&it)) {
            auto command = plutovg_path_iterator_next(&it, points);
            int count = 0;
            switch(command) {
            case PLUTOVG_PATH_COMMAND_MOVE_TO:
                data += "M ";
                count = 1;
                break;
            case PLUTOVG_PATH_COMMAND_LINE_TO:
                data += "L ";
                count = 1;
                break;
            case PLUTOVG_PATH_COMMAND_CUBIC_TO:
                data += "C ";
                count = 3;
                break;
            case PLUTOVG_PATH_COMMAND_CLOSE:
                data += "Z ";
                break;
            }

            for(int i = 0; i < count; ++i) {
                auto point = outer.mapPoint(transform.mapPoint(points[i].x, points[i].y));
                appendPathNumber(data, point.x);
                appendPathNumber(data, point.y);
            }
        }

        return true;
    }

    return true;
}

bool Element::rendered() const
{
    if(m_node == nullptr)
        return false;
    for(const SVGElement* e = element(true); e; e = e->parentElement()) {
        if(e->isHiddenElement())
            return false;
    }

    return true;
}

float Element::opacity() const
{
    return m_node ? element(true)->opacity() : 1.f;
}

Element::Filter Element::filter(float& x, float& y) const
{
    x = y = 0.f;
    if(m_node == nullptr)
        return Filter::None;
    auto filter = element(true)->filter();
    if(filter == nullptr)
        return Filter::None;
    const SVGElement* blur = nullptr;
    for(const auto& child : filter->children()) {
        auto step = toSVGElement(child);
        if(step == nullptr)
            continue;
        if(blur || step->id() != ElementID::FeGaussianBlur)
            return Filter::Other;
        blur = step;
    }

    if(blur == nullptr)
        return Filter::Other;
    const auto& input = blur->getAttribute(PropertyID::In);
    if(!input.empty() && input != "SourceGraphic")
        return Filter::Other;
    const auto& text = blur->getAttribute(PropertyID::StdDeviation);
    const char* p = text.c_str();
    char* end = nullptr;
    x = std::strtof(p, &end);
    if(end == p)
        x = 0.f;
    while(end && (*end == ' ' || *end == ','))
        ++end;
    const char* q = end;
    y = q ? std::strtof(q, &end) : 0.f;
    if(end == q)
        y = x;
    if(x < 0.f || y < 0.f)
        return Filter::Other;
    return Filter::Blur;
}

Box Element::getLocalBoundingBox() const
{
    return getBoundingBox().transformed(getLocalMatrix());
}

Box Element::getGlobalBoundingBox() const
{
    return getBoundingBox().transformed(getGlobalMatrix());
}

Box Element::getBoundingBox() const
{
    if(m_node)
        return element(true)->paintBoundingBox();
    return Box();
}

NodeList Element::children() const
{
    if(m_node == nullptr)
        return NodeList();
    NodeList children;
    for(const auto& child : element()->children())
        children.push_back(child.get());
    return children;
}

SVGElement* Element::element(bool layoutIfNeeded) const
{
    auto element = static_cast<SVGElement*>(m_node);
    if(element && layoutIfNeeded)
        element->rootElement()->layoutIfNeeded();
    return element;
}

std::unique_ptr<Document> Document::loadFromFile(const std::string& filename)
{
    std::ifstream fs;
    fs.open(filename);
    if(!fs.is_open())
        return nullptr;
    std::string content;
    std::getline(fs, content, '\0');
    fs.close();
    return loadFromData(content);
}

std::unique_ptr<Document> Document::loadFromData(const std::string& string)
{
    return loadFromData(string.data(), string.size());
}

std::unique_ptr<Document> Document::loadFromData(const char* data)
{
    return loadFromData(data, std::strlen(data));
}

std::unique_ptr<Document> Document::loadFromData(const char* data, size_t length)
{
    std::unique_ptr<Document> document(new Document);
    if(!document->parse(data, length))
        return nullptr;
    return document;
}

float Document::width() const
{
    return rootElement(true)->intrinsicWidth();
}

float Document::height() const
{
    return rootElement(true)->intrinsicHeight();
}

Box Document::boundingBox() const
{
    return rootElement(true)->localTransform().mapRect(rootElement()->paintBoundingBox());
}

void Document::updateLayout()
{
    m_rootElement->layoutIfNeeded();
}

void Document::forceLayout()
{
    m_rootElement->forceLayout();
}

void Document::render(Bitmap& bitmap, const Matrix& matrix) const
{
    if(bitmap.isNull())
        return;
    auto canvas = Canvas::create(bitmap);
    SVGRenderState state(nullptr, nullptr, matrix, SVGRenderMode::Painting, canvas);
    rootElement(true)->render(state);
}

std::shared_ptr<const record::List> Document::record() const
{
    auto root = rootElement(true);
    auto canvas = Canvas::createRecording(root->intrinsicWidth(), root->intrinsicHeight());
    {
        Canvas::RecordingScope scope;
        SVGRenderState state(nullptr, nullptr, Matrix(), SVGRenderMode::Painting, canvas);
        root->render(state);
    }
    return canvas->takeRecord();
}

Bitmap Document::renderToBitmap(int width, int height, uint32_t backgroundColor) const
{
    auto intrinsicWidth = rootElement(true)->intrinsicWidth();
    auto intrinsicHeight = rootElement()->intrinsicHeight();
    if(intrinsicWidth == 0.f || intrinsicHeight == 0.f)
        return Bitmap();
    if(width <= 0 && height <= 0) {
        width = static_cast<int>(std::ceil(intrinsicWidth));
        height = static_cast<int>(std::ceil(intrinsicHeight));
    } else if(width > 0 && height <= 0) {
        height = static_cast<int>(std::ceil(width * intrinsicHeight / intrinsicWidth));
    } else if(height > 0 && width <= 0) {
        width = static_cast<int>(std::ceil(height * intrinsicWidth / intrinsicHeight));
    }

    auto xScale = width / intrinsicWidth;
    auto yScale = height / intrinsicHeight;

    Matrix matrix(xScale, 0, 0, yScale, 0, 0);
    Bitmap bitmap(width, height);
    if(backgroundColor) bitmap.clear(backgroundColor);
    render(bitmap, matrix);
    return bitmap;
}

Element Document::elementFromPoint(float x, float y) const
{
    return rootElement(true)->elementFromPoint(x, y);
}

Element Document::getElementById(const std::string& id) const
{
    return m_rootElement->getElementById(id);
}

Element Document::documentElement() const
{
    return m_rootElement.get();
}

SVGRootElement* Document::rootElement(bool layoutIfNeeded) const
{
    if(layoutIfNeeded)
        m_rootElement->layoutIfNeeded();
    return m_rootElement.get();
}

Document::Document(Document&&) = default;
Document& Document::operator=(Document&&) = default;

Document::Document() = default;
Document::~Document() = default;

} // namespace yurba::svg
