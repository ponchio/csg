#include "csgparser.h"

#include "scene.h"

#include <QFile>
#include <QIODevice>
#include <QJSEngine>
#include <QJSValue>
#include <QObject>
#include <QRegularExpression>
#include <QString>

#include <Eigen/LU>

#include <stdexcept>
#include <utility>
#include <vector>

namespace {

QString sanitizeSource(const QString &source)
{
	static const QRegularExpression assignmentPattern(QStringLiteral("([A-Za-z_\\$][A-Za-z0-9_\\$]*)\\s*=(?!=)"));
	QString sanitized = source;
	sanitized.replace(assignmentPattern, QString());
	return sanitized;
}

QString instrumentSource(const QString &source)
{
	QString result;
	result.reserve(source.size() * 2);
	bool inString = false;
	QChar stringDelimiter;
	bool escape = false;
	for (int i = 0; i < source.size(); ++i)
	{
		const QChar ch = source.at(i);
		if (!inString && ch == QChar('{'))
		{
			result.append(QChar('\n'));
		}
		result.append(ch);
		if (inString)
		{
			if (escape)
			{
				escape = false;
				continue;
			}
			if (ch == QChar('\\'))
			{
				escape = true;
				continue;
			}
			if (ch == stringDelimiter)
			{
				inString = false;
			}
			continue;
		}
		if (ch == QChar('\"') || ch == QChar('\''))
		{
			inString = true;
			stringDelimiter = ch;
			continue;
		}
		if (ch == QChar('{'))
		{
			result.append(QStringLiteral("\n__enterBlock();\n"));
		}
		else if (ch == QChar('}'))
		{
			result.append(QStringLiteral("\n__leaveBlock();\n"));
		}
	}
	return result;
}

QString jsPrelude()
{
	static const char kPrelude[] = R"JS(
var __state = createInitialState();
var __stateStack = [];
var __blockInfoStack = [];
var __pendingEnter = null;

function createInitialState() {
	return {
		transform: identityMatrix(),
		color: [1.0, 1.0, 1.0, 1.0]
	};
}

function cloneState(state) {
	return {
		transform: copyMatrix(state.transform),
		color: state.color.slice(0)
	};
}

function identityMatrix() {
	return [
		[1, 0, 0, 0],
		[0, 1, 0, 0],
		[0, 0, 1, 0],
		[0, 0, 0, 1]
	];
}

function copyMatrix(matrix) {
	return [
		matrix[0].slice(0),
		matrix[1].slice(0),
		matrix[2].slice(0),
		matrix[3].slice(0)
	];
}

function multiplyMatrix(a, b) {
	var result = identityMatrix();
	for (var r = 0; r < 4; ++r) {
		for (var c = 0; c < 4; ++c) {
			var sum = 0;
			for (var k = 0; k < 4; ++k) {
				sum += a[r][k] * b[k][c];
			}
			result[r][c] = sum;
		}
	}
	return result;
}

function scaleMatrix(sx, sy, sz) {
	return [
		[sx, 0, 0, 0],
		[0, sy, 0, 0],
		[0, 0, sz, 0],
		[0, 0, 0, 1]
	];
}

function cubeMatrix(size, center) {
	var sx = size.length > 0 ? size[0] : 1;
	var sy = size.length > 1 ? size[1] : sx;
	var sz = size.length > 2 ? size[2] : sx;
	var tx = center ? -0.5 * sx : 0;
	var ty = center ? -0.5 * sy : 0;
	var tz = center ? -0.5 * sz : 0;
	return [
		[sx, 0, 0, tx],
		[0, sy, 0, ty],
		[0, 0, sz, tz],
		[0, 0, 0, 1]
	];
}

function cylinderMatrix(h, radius, center) {
	var tz = center ? -0.5 * h : 0;
	return [
		[radius, 0, 0, 0],
		[0, radius, 0, 0],
		[0, 0, h, tz],
		[0, 0, 0, 1]
	];
}

function normalizeColor(value) {
	if (!value || !Array.isArray(value)) {
		return [1.0, 1.0, 1.0, 1.0];
	}
	var r = value.length > 0 ? value[0] : 1.0;
	var g = value.length > 1 ? value[1] : r;
	var b = value.length > 2 ? value[2] : g;
	var a = value.length > 3 ? value[3] : 1.0;
	return [r, g, b, a];
}

function setPending(kind, data) {
	__pendingEnter = { kind: kind, data: data };
}

function group() { setPending("group"); }
function union() { setPending("union"); }
function difference() { setPending("difference"); }
function intersection() { setPending("intersection"); }
function multmatrix(matrix) { setPending("matrix", matrix); }
function color(value) { setPending("color", normalizeColor(value)); }

function __enterBlock() {
	__stateStack.push(__state);
	__state = cloneState(__state);
	var entry = __pendingEnter;
	__pendingEnter = null;
	var opened = false;
	var kind = entry ? entry.kind : "group";
	if (kind === "union" || kind === "difference" || kind === "intersection" || kind === "group") {
		builder.beginNode(kind);
		opened = true;
	} else if (kind === "matrix") {
		__state.transform = multiplyMatrix(__state.transform, entry.data);
	} else if (kind === "color") {
		__state.color = entry.data.slice(0);
	}
	__blockInfoStack.push({ opened: opened });
}

function __leaveBlock() {
	var frame = __blockInfoStack.pop();
	if (frame && frame.opened) {
		builder.endNode();
	}
	__state = __stateStack.pop() || __state;
}

function sphere() {
	var numbers = [];
	for (var i = 0; i < arguments.length; ++i) {
		var value = arguments[i];
		if (typeof value === "number") {
			numbers.push(value);
		}
	}
	var radius = numbers.length > 0 ? numbers[numbers.length - 1] : 1.0;
	var local = scaleMatrix(radius, radius, radius);
	var matrix = multiplyMatrix(__state.transform, local);
	builder.addPrimitive("sphere", matrix, __state.color);
}

function cube() {
	var size = [1, 1, 1];
	var center = false;
	for (var i = 0; i < arguments.length; ++i) {
		var value = arguments[i];
		if (Array.isArray(value)) {
			size = value;
		} else if (typeof value === "boolean") {
			center = value;
		}
	}
	var local = cubeMatrix(size, center);
	var matrix = multiplyMatrix(__state.transform, local);
	builder.addPrimitive("cube", matrix, __state.color);
}

function cylinder() {
	var numbers = [];
	var center = false;
	for (var i = 0; i < arguments.length; ++i) {
		var value = arguments[i];
		if (typeof value === "number") {
			numbers.push(value);
		} else if (typeof value === "boolean") {
			center = value;
		}
	}
	var r2 = numbers.length > 0 ? numbers[numbers.length - 1] : 1.0;
	var r1 = numbers.length > 1 ? numbers[numbers.length - 2] : r2;
	var h = numbers.length > 2 ? numbers[numbers.length - 3] : 1.0;
	var radius = (r1 + r2) * 0.5;
	var local = cylinderMatrix(h, radius, center);
	var matrix = multiplyMatrix(__state.transform, local);
	builder.addPrimitive("cylinder", matrix, __state.color);
}

)JS";
	return QString::fromUtf8(kPrelude);
}

