#pragma once

#include "ray.h"

#include <Eigen/Core>
#include <Eigen/Geometry>
#include <cmath>

class Camera {
public:
	Eigen::Vector3f origin {0.0f, 0.0f, 1.0f};
	Eigen::Matrix4f transform = Eigen::Matrix4f::Identity();
	float fov = 45.0f;
	int width = 640;
	int height = 480;

	Camera() = default;

	Camera(const Eigen::Vector3f &o, const Eigen::Matrix4f &t, float fovDegrees, int w, int h)
		: origin(o), transform(t), fov(fovDegrees), width(w), height(h)
	{
	}

	enum class UpAxis {
		Y,
		Z
	};

	void lookAt(const Eigen::Vector3f &eye, const Eigen::Vector3f &target, UpAxis upAxis)
	{
		origin = eye;
		const Eigen::Vector3f forward = (target - eye).normalized();
		Eigen::Vector3f up = (upAxis == UpAxis::Y) ? Eigen::Vector3f {0.0f, 1.0f, 0.0f} : Eigen::Vector3f {0.0f, 0.0f, 1.0f};
		if (std::abs(forward.dot(up)) > 0.999f)
		{
			up = Eigen::Vector3f {1.0f, 0.0f, 0.0f};
		}
		Eigen::Vector3f right = forward.cross(up).normalized();
		Eigen::Vector3f trueUp = right.cross(forward).normalized();

		transform = Eigen::Matrix4f::Identity();
		transform.block<3, 1>(0, 0) = right;
		transform.block<3, 1>(0, 1) = trueUp;
		transform.block<3, 1>(0, 2) = -forward;
	}

	Ray rayForSample(float sampleX, float sampleY) const
	{
		const float aspect = static_cast<float>(width) / static_cast<float>(height);
		const float fovRad = fov * static_cast<float>(M_PI) / 180.0f;
		const float tanHalfFov = std::tan(fovRad * 0.5f);
		const float u = (sampleX / static_cast<float>(width)) * 2.0f - 1.0f;
		const float v = 1.0f - (sampleY / static_cast<float>(height)) * 2.0f;
		const Eigen::Vector3f localDir {u * aspect * tanHalfFov, v * tanHalfFov, -1.0f};

		const Eigen::Vector3f worldOrigin = origin;
		const Eigen::Vector3f worldDir = transform.block<3, 3>(0, 0) * localDir;
		return Ray(worldOrigin, worldDir.normalized());
	}

	Ray rayForPixel(int x, int y) const
	{
		return rayForSample(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
	}
};
