#pragma once

#include <QString>

class Scene;

class ScadConversionService {

public:
	static Scene convertScadToScene(const QString &scadSource);
	static bool saveScadToFile(const QString &scadSource, const QString &filePath, QString *errorMessage = nullptr);
};
