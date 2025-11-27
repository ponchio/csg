#pragma once

#include "camera.h"
#include "ray.h"

class Turntable {
public:
	Turntable() = default;

	void attach(Camera *cam);
	void setTarget(const Vec3 &point);
	void setDistance(float dist);
	void setAzimuth(float degrees);
	void rotateAzimuth(float degrees);
	void rotateElevation(float degrees);
	void setElevation(float degrees);
	void zoom(float factor);
	void setUpAxis(Camera::UpAxis axis);

private:
	Camera *camera = nullptr;
	Vec3 target {0.0f, 0.0f, 0.0f};
	float distance = 5.0f;
	float azimuth = 0.0f;
	float elevation = 20.0f;
	Camera::UpAxis upAxis = Camera::UpAxis::Y;

	void updateCamera();
	static float clampElevation(float degrees);
};
