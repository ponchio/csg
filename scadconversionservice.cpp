#include "scadconversionservice.h"
#include "scene.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>


bool ScadConversionService::saveScadToFile(const QString &scadSource, const QString &filePath, QString *errorMessage) {
	QFile outFile(filePath);
	if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		if (errorMessage)
		{
			*errorMessage = QString("Unable to save SCAD: %1").arg(outFile.errorString());
		}
		return false;
	}
	const QByteArray payload = scadSource.toUtf8();
	const qint64 written = outFile.write(payload);
	outFile.close();
	if (written != payload.size()) {
		if (errorMessage)
		{
			*errorMessage = QString("Failed to write complete SCAD file.");
		}
		return false;
	}
	return true;
}

Scene ScadConversionService::convertScadToScene(const QString &scadSource) {


	const QString baseName = "gear";
	const QString scadPath = baseName + ".scad";
	const QString csgPath = baseName + ".csg";

	QFile scadFile(scadPath);
	if (!scadFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		throw QString("Could not write scad file");
	}
	scadFile.write(scadSource.toUtf8());
	scadFile.close();

	QProcess openscad;
	QStringList args {scadPath, QStringLiteral("-o"), csgPath};
	openscad.start(QStringLiteral("openscad"), args);
	if (!openscad.waitForFinished() || openscad.exitStatus() != QProcess::NormalExit || openscad.exitCode() != 0) {
		const QString errorOutput = QString::fromUtf8(openscad.readAllStandardError());
		throw errorOutput;
	}

	return Scene::fromCsgFile(csgPath);
}
