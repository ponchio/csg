#include "sdfrenderer.h"

#include <algorithm>
#include <cmath>
#include <limits>

SdfRenderer::SdfRenderer() = default;

SdfRenderer::SdfRenderer(const Camera &cameraRef, const Scene &sceneRef)
	: Renderer(cameraRef, sceneRef)
{
}

std::unique_ptr<Renderer> SdfRenderer::clone() const
{
	return std::make_unique<SdfRenderer>(*this);
}

bool SdfRenderer::traceRay(const Ray &ray, HitInfo &hit) const
{
	if (scene.root < 0)
	{
		return false;
	}

	const float maxDistance = 1000.0f;
	const float epsilon = 0.0005f;
	const int maxSteps = 256;
	float t = 0.0f;

	for (int step = 0; step < maxSteps && t < maxDistance; ++step)
	{
		Vec3 position = ray.origin + ray.direction * t;
		SdfSample sample = evaluateNode(scene.root, position);
		if (!std::isfinite(sample.distance))
		{
			break;
		}
		if (sample.distance < epsilon)
		{
			hit.distance = t;
			hit.color = sample.color;
			hit.normal = estimateNormal(position);
			return true;
		}
		t += std::max(sample.distance, epsilon);
	}

	return false;
}

SdfRenderer::SdfSample SdfRenderer::evaluateNode(int nodeIndex, const Vec3 &point) const
{
	SdfSample sample;
	if (nodeIndex < 0 || nodeIndex >= static_cast<int>(scene.nodes.size()))
	{
		sample.distance = std::numeric_limits<float>::infinity();
		sample.color = background;
		return sample;
	}

	const Node &node = scene.nodes[nodeIndex];
	if (node.type == NodeType::Primitive)
	{
		if (node.primitive >= 0 && node.primitive < static_cast<int>(scene.primitives.size()))
		{
			return evaluatePrimitive(scene.primitives[node.primitive], point);
		}
		sample.distance = std::numeric_limits<float>::infinity();
		return sample;
	}

	SdfSample lhs = evaluateNode(node.children[0], point);
	SdfSample rhs = evaluateNode(node.children[1], point);
	SdfSample combined;

	switch (node.type)
	{
		case NodeType::Union:
			combined = (lhs.distance < rhs.distance) ? lhs : rhs;
			break;
		case NodeType::Intersection:
			combined.distance = std::max(lhs.distance, rhs.distance);
			combined.color = (lhs.distance > rhs.distance) ? lhs.color : rhs.color;
			break;
		case NodeType::Difference:
			combined.distance = std::max(lhs.distance, -rhs.distance);
			combined.color = lhs.distance > -rhs.distance ? lhs.color: rhs.color;
			break;
		default:
			combined = lhs;
			break;
	}

	return combined;
}

SdfRenderer::SdfSample SdfRenderer::evaluatePrimitive(const Primitive &primitive, const Vec3 &point) const
{
	SdfSample sample;
	Eigen::Vector4f point4(point.x(), point.y(), point.z(), 1.0f);
	Eigen::Vector4f local4 = primitive.inverseTransform * point4;
	Vec3 local = local4.head<3>();

	float distance = 0.0f;
	switch (primitive.type)
	{
		case PrimitiveType::Sphere:
			distance = sphereSdf(local);
			break;
		case PrimitiveType::Cube:
			distance = cubeSdf(local);
			break;
		case PrimitiveType::Cylinder:
			distance = cylinderSdf(local);
			break;
		default:
			sample.distance = std::numeric_limits<float>::infinity();
			return sample;
	}

	Eigen::Matrix3f linear = primitive.transform.block<3, 3>(0, 0);
	float sx = linear.col(0).norm();
	float sy = linear.col(1).norm();
	float sz = linear.col(2).norm();
	float scale = std::min({sx, sy, sz});
	if (!std::isfinite(scale) || scale <= 0.0f)
	{
		scale = 1.0f;
	}

	sample.distance = distance * scale;
	sample.color = primitive.color;
	return sample;
}

float SdfRenderer::sphereSdf(const Vec3 &point) const
{
	return point.norm() - 1.0f;
}

float SdfRenderer::cubeSdf(const Vec3 &point) const
{
	const Vec3 centered = point - Vec3::Constant(0.5f);
	const Vec3 halfExtents = Vec3::Constant(0.5f);
	Vec3 d = centered.cwiseAbs() - halfExtents;
	Vec3 dMax = d.cwiseMax(Vec3::Zero());
	float outside = dMax.norm();
	float inside = std::min(std::max(d.x(), std::max(d.y(), d.z())), 0.0f);
	return outside + inside;
}

float SdfRenderer::cylinderSdf(const Vec3 &point) const
{
	Eigen::Vector2f radial(point.x(), point.y());
	float radialLen = radial.norm();
	float centeredZ = point.z() - 0.5f;
	Eigen::Vector2f d(radialLen - 1.0f, std::abs(centeredZ) - 0.5f);
	Eigen::Vector2f dMax(std::max(d.x(), 0.0f), std::max(d.y(), 0.0f));
	float outside = dMax.norm();
	float inside = std::min(std::max(d.x(), d.y()), 0.0f);
	return outside + inside;
}

Vec3 SdfRenderer::estimateNormal(const Vec3 &point) const
{
	const float h = 0.005f;
	if (scene.root < 0)
	{
		return Vec3 {0.0f, 1.0f, 0.0f};
	}

	auto sample = [&](const Vec3 &offset) {
		return evaluateNode(scene.root, point + offset).distance;
	};

	Vec3 normal {
		sample(Vec3 {h, 0.0f, 0.0f}) - sample(Vec3 {-h, 0.0f, 0.0f}),
		sample(Vec3 {0.0f, h, 0.0f}) - sample(Vec3 {0.0f, -h, 0.0f}),
		sample(Vec3 {0.0f, 0.0f, h}) - sample(Vec3 {0.0f, 0.0f, -h})
	};

	if (normal.squaredNorm() < 1e-6f)
	{
		return Vec3 {0.0f, 1.0f, 0.0f};
	}
	return normal.normalized();
}
