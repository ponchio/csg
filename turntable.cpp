#include "turntable.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kMinDistance = 0.1f;
constexpr float kMaxElevation = 89.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
}

void Turntable::attach(Camera *cam)
{
	camera = cam;
	updateCamera();
}

void Turntable::setTarget(const Vec3 &point)
{
	target = point;
	updateCamera();
}

void Turntable::setDistance(float dist)
{
	distance = std::max(dist, kMinDistance);
	updateCamera();
}

void Turntable::setAzimuth(float degrees)
{
	azimuth = degrees;
	updateCamera();
}

void Turntable::rotateAzimuth(float degrees)
{
	azimuth += degrees;
	updateCamera();
}

void Turntable::rotateElevation(float degrees)
{
	setElevation(elevation + degrees);
}

void Turntable::setElevation(float degrees)
{
	elevation = clampElevation(degrees);
	updateCamera();
}

void Turntable::zoom(float factor)
{
	if (factor <= 0.0f)
	{
		return;
	}
	distance = std::max(distance * factor, kMinDistance);
	updateCamera();
}

void Turntable::setUpAxis(Camera::UpAxis axis)
{
	upAxis = axis;
	updateCamera();
}

void Turntable::updateCamera()
{
	if (!camera)
	{
		return;
	}

	const float azRad = azimuth * kDegToRad;
	const float elRad = elevation * kDegToRad;

	Vec3 up = (upAxis == Camera::UpAxis::Y) ? Vec3 {0.0f, 1.0f, 0.0f} : Vec3 {0.0f, 0.0f, 1.0f};

	Vec3 offset;
	if (upAxis == Camera::UpAxis::Y)
	{
		offset.x() = distance * std::cos(elRad) * std::cos(azRad);
		offset.y() = distance * std::sin(elRad);
		offset.z() = distance * std::cos(elRad) * std::sin(azRad);
	}
	else
	{
		// Z-up configuration: swap axes accordingly
		offset.x() = distance * std::cos(elRad) * std::cos(azRad);
		offset.z() = distance * std::sin(elRad);
		offset.y() = distance * std::cos(elRad) * std::sin(azRad);
	}

	Vec3 eye = target + offset;
	camera->lookAt(eye, target, upAxis);
}

float Turntable::clampElevation(float degrees)
{
	return std::clamp(degrees, -kMaxElevation, kMaxElevation);
}
