#pragma once

#include "renderer.h"

class SpanRenderer : public Renderer {
public:
	SpanRenderer();
	SpanRenderer(const Camera &camera, const Scene &scene);
	SpanRenderer(const SpanRenderer &) = default;
	SpanRenderer &operator=(const SpanRenderer &) = default;

	std::unique_ptr<Renderer> clone() const override;

protected:
	bool traceRay(const Ray &ray, HitInfo &hit) const override;

private:
	struct SpanList {
		std::vector<Span> spans;

		void clear() { spans.clear(); }
		bool empty() const { return spans.empty(); }
		void add(const Span &span) { if (span.valid()) spans.push_back(span); }
	};

	struct SpanEvent {
		float t;
		bool entering;
		const Span *span;
		bool fromFirst;
	};

	SpanList evaluateNode(int nodeIndex, const Ray &ray) const;
	SpanList intersectPrimitive(const Primitive &primitive, const Ray &ray) const;
	SpanList combine(const SpanList &lhs, const SpanList &rhs, NodeType op) const;
	static Vec3 transformNormal(const Eigen::Matrix4f &matrix, const Vec3 &normal);
	static Span intersectUnitCube(const Ray &ray);
	static Span intersectUnitCylinder(const Ray &ray);
};
