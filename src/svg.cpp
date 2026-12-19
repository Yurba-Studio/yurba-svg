#include <yurba/svg/svg.h>
#include "element.h"
#include "render_state.h"
#include "geometry_element.h"
#include "image_file.h"

#include <cstring>
#include <fstream>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace yurba::svg
{

	bool addFontFaceFromFile(const std::string& family, bool bold, bool italic, const std::string& filename)
	{
		return fontFaceCache()->addFontFace(family, bold, italic, FontFace::fromFile(filename));
	}

	bool addFontFaceFromData(const std::string& family, bool bold, bool italic, const void* data, size_t length, DestroyFunc destroy,
	                         void* closure)
	{
		return fontFaceCache()->addFontFace(family, bold, italic, FontFace::fromData(data, length, destroy, closure));
	}

	Bitmap::Bitmap(int width, int height)
	{
		if(width < 1 || height < 1) return;

		m_width = width;
		m_height = height;
		m_pixels = std::make_shared<uint8_t[]>(static_cast<size_t>(width) * 4 * height);
	}

	bool Bitmap::writeToPng(const std::string& filename) const
	{
		return !isNull() && writePng(*this, filename);
	}

	Box::Box(float x, float y, float w, float h) : x(x), y(y), w(w), h(h)
	{
	}

	Box::Box(const Rect& rect) : x(rect.x), y(rect.y), w(rect.w), h(rect.h)
	{
	}

	Box& Box::transform(const Matrix& matrix)
	{
		*this = transformed(matrix);
		return *this;
	}

	Box Box::transformed(const Matrix& matrix) const
	{
		return Transform(matrix).mapRect(*this);
	}

	Matrix::Matrix(float a, float b, float c, float d, float e, float f) : a(a), b(b), c(c), d(d), e(e), f(f)
	{
	}

	Matrix::Matrix(const Transform& transform) : Matrix(transform.a, transform.b, transform.c, transform.d, transform.e, transform.f)
	{
	}

	Matrix Matrix::operator*(const Matrix& matrix) const
	{
		return Transform(*this) * Transform(matrix);
	}

	Matrix& Matrix::operator*=(const Matrix& matrix)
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

	Node::Node(SVGNode* node) : m_node(node)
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
		if(m_node && m_node->isTextNode()) return static_cast<SVGTextNode*>(m_node);
		return TextNode();
	}

	Element Node::toElement() const
	{
		if(m_node && m_node->isElement()) return static_cast<SVGElement*>(m_node);
		return Element();
	}

	Element Node::parentElement() const
	{
		if(m_node) return m_node->parentElement();
		return Element();
	}

	TextNode::TextNode(SVGTextNode* text) : Node(text)
	{
	}

	const std::string& TextNode::data() const
	{
		if(m_node) return text()->data();
		return emptyString;
	}

	void TextNode::setData(const std::string& data)
	{
		if(m_node)
		{
			text()->setData(data);
		}
	}

	SVGTextNode* TextNode::text() const
	{
		return static_cast<SVGTextNode*>(m_node);
	}

	Element::Element(SVGElement* element) : Node(element)
	{
	}

	bool Element::hasAttribute(const std::string& name) const
	{
		if(m_node) return element()->hasAttribute(name);
		return false;
	}

	const std::string& Element::getAttribute(const std::string& name) const
	{
		if(m_node) return element()->getAttribute(name);
		return emptyString;
	}

	void Element::setAttribute(const std::string& name, const std::string& value)
	{
		if(m_node)
		{
			element()->setAttribute(name, value);
		}
	}

	Matrix Element::getLocalMatrix() const
	{
		if(m_node) return element(true)->localTransform();
		return Matrix();
	}

	Matrix Element::getGlobalMatrix() const
	{
		if(m_node == nullptr) return Matrix();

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
		if(m_node) return element(true)->fillBoundingBox();
		return Box();
	}

	void Element::setSourceOffset(int offset)
	{
		if(m_node) element()->setSourceOffset(offset);
	}

	void Element::setSkipped(bool skipped)
	{
		if(m_node) element()->setSkipped(skipped);
	}

	bool Element::foreignObjectBox(Box& box) const
	{
		if(m_node == nullptr || element()->id() != ElementID::ForeignObject) return false;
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
		if(m_node == nullptr) return false;

		auto target = element(true);
		auto clipper = target->clipper();
		if(clipper == nullptr) return false;

		auto clipTransform = clipper->localTransform();
		if(clipper->clipPathUnits().value() == Units::ObjectBoundingBox)
		{
			auto bbox = target->fillBoundingBox();
			clipTransform.translate(bbox.x, bbox.y);
			clipTransform.scale(bbox.w, bbox.h);
		}

		const Transform outer(toTarget);
		for(const auto& child : clipper->children())
		{
			auto shape = toSVGElement(child);
			if(shape == nullptr || shape->isDisplayNone()) continue;

			Transform shapeTransform(clipTransform);
			if(!shape->isGeometryElement())
			{
				if(shape->id() != ElementID::Use) continue;
				shapeTransform.multiply(shape->localTransform());
				shape = toSVGElement(shape->firstChild());
				if(shape == nullptr || !shape->isGeometryElement()) continue;
			}

			auto geometry = static_cast<const SVGGeometryElement*>(shape);
			if(!geometry->isRenderable()) continue;

			evenodd = geometry->clip_rule() == FillRule::EvenOdd;
			const auto transform = shapeTransform * geometry->localTransform();

			std::array<Point, 3> points;
			for(PathIterator it(geometry->path()); !it.isDone(); it.next())
			{
				static constexpr const char* names[] = {"M ", "L ", "C ", "Z "};
				static constexpr int counts[] = {1, 1, 3, 0};
				const auto command = static_cast<size_t>(it.currentSegment(points));
				data += names[command];
				for(int i = 0; i < counts[command]; ++i)
				{
					const Point point = outer.mapPoint(transform.mapPoint(points[i]));
					appendPathNumber(data, point.x);
					appendPathNumber(data, point.y);
				}
			}

			// only the first shape of a multi-shape clip
			return true;
		}

		return true;
	}

	bool Element::rendered() const
	{
		if(m_node == nullptr) return false;
		for(const SVGElement* e = element(true); e; e = e->parentElement())
		{
			if(e->isHiddenElement()) return false;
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
		if(m_node == nullptr) return Filter::None;

		auto filter = element(true)->filter();
		if(filter == nullptr) return Filter::None;

		const SVGElement* blur = nullptr;
		for(const auto& child : filter->children())
		{
			auto step = toSVGElement(child);
			if(step == nullptr) continue;
			if(blur || step->id() != ElementID::FeGaussianBlur) return Filter::Other;
			blur = step;
		}

		if(blur == nullptr) return Filter::Other;

		const auto& input = blur->getAttribute(PropertyID::In);
		if(!input.empty() && input != "SourceGraphic") return Filter::Other;

		const auto& text = blur->getAttribute(PropertyID::StdDeviation);
		const char* p = text.c_str();
		char* end = nullptr;
		x = std::strtof(p, &end);
		if(end == p) x = 0.f;

		while(end && (*end == ' ' || *end == ','))
			++end;

		const char* q = end;
		y = q ? std::strtof(q, &end) : 0.f;
		if(end == q) y = x;

		if(x < 0.f || y < 0.f) return Filter::Other;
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
		if(m_node) return element(true)->paintBoundingBox();
		return Box();
	}

	NodeList Element::children() const
	{
		if(m_node == nullptr) return NodeList();

		NodeList children;
		for(const auto& child : element()->children())
			children.push_back(child.get());

		return children;
	}

	SVGElement* Element::element(bool layoutIfNeeded) const
	{
		auto element = static_cast<SVGElement*>(m_node);
		if(element && layoutIfNeeded) element->rootElement()->layoutIfNeeded();
		return element;
	}

	std::unique_ptr<Document> Document::loadFromFile(const std::string& filename)
	{
		std::ifstream fs;
		fs.open(filename);
		if(!fs.is_open()) return nullptr;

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
		if(!document->parse(data, length)) return nullptr;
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

	std::shared_ptr<const record::List> Document::record() const
	{
		auto root = rootElement(true);
		const auto canvas = std::make_shared<Canvas>(Rect(0, 0, root->intrinsicWidth(), root->intrinsicHeight()));
		SVGRenderState state(nullptr, nullptr, Matrix(), SVGRenderMode::Painting, canvas);
		root->render(state);
		return canvas->takeRecord();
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
		if(layoutIfNeeded) m_rootElement->layoutIfNeeded();
		return m_rootElement.get();
	}

	Document::Document(Document&&) = default;
	Document& Document::operator=(Document&&) = default;

	Document::Document() = default;
	Document::~Document() = default;

} // namespace yurba::svg
