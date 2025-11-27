#include "renderer.h"

#include <QColor>
#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <limits>
#include <thread>

namespace {
const Vec3 kLightDirection = Vec3(-1.0f, 1.0f, -0.5f).normalized();
constexpr float kAmbient = 0.1f;
}

Renderer::Renderer()
	: camera(), scene(), environmentMap(createDefaultEnvironment())
{
}

Renderer::Renderer(const Camera &cameraRef, const Scene &sceneRef)
	: camera(cameraRef), scene(sceneRef), environmentMap(createDefaultEnvironment())
{
}

void Renderer::setEnvironmentMap(const QImage &panorama)
{
	if (panorama.isNull())
	{
		environmentMap = QImage();
		return;
	}
	environmentMap = panorama.convertToFormat(QImage::Format_RGBA8888);
}

bool Renderer::render(QImage &target, int subsample, std::atomic<bool> *cancel, int threadCount) const
{
	if (camera.width <= 0 || camera.height <= 0)
	{
		target = QImage();
		return false;
	}

	const int step = std::max(1, subsample);
	const int renderWidth = std::max(1, camera.width / step);
	const int renderHeight = std::max(1, camera.height / step);

	target = QImage(renderWidth, renderHeight, QImage::Format_RGBA8888);
	target.fill(colorFromVector(background).rgba());

	const int samplesPerAxis = (antialiasingEnabled && antialiasSamples > 1) ? antialiasSamples : 1;
	const int totalSamples = samplesPerAxis * samplesPerAxis;
	const float sampleWeight = 1.0f / static_cast<float>(totalSamples);
	const float minSampleX = 0.5f;
	const float minSampleY = 0.5f;
	const float maxSampleX = std::max(minSampleX, static_cast<float>(camera.width) - 0.5f);
	const float maxSampleY = std::max(minSampleY, static_cast<float>(camera.height) - 0.5f);

	auto renderRow = [&](int y) {
		if (cancel && cancel->load())
		{
			return;
		}
		QRgb *row = reinterpret_cast<QRgb *>(target.scanLine(y));
		for (int x = 0; x < renderWidth; ++x)
		{
			if (cancel && cancel->load())
			{
				return;
			}
			Eigen::Vector4f accum {0.0f, 0.0f, 0.0f, 0.0f};
			for (int sy = 0; sy < samplesPerAxis; ++sy)
			{
				for (int sx = 0; sx < samplesPerAxis; ++sx)
				{
					if (cancel && cancel->load())
					{
						return;
					}
					const float offsetX = (static_cast<float>(sx) + 0.5f) / static_cast<float>(samplesPerAxis);
					const float offsetY = (static_cast<float>(sy) + 0.5f) / static_cast<float>(samplesPerAxis);
					float sampleX = static_cast<float>(x * step) + offsetX * static_cast<float>(step);
					float sampleY = static_cast<float>(y * step) + offsetY * static_cast<float>(step);
					sampleX = std::clamp(sampleX, minSampleX, maxSampleX);
					sampleY = std::clamp(sampleY, minSampleY, maxSampleY);
					Ray ray = camera.rayForSample(sampleX, sampleY);
					accum += shadeRay(ray);
				}
			}
			accum *= sampleWeight;
			row[x] = colorFromVector(accum).rgba();
		}
	};

	if (threadCount <= 0)
	{
		threadCount = static_cast<int>(std::thread::hardware_concurrency());
	}
	threadCount = std::max(1, threadCount);

	if (threadCount == 1)
	{
		for (int y = 0; y < renderHeight; ++y)
		{
			renderRow(y);
			if (cancel && cancel->load())
			{
				return false;
			}
		}
	}
	else
	{
		std::vector<std::thread> workers;
		workers.reserve(threadCount);
		for (int t = 0; t < threadCount; ++t)
		{
			workers.emplace_back([&, t]() {
				for (int y = t; y < renderHeight; y += threadCount)
				{
					if (cancel && cancel->load())
					{
						return;
					}
					renderRow(y);
				}
			});
		}
		for (auto &worker : workers)
		{
			worker.join();
		}
	}

	if (cancel && cancel->load())
	{
		return false;
	}

	return true;
}

Eigen::Vector4f Renderer::shadeRay(const Ray &ray) const
{
	HitInfo hit;
	if (!traceRay(ray, hit))
	{
		return hasEnvironmentMap() ? sampleEnvironment(ray.direction) : background;
	}

	Vec3 normal = hit.normal.normalized();
	float diffuse = std::clamp(normal.dot(kLightDirection), 0.0f, 1.0f);
	float intensity = std::clamp(diffuse + kAmbient, 0.0f, 1.0f);
	Eigen::Vector4f shaded = hit.color;
	shaded[0] *= intensity;
	shaded[1] *= intensity;
	shaded[2] *= intensity;

	if (hasEnvironmentMap() && reflectionStrength > 0.0f)
	{
		Vec3 incoming = ray.direction.normalized();
		Vec3 reflection = (incoming - 2.0f * incoming.dot(normal) * normal).normalized();
		Eigen::Vector4f envColor = sampleEnvironment(reflection);
		const float blend = std::clamp(reflectionStrength, 0.0f, 1.0f);
		for (int channel = 0; channel < 3; ++channel)
		{
			shaded[channel] = shaded[channel] * (1.0f - blend) + envColor[channel] * blend;
		}
	}

	return shaded;
}

Eigen::Vector4f Renderer::sampleEnvironment(const Vec3 &direction) const
{
	if (environmentMap.isNull())
	{
		return background;
	}
	const Vec3 dir = direction.normalized();
	const float pi = static_cast<float>(M_PI);
	float u = std::atan2(dir.z(), dir.x());
	float v = std::asin(std::clamp(dir.y(), -1.0f, 1.0f));
	u = (u + pi) / (2.0f * pi);
	v = 0.5f - v / pi;
	u = std::clamp(u, 0.0f, 1.0f);
	v = std::clamp(v, 0.0f, 1.0f);
	const int width = std::max(1, environmentMap.width());
	const int height = std::max(1, environmentMap.height());
	const int x = std::clamp(static_cast<int>(u * (width - 1)), 0, width - 1);
	const int y = std::clamp(static_cast<int>(v * (height - 1)), 0, height - 1);
	const QColor color = environmentMap.pixelColor(x, y);
	return Eigen::Vector4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());
}

QColor Renderer::colorFromVector(const Eigen::Vector4f &rgba)
{
	auto clamp = [](float value) {
		return std::clamp(value, 0.0f, 1.0f);
	};
	return QColor::fromRgbF(clamp(rgba[0]), clamp(rgba[1]), clamp(rgba[2]), clamp(rgba[3]));
}

QImage Renderer::createDefaultEnvironment()
{
	const int width = 512;
	const int height = 256;
	QImage env(width, height, QImage::Format_RGBA8888);
	if (env.isNull())
	{
		return env;
	}
	for (int y = 0; y < height; ++y)
	{
		const float t = static_cast<float>(y) / static_cast<float>(height - 1);
		const float sky = std::clamp(1.0f - t, 0.0f, 1.0f);
		const float ground = std::clamp(t, 0.0f, 1.0f);
		const QColor color = QColor::fromRgbF(
			0.2f * ground + 0.3f * sky,
			0.3f * ground + 0.6f * sky,
			0.4f * ground + 0.9f * sky,
			1.0f);
		for (int x = 0; x < width; ++x)
		{
			env.setPixelColor(x, y, color);
		}
	}
	return env;
}

