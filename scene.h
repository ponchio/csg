#pragma once

#include <Eigen/Core>
#include <QJsonObject>
#include <QString>

#include <array>
#include <vector>

enum class PrimitiveType {
	Sphere = 0,
	Cube = 1,
	Cylinder = 2,
};

struct Primitive {
	PrimitiveType type = PrimitiveType::Sphere;
	int nodeId = -1;
	Eigen::Matrix4f transform = Eigen::Matrix4f::Identity();
	Eigen::Matrix4f inverseTransform = Eigen::Matrix4f::Identity();
	Eigen::Vector4f color {0.0f, 0.0f, 0.0f, 1.0f};
};

enum class NodeType {
	Primitive,
	Union,
	Intersection,
	Difference
};

struct Node {
	NodeType type = NodeType::Primitive;
	int primitive = -1;
	std::array<int, 2> children {-1, -1};
	int parent = -1;
};

class Scene {
public:
	static Scene fromJson(const QJsonObject &json);
	static Scene fromFile(const QString &filePath);
	static Scene fromCsgFile(const QString &filePath);
	static Scene fromScadFile(const QString &filePath);

	bool empty() const { return nodes.empty(); }

	std::vector<Primitive> primitives;
	std::vector<Node> nodes;
	int root = -1;
};
