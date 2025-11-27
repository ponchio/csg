#include "spanrenderer.h"

#include <algorithm>
#include <cmath>
#include <limits>

SpanRenderer::SpanRenderer() = default;

SpanRenderer::SpanRenderer(const Camera &cameraRef, const Scene &sceneRef)
	: Renderer(cameraRef, sceneRef)
{
}

std::unique_ptr<Renderer> SpanRenderer::clone() const
{
	return std::make_unique<SpanRenderer>(*this);
}

bool SpanRenderer::traceRay(const Ray &ray, HitInfo &hit) const
{
	if (scene.root < 0)
	{
		return false;
	}

	SpanList spans = evaluateNode(scene.root, ray);
	if (spans.empty())
	{
		return false;
	}

	const Span *closest = nullptr;
	for (const Span &candidate : spans.spans)
	{
		if (candidate.t[0] < 0.0f)
		{
			continue;
		}
		if (!closest || candidate.t[0] < closest->t[0])
		{
			closest = &candidate;
		}
	}

	if (!closest)
	{
		return false;
	}

	hit.distance = closest->t[0];
	hit.normal = closest->n[0].normalized();
	hit.color = closest->color;
	return true;
}

SpanRenderer::SpanList SpanRenderer::evaluateNode(int nodeIndex, const Ray &ray) const
{
	SpanList result;
	if (nodeIndex < 0 || nodeIndex >= static_cast<int>(scene.nodes.size()))
	{
		return result;
	}

	const Node &node = scene.nodes[nodeIndex];
	if (node.type == NodeType::Primitive)
	{
		if (node.primitive >= 0 && node.primitive < static_cast<int>(scene.primitives.size()))
		{
			return intersectPrimitive(scene.primitives[node.primitive], ray);
		}
		return result;
	}

	SpanList lhs = evaluateNode(node.children[0], ray);
	SpanList rhs = evaluateNode(node.children[1], ray);
	return combine(lhs, rhs, node.type);
}

SpanRenderer::SpanList SpanRenderer::intersectPrimitive(const Primitive &primitive, const Ray &ray) const
{
	SpanList list;

	const Eigen::Matrix4f &inverse = primitive.inverseTransform;
	Eigen::Vector4f origin4(ray.origin.x(), ray.origin.y(), ray.origin.z(), 1.0f);
	Eigen::Vector4f localOrigin4 = inverse * origin4;
	Eigen::Vector3f localOrigin = localOrigin4.head<3>();
	Eigen::Vector3f localDir = (inverse.block<3, 3>(0, 0) * ray.direction).normalized();

	Ray localRay(localOrigin, localDir);
	Span span;
	switch (primitive.type)
	{
		case PrimitiveType::Sphere:
			span = Ray::intersection(localRay);
			break;
		case PrimitiveType::Cube:
			span = intersectUnitCube(localRay);
			break;
		case PrimitiveType::Cylinder:
			span = intersectUnitCylinder(localRay);
			break;
		default:
			return list;
	}

	if (!span.valid())
	{
		return list;
	}

	Eigen::Vector3f entryLocal = localRay.at(span.t[0]);
	Eigen::Vector3f exitLocal = localRay.at(span.t[1]);
	Eigen::Vector4f entryWorld4 = primitive.transform * Eigen::Vector4f(entryLocal.x(), entryLocal.y(), entryLocal.z(), 1.0f);
	Eigen::Vector4f exitWorld4 = primitive.transform * Eigen::Vector4f(exitLocal.x(), exitLocal.y(), exitLocal.z(), 1.0f);
	Eigen::Vector3f entryWorld = entryWorld4.head<3>();
	Eigen::Vector3f exitWorld = exitWorld4.head<3>();

	const Vec3 deltaEntry = entryWorld - ray.origin;
	const Vec3 deltaExit = exitWorld - ray.origin;
	span.t[0] = deltaEntry.dot(ray.direction);
	span.t[1] = deltaExit.dot(ray.direction);
	span.n[0] = transformNormal(primitive.transform, span.n[0]);
	span.n[1] = transformNormal(primitive.transform, span.n[1]);
	span.color = primitive.color;

	list.add(span);
	return list;
}

SpanRenderer::SpanList SpanRenderer::combine(const SpanList &lhs, const SpanList &rhs, NodeType op) const
{
	SpanList result;
	if (op == NodeType::Primitive)
	{
		return lhs;
	}

	std::vector<SpanEvent> events;
	auto appendEvents = [&events](const SpanList &list, bool fromFirst) {
		for (const Span &span : list.spans)
		{
			events.push_back(SpanEvent {span.t[0], true, &span, fromFirst});
			events.push_back(SpanEvent {span.t[1], false, &span, fromFirst});
		}
	};

	appendEvents(lhs, true);
	appendEvents(rhs, false);

	if (events.empty())
	{
		return result;
	}

	std::sort(events.begin(), events.end(), [](const SpanEvent &a, const SpanEvent &b) {
		if (a.t == b.t)
		{
			if (a.entering != b.entering)
			{
				return a.entering && !b.entering;
			}
			if (a.fromFirst != b.fromFirst)
			{
				return a.fromFirst && !b.fromFirst;
			}
		}
		return a.t < b.t;
	});

	bool inA = false;
	bool inB = false;
	bool active = false;
	Span current;
	auto evaluateState = [&](bool activeA, bool activeB) {
		switch (op)
		{
			case NodeType::Union: return activeA || activeB;
			case NodeType::Intersection: return activeA && activeB;
			case NodeType::Difference: return activeA && !activeB;
			default: return false;
		}
	};

	bool state = evaluateState(inA, inB);
	for (const SpanEvent &event : events)
	{
		if (event.entering)
		{
			if (event.fromFirst)
			{
				inA = true;
			}
			else
			{
				inB = true;
			}
		}
		else
		{
			if (event.fromFirst)
			{
				inA = false;
			}
			else
			{
				inB = false;
			}
		}

		bool newState = evaluateState(inA, inB);
		if (state == newState)
		{
			continue;
		}

		Vec3 normal = event.entering ? event.span->n[0] : event.span->n[1];
		if (op == NodeType::Difference && !event.fromFirst)
		{
			normal = -normal;
		}
		Eigen::Vector4f color = event.span->color;

		if (newState)
		{
			current.t[0] = event.t;
			current.n[0] = normal;
			current.color = color;
			active = true;
		}
		else if (active)
		{
			current.t[1] = event.t;
			current.n[1] = normal;
			result.add(current);
			active = false;
		}

		state = newState;
	}

	return result;
}

