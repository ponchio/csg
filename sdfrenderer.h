#pragma once

#include "renderer.h"

class SdfRenderer : public Renderer {
public:
	SdfRenderer();
	SdfRenderer(const Camera &camera, const Scene &scene);
	SdfRenderer(const SdfRenderer &) = default;
	SdfRenderer &operator=(const SdfRenderer &) = default;

	std::unique_ptr<Renderer> clone() const override;

protected:
	bool traceRay(const Ray &ray, HitInfo &hit) const override;

private:
	struct SdfSample {
		float distance = std::numeric_limits<float>::infinity();
		Eigen::Vector4f color {0.0f, 0.0f, 0.0f, 1.0f};
	};

	SdfSample evaluateNode(int nodeIndex, const Vec3 &point) const;
	SdfSample evaluatePrimitive(const Primitive &primitive, const Vec3 &point) const;
	float sphereSdf(const Vec3 &point) const;
	float cubeSdf(const Vec3 &point) const;
	float cylinderSdf(const Vec3 &point) const;
	Vec3 estimateNormal(const Vec3 &point) const;
};
