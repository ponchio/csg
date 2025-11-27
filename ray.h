#pragma once

#include <Eigen/Core>
#include <cmath>

using Vec3 = Eigen::Vector3f;

using Vec4 = Eigen::Vector4f;


struct Span {
	float t[2] {0.0f, -1.0f};
	Vec3 n[2] {Vec3 {0.0f, 0.0f, 0.0f}, Vec3 {0.0f, 0.0f, 0.0f}};
	Eigen::Vector4f color {0.0f, 0.0f, 0.0f, 1.0f};
	bool valid() const { return t[1] > t[0]; }
};

class Ray {
public:
	Vec3 origin {0.0f, 0.0f, 0.0f};
	Vec3 direction {0.0f, 0.0f, 1.0f};

	Ray() = default;
	Ray(const Vec3 &origin, const Vec3 &direction)
		: origin(origin), direction(direction.normalized())	{	}

	Vec3 at(float t) const { return origin + t * direction; }

	static Span intersection(const Ray &ray)
	{
		const float a = ray.direction.dot(ray.direction);
		const float b = 2.0f * ray.origin.dot(ray.direction);
		const float c = ray.origin.dot(ray.origin) - 1.0f;
		const float discriminant = b * b - 4.0f * a * c;
		if (discriminant < 0.0f)
		{
			return {};
		}
		const float sqrtDisc = std::sqrt(discriminant);
		const float invDenom = 0.5f / a;
		float t0 = (-b - sqrtDisc) * invDenom;
		float t1 = (-b + sqrtDisc) * invDenom;
		if (t0 > t1)
		{
			const float tmp = t0;
			t0 = t1;
			t1 = tmp;
		}

		Span span;
		span.t[0] = t0;
		span.t[1] = t1;
		span.n[0] = ray.at(t0).normalized();
		span.n[1] = ray.at(t1).normalized();
		return span;
	}
};