QString buildScript(const QString &source)
{
	QString script = jsPrelude();
	script += instrumentSource(sanitizeSource(source));
	script += QStringLiteral("\n__pendingEnter = null;\n");
	return script;
}

struct Frame
{
	NodeType type = NodeType::Union;
	std::vector<int> children;
};

Eigen::Matrix4f invertOrThrow(const Eigen::Matrix4f &matrix)
{
	Eigen::FullPivLU<Eigen::Matrix4f> lu(matrix);
	if (!lu.isInvertible())
	{
		throw std::runtime_error("CSG parser: non-invertible transform matrix");
	}
	return lu.inverse();
}

class SceneAssembler
{
public:
	SceneAssembler()
	{
		Frame root;
		root.type = NodeType::Union;
		stack.push_back(root);
	}

	void beginNode(NodeType type)
	{
		Frame frame;
		frame.type = type;
		stack.push_back(frame);
	}

	void endNode()
	{
		if (stack.size() <= 1)
		{
			return;
		}
		Frame frame = stack.back();
		stack.pop_back();
		const int nodeIndex = reduceFrame(frame);
		if (nodeIndex >= 0)
		{
			stack.back().children.push_back(nodeIndex);
		}
	}

	void addPrimitive(PrimitiveType type, const Eigen::Matrix4f &matrix, const Eigen::Vector4f &color)
	{
		Primitive primitive;
		primitive.type = type;
		primitive.transform = matrix;
		primitive.inverseTransform = invertOrThrow(matrix);
		primitive.color = color;
		primitive.nodeId = -1;
		const int primitiveIndex = static_cast<int>(scene.primitives.size());
		scene.primitives.push_back(primitive);

		Node node;
		node.type = NodeType::Primitive;
		node.primitive = primitiveIndex;
		node.children = {-1, -1};
		node.parent = -1;
		const int nodeIndex = static_cast<int>(scene.nodes.size());
		scene.nodes.push_back(node);
		scene.primitives.back().nodeId = nodeIndex;
		if (!stack.empty())
		{
			stack.back().children.push_back(nodeIndex);
		}
	}

