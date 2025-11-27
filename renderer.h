#pragma once

#include "camera.h"
#include "scene.h"

#include <QColor>
#include <QImage>
#include <QVector4D>

#include <Eigen/Core>

#include <algorithm>
#include <atomic>
#include <limits>
#include <memory>
#include <vector>

class Renderer {
public:
	struct HitInfo {
		float distance = std::numeric_limits<float>::infinity();
		Vec3 normal {0.0f, 1.0f, 0.0f};
		Eigen::Vector4f color {0.0f, 0.0f, 0.0f, 1.0f};
	};

	Renderer();
	Renderer(const Camera &camera, const Scene &scene);
	Renderer(const Renderer &) = default;
	Renderer &operator=(const Renderer &) = default;
	virtual ~Renderer() = default;

	virtual std::unique_ptr<Renderer> clone() const = 0;

 	bool render(QImage &target, int subsample = 1, std::atomic<bool> *cancel = nullptr, int threadCount = 0) const;

	void setBackground(const QVector4D &color) {
		background = Eigen::Vector4f(color.x(), color.y(), color.z(), color.w());
	}
	QVector4D backgroundColor() const {
		return QVector4D(background[0], background[1], background[2], background[3]);
	}

	void setCamera(const Camera &cam) { camera = cam; }
	void setScene(const Scene &scn) { scene = scn; }
	const Camera &cameraData() const { return camera; }
	const Scene &sceneData() const { return scene; }

	void setEnvironmentMap(const QImage &panorama);
	bool hasEnvironmentMap() const { return !environmentMap.isNull(); }
	void clearEnvironmentMap() { environmentMap = QImage(); }
	const QImage &environment() const { return environmentMap; }

	void setAntialiasingEnabled(bool enabled) { antialiasingEnabled = enabled; }
	bool isAntialiasingEnabled() const { return antialiasingEnabled; }
	void setAntialiasingSamples(int samples) { antialiasSamples = std::max(1, samples); }
	int antialiasingSamples() const { return antialiasSamples; }

protected:
	virtual bool traceRay(const Ray &ray, HitInfo &hit) const = 0;
	Eigen::Vector4f shadeRay(const Ray &ray) const;
	Eigen::Vector4f sampleEnvironment(const Vec3 &direction) const;
	static QColor colorFromVector(const Eigen::Vector4f &rgba);
	static QImage createDefaultEnvironment();

	Camera camera;
	Scene scene;
	Eigen::Vector4f background {1.0f, 1.0f, 1.0f, 1.0f};
	QImage environmentMap;
	float reflectionStrength = 0.125f;
	bool antialiasingEnabled = false;
	int antialiasSamples = 2;
};

