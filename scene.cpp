#include "scene.h"
#include "csgparser.h"

#include <QByteArray>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

#include <algorithm>
#include <stdexcept>

#include <Eigen/LU>


NodeType opFromValue(int value)
{
	switch (value)
	{
		case -1:
			return NodeType::Union;
		case -2:
			return NodeType::Intersection;
		case -3:
			return NodeType::Difference;
		default:
			throw std::runtime_error("Scene: unsupported CSG operator code");
	}
}

Eigen::Matrix4f parseMatrix(const QJsonArray &rows)
{
	if (rows.size() != 4)
	{
		throw std::runtime_error("Scene: primitive matrix must have 4 rows");
	}
	Eigen::Matrix4f matrix = Eigen::Matrix4f::Identity();
	for (int r = 0; r < 4; ++r)
	{
		const auto rowArray = rows.at(r).toArray();
		if (rowArray.size() != 4)
		{
			throw std::runtime_error("Scene: primitive matrix rows must have 4 columns");
		}
		for (int c = 0; c < 4; ++c)
		{
			matrix(r, c) = static_cast<float>(rowArray.at(c).toDouble());
		}
	}
	return matrix;
}

Eigen::Matrix4f invertMatrix(const Eigen::Matrix4f &matrix)
{
	Eigen::FullPivLU<Eigen::Matrix4f> lu(matrix);
	if (!lu.isInvertible())
	{
		throw std::runtime_error("Scene: primitive matrix is not invertible");
	}
	return lu.inverse();
}

Eigen::Vector4f parseColor(const QJsonArray &arr)
{
	if (arr.size() != 4)
	{
		throw std::runtime_error("Scene: primitive color must have 4 components");
	}
	Eigen::Vector4f color;
	for (int i = 0; i < 4; ++i)
	{
		color[i] = static_cast<float>(arr.at(i).toDouble());
	}
	return color;
}

Primitive parsePrimitive(const QJsonObject &object)
{
	Primitive primitive;
	const int typeValue = object.value("type").toInt(-1);
	switch (typeValue)
	{
		case 0:
			primitive.type = PrimitiveType::Sphere;
			break;
		case 1:
			primitive.type = PrimitiveType::Cube;
			break;
		case 2:
			primitive.type = PrimitiveType::Cylinder;
			break;
		default:
			throw std::runtime_error("Scene: primitive type must be 0 (Sphere), 1 (Cube), or 2 (Cylinder)");
	}
	primitive.nodeId = object.value("id_node").toInt(-1);
	primitive.transform = parseMatrix(object.value("matrix").toArray());
	primitive.inverseTransform = invertMatrix(primitive.transform);
	primitive.color = parseColor(object.value("color").toArray());
	return primitive;
}



Scene Scene::fromJson(const QJsonObject &json) {
	Scene scene;

	const auto primitivesArray = json.value("primitives").toArray();
	scene.primitives.reserve(primitivesArray.size());
	for (const auto &value : primitivesArray)
	{
		scene.primitives.push_back(parsePrimitive(value.toObject()));
	}

	const auto nodesArray = json.value("nodes").toArray();
	const auto parentArray = json.value("parent").toArray();
	const auto childrenArray = json.value("children").toArray();

	if (nodesArray.size() != parentArray.size() || nodesArray.size() != childrenArray.size())
	{
		throw std::runtime_error("Scene: nodes/parent/children arrays must match in size");
	}

	scene.nodes.resize(nodesArray.size());
	for (int i = 0; i < nodesArray.size(); ++i)
	{
		Node node;
		const int rawValue = nodesArray.at(i).toInt();
		if (rawValue >= 0)
		{
			if (rawValue < 0 || rawValue >= scene.primitives.size())
			{
				throw std::runtime_error("Scene: primitive reference out of range");
			}
			node.type = NodeType::Primitive;
			node.primitive = rawValue;
		}
		else
		{
			node.type = opFromValue(rawValue);
		}

		node.parent = parentArray.at(i).toInt(-1);

		const auto childValue = childrenArray.at(i);
		if (childValue.isArray())
		{
			const auto childArray = childValue.toArray();
			if (childArray.size() != 2)
			{
				throw std::runtime_error("Scene: internal nodes must have exactly two children");
			}
			node.children[0] = childArray.at(0).toInt(-1);
			node.children[1] = childArray.at(1).toInt(-1);
			for (const int childIndex : node.children)
			{
				if (childIndex >= nodesArray.size())
				{
					throw std::runtime_error("Scene: child index out of range");
				}
			}
		}

		scene.nodes[i] = node;
		if (node.parent < 0)
		{
			if (scene.root >= 0)
			{
				throw std::runtime_error("Scene: multiple roots detected");
			}
			scene.root = i;
		}
	}

	if (!scene.nodes.empty() && scene.root < 0)
	{
		throw std::runtime_error("Scene: missing root node");
	}

	return scene;
}

Scene Scene::fromFile(const QString &filePath)
{
	QFile file(filePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		throw std::runtime_error("Scene: unable to open file");
	}

	const QByteArray payload = file.readAll();
	QJsonParseError error;
	const QJsonDocument document = QJsonDocument::fromJson(payload, &error);
	if (error.error != QJsonParseError::NoError || !document.isObject())
	{
		throw std::runtime_error("Scene: invalid JSON document");
	}

	return Scene::fromJson(document.object());
}

Scene Scene::fromCsgFile(const QString &filePath)
{
	CsgParser parser;
	return parser.parseFile(filePath);
}

Scene Scene::fromScadFile(const QString &filePath)
{
	return Scene::fromCsgFile(filePath);
}