	Scene buildScene()
	{
		while (stack.size() > 1)
		{
			endNode();
		}
		int rootIndex = -1;
		if (!stack.empty())
		{
			Frame frame = stack.back();
			stack.clear();
			rootIndex = reduceFrame(frame);
		}
		scene.root = rootIndex;
		if (rootIndex >= 0 && rootIndex < static_cast<int>(scene.nodes.size()))
		{
			scene.nodes[rootIndex].parent = -1;
		}
		return std::move(scene);
	}

private:
	int createOpNode(NodeType type, int left, int right)
	{
		if (left < 0)
		{
			return right;
		}
		if (right < 0)
		{
			return left;
		}
		Node node;
		node.type = type;
		node.primitive = -1;
		node.children = {left, right};
		node.parent = -1;
		const int index = static_cast<int>(scene.nodes.size());
		scene.nodes.push_back(node);
		if (left >= 0 && left < static_cast<int>(scene.nodes.size()))
		{
			scene.nodes[left].parent = index;
		}
		if (right >= 0 && right < static_cast<int>(scene.nodes.size()))
		{
			scene.nodes[right].parent = index;
		}
		return index;
	}

	int reduceFrame(const Frame &frame)
	{
		std::vector<int> children;
		children.reserve(frame.children.size());
		for (int index : frame.children)
		{
			if (index >= 0)
			{
				children.push_back(index);
			}
		}
		if (children.empty())
		{
			return -1;
		}
		if (frame.type == NodeType::Union || frame.type == NodeType::Intersection)
		{
			const NodeType opType = frame.type;
			int current = children[0];
			for (size_t i = 1; i < children.size(); ++i)
			{
				current = createOpNode(opType, current, children[i]);
			}
			return current;
		}
		if (frame.type == NodeType::Difference)
		{
			int current = children[0];
			for (size_t i = 1; i < children.size(); ++i)
			{
				current = createOpNode(NodeType::Difference, current, children[i]);
			}
			return current;
		}
		return children.front();
	}

	Scene scene;
	std::vector<Frame> stack;
};

NodeType nodeTypeFromString(const QString &name)
{
	const QString lower = name.toLower();
	if (lower == QStringLiteral("difference"))
	{
		return NodeType::Difference;
	}
	if (lower == QStringLiteral("intersection"))
	{
		return NodeType::Intersection;
	}
	return NodeType::Union;
}