Vec3 SpanRenderer::transformNormal(const Eigen::Matrix4f &matrix, const Vec3 &normal)
{
	Eigen::Matrix3f upper = matrix.block<3, 3>(0, 0);
	Eigen::Matrix3f invTrans = upper.inverse().transpose();
	Vec3 world = invTrans * normal;
	return world.normalized();
}

Span SpanRenderer::intersectUnitCube(const Ray &ray)
{
	Span span;
	float tMin = -std::numeric_limits<float>::infinity();
	float tMax = std::numeric_limits<float>::infinity();
	Vec3 normalMin {0.0f, 0.0f, 0.0f};
	Vec3 normalMax {0.0f, 0.0f, 0.0f};

	for (int axis = 0; axis < 3; ++axis)
	{
		const float origin = ray.origin[axis];
		const float direction = ray.direction[axis];
		const float minBound = 0.0f;
		const float maxBound = 1.0f;

		if (std::abs(direction) < 1e-6f)
		{
			if (origin < minBound || origin > maxBound)
			{
				return Span {};
			}
			continue;
		}

		float t0 = (minBound - origin) / direction;
		float t1 = (maxBound - origin) / direction;
		Vec3 n0 {0.0f, 0.0f, 0.0f};
		Vec3 n1 {0.0f, 0.0f, 0.0f};
		n0[axis] = -1.0f;
		n1[axis] = 1.0f;
		if (t0 > t1)
		{
			std::swap(t0, t1);
			std::swap(n0, n1);
		}

		if (t0 > tMin)
		{
			tMin = t0;
			normalMin = n0;
		}
		if (t1 < tMax)
		{
			tMax = t1;
			normalMax = n1;
		}
		if (tMin > tMax)
		{
			return Span {};
		}
	}

	span.t[0] = tMin;
	span.t[1] = tMax;
	span.n[0] = normalMin;
	span.n[1] = normalMax;
	return span;
}

Span SpanRenderer::intersectUnitCylinder(const Ray &ray)
{
	Span span;
	const float eps = 1e-6f;
	const float a = ray.direction.x() * ray.direction.x() + ray.direction.y() * ray.direction.y();
	const float b = 2.0f * (ray.origin.x() * ray.direction.x() + ray.origin.y() * ray.direction.y());
	const float c = ray.origin.x() * ray.origin.x() + ray.origin.y() * ray.origin.y() - 1.0f;

	float tSideMin = -std::numeric_limits<float>::infinity();
	float tSideMax = std::numeric_limits<float>::infinity();

	if (std::abs(a) < eps)
	{
		if (c > 0.0f)
		{
			return Span {};
		}
	}
	else
	{
		const float discriminant = b * b - 4.0f * a * c;
		if (discriminant < 0.0f)
		{
			return Span {};
		}
		const float sqrtDisc = std::sqrt(discriminant);
		float t0 = (-b - sqrtDisc) / (2.0f * a);
		float t1 = (-b + sqrtDisc) / (2.0f * a);
		if (t0 > t1)
		{
			std::swap(t0, t1);
		}
		tSideMin = t0;
		tSideMax = t1;
	}

	float tzMin = -std::numeric_limits<float>::infinity();
	float tzMax = std::numeric_limits<float>::infinity();
	if (std::abs(ray.direction.z()) < eps)
	{
		if (ray.origin.z() < 0.0f || ray.origin.z() > 1.0f)
		{
			return Span {};
		}
	}
	else
	{
		float t0 = (0.0f - ray.origin.z()) / ray.direction.z();
		float t1 = (1.0f - ray.origin.z()) / ray.direction.z();
		if (t0 > t1)
		{
			std::swap(t0, t1);
		}
		tzMin = t0;
		tzMax = t1;
	}

	const float tEnter = std::max(tSideMin, tzMin);
	const float tExit = std::min(tSideMax, tzMax);
	if (tEnter > tExit)
	{
		return Span {};
	}

	const Vec3 entryPoint = ray.at(tEnter);
	const Vec3 exitPoint = ray.at(tExit);
	const auto sideNormal = [](const Vec3 &p) {
		Vec3 n {p.x(), p.y(), 0.0f};
		if (n.squaredNorm() < 1e-6f)
		{
			return Vec3 {0.0f, 0.0f, 0.0f};
		}
		return n.normalized();
	};
	const auto capNormal = [](float z) {
		return Vec3 {0.0f, 0.0f, (z >= 0.5f) ? 1.0f : -1.0f};
	};

	const float tol = 1e-4f;
	const bool entryFromSide = (tSideMin >= tzMin - tol);
	const bool exitFromSide = (tSideMax <= tzMax + tol);

	span.t[0] = tEnter;
	span.t[1] = tExit;
	span.n[0] = entryFromSide ? sideNormal(entryPoint) : capNormal(entryPoint.z());
	span.n[1] = exitFromSide ? sideNormal(exitPoint) : capNormal(exitPoint.z());
	return span;
}