PrimitiveType primitiveTypeFromString(const QString &name)
{
	const QString lower = name.toLower();
	if (lower == QStringLiteral("cube"))
	{
		return PrimitiveType::Cube;
	}
	if (lower == QStringLiteral("cylinder"))
	{
		return PrimitiveType::Cylinder;
	}
	return PrimitiveType::Sphere;
}

Eigen::Matrix4f matrixFromJsValue(const QJSValue &value)
{
	Eigen::Matrix4f matrix = Eigen::Matrix4f::Identity();
	if (!value.isArray())
	{
		throw std::runtime_error("CSG parser: transform must be a 4x4 array");
	}
	for (int r = 0; r < 4; ++r)
	{
		const QJSValue row = value.property(r);
		if (!row.isArray())
		{
			throw std::runtime_error("CSG parser: transform rows must be arrays");
		}
		for (int c = 0; c < 4; ++c)
		{
			const QJSValue cell = row.property(c);
			if (!cell.isNumber())
			{
				throw std::runtime_error("CSG parser: transform entries must be numeric");
			}
			matrix(r, c) = static_cast<float>(cell.toNumber());
		}
	}
	return matrix;
}

Eigen::Vector4f colorFromJsValue(const QJSValue &value)
{
	Eigen::Vector4f color {1.0f, 1.0f, 1.0f, 1.0f};
	if (!value.isArray())
	{
		return color;
	}
	for (int i = 0; i < 4; ++i)
	{
		const QJSValue component = value.property(i);
		if (!component.isNumber())
		{
			break;
		}
		color[i] = static_cast<float>(component.toNumber());
	}
	return color;
}

class JsSceneBridge : public QObject
{
	Q_OBJECT

public:
	explicit JsSceneBridge(QObject *parent = nullptr)
		: QObject(parent)
	{
	}

	Q_INVOKABLE void beginNode(const QString &typeName)
	{
		assembler.beginNode(nodeTypeFromString(typeName));
	}

	Q_INVOKABLE void endNode()
	{
		assembler.endNode();
	}

	Q_INVOKABLE void addPrimitive(const QString &typeName, const QJSValue &matrixValue, const QJSValue &colorValue)
	{
		const PrimitiveType primitiveType = primitiveTypeFromString(typeName);
		const Eigen::Matrix4f matrix = matrixFromJsValue(matrixValue);
		const Eigen::Vector4f color = colorFromJsValue(colorValue);
		assembler.addPrimitive(primitiveType, matrix, color);
	}

	Scene buildScene()
	{
		return assembler.buildScene();
	}

private:
	SceneAssembler assembler;
};

} // namespace

CsgParser::CsgParser() = default;

Scene CsgParser::parseFile(const QString &filePath) const
{
	QFile file(filePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		throw std::runtime_error(QStringLiteral("CSG parser: unable to open file: %1").arg(file.errorString()).toStdString());
	}
	const QString source = QString::fromUtf8(file.readAll());
	file.close();
	return parseInternal(source, filePath);
}

Scene CsgParser::parseSource(const QString &csgSource, const QString &originLabel) const
{
	if (csgSource.trimmed().isEmpty())
	{
		throw std::runtime_error("CSG parser: source is empty");
	}
	return parseInternal(csgSource, originLabel);
}

Scene CsgParser::parseInternal(const QString &csgSource, const QString &originLabel) const
{
	QJSEngine engine;
	JsSceneBridge bridge;
	engine.globalObject().setProperty(QStringLiteral("builder"), engine.newQObject(&bridge));
	const QString script = buildScript(csgSource);
	const QJSValue result = engine.evaluate(script, originLabel);
	if (result.isError())
	{
		const QString message = QStringLiteral("CSG parser: failed at line %1: %2")
			.arg(result.property(QStringLiteral("lineNumber")).toInt())
			.arg(result.toString());
		throw std::runtime_error(message.toStdString());
	}
	return bridge.buildScene();
}

#include "csgparser.moc"
