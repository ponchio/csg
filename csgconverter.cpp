#include "mainwindow.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMessageBox>
#include <QDebug>
#include <QHttpMultiPart>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStatusBar>
#include <QUrl>

void MainWindow::convertCsgToScene(const QString &csg)
{
	if (csg.isEmpty())
	{
		return;
	}
	const QString scadName = QStringLiteral("gear.scad");
	const QString csgName = QStringLiteral("gear.csg");
	{
		QFile scadFile(scadName);
		if (scadFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
		{
			scadFile.write(csg.toUtf8());
			scadFile.close();
		} else {
			exit(0);
		}
	}


	QProcess openscad;
	QStringList args {
		scadName,
		QStringLiteral("-o"),
		csgName
	};
	openscad.start(QStringLiteral("openscad"), args);
	if (!openscad.waitForFinished() || openscad.exitStatus() != QProcess::NormalExit || openscad.exitCode() != 0)
	{
		qWarning() << "OpenSCAD conversion failed" << openscad.errorString() << openscad.readAllStandardError();
	}

	QByteArray uploadBody;
	QFile csgFile(csgName);

	if (csgFile.open(QIODevice::ReadOnly)) {
		uploadBody = csgFile.readAll();
		csgFile.close();
	}
	else
	{
		qWarning() << "Failed to open CSG output" << csgName;
	}
	const QUrl uploadUrl(QStringLiteral("http://192.168.1.9:8000/upload"));
	QNetworkRequest request(uploadUrl);
	QHttpMultiPart *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
	QHttpPart filePart;
	filePart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"file\"; filename=\"" + csgName + "\""));
	filePart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant(QStringLiteral("text/plain")));
	filePart.setBody(uploadBody);
	multiPart->append(filePart);
	if (statusBar())
	{
		statusBar()->showMessage(tr("Uploading generated gear..."));
	}
	QNetworkReply *reply = networkManager.post(request, multiPart);
	multiPart->setParent(reply);
	connect(reply, &QNetworkReply::finished, this, [this, reply, csgName]() {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError)
		{
			if (statusBar())
			{
				statusBar()->clearMessage();
			}
			QMessageBox::critical(this, tr("Conversion failed"), reply->errorString());
			return;
		}
		const QByteArray uploadData = reply->readAll();
		const QString responseText = QString::fromUtf8(uploadData);
		if (responseText.contains(QStringLiteral("Parse error"), Qt::CaseInsensitive))
		{
			if (statusBar())
			{
				statusBar()->clearMessage();
			}
			QMessageBox::critical(this, tr("Conversion failed"), tr("Converter returned a parse error:\n%1").arg(responseText.left(512)));
			return;
		}
		const QString downloadUrl = buildDownloadUrl(csgName);
		if (downloadUrl.isEmpty())
		{
			if (statusBar())
			{
				statusBar()->clearMessage();
			}
			QMessageBox::critical(this, tr("Conversion failed"), tr("Could not compute download link."));
			return;
		}
		downloadConvertedScene(QUrl(downloadUrl));
	});
}

void MainWindow::downloadConvertedScene(const QUrl &url)
{
	if (!url.isValid())
	{
		if (statusBar())
		{
			statusBar()->clearMessage();
		}
		QMessageBox::critical(this, tr("Conversion failed"), tr("Invalid download URL."));
		return;
	}
	if (statusBar())
	{
		statusBar()->showMessage(tr("Downloading converted gear..."));
	}
	QNetworkReply *reply = networkManager.get(QNetworkRequest(url));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		reply->deleteLater();
		if (statusBar())
		{
			statusBar()->clearMessage();
		}
		if (reply->error() != QNetworkReply::NoError)
		{
			QMessageBox::critical(this, tr("Conversion failed"), reply->errorString());
			return;
		}
		const QByteArray downloadData = reply->readAll();
		QJsonParseError parseError;
		const QJsonDocument doc = QJsonDocument::fromJson(downloadData, &parseError);
		if (parseError.error != QJsonParseError::NoError || !doc.isObject())
		{
			const QString responseText = QString::fromUtf8(downloadData).left(512);
			QMessageBox::critical(this, tr("Conversion failed"), tr("Invalid JSON returned by converter:\n%1").arg(responseText));
			return;
		}
		applySceneJson(doc.object(), tr("Generated gear"));
	});
}

QString MainWindow::buildDownloadUrl(const QString &fileName) const
{
	const QString baseUrl = QStringLiteral("http://192.168.1.9:8000");
	const QString convertedFolder = QStringLiteral("%1_converted").arg(fileName);
	const QString jsonName = QFileInfo(fileName).completeBaseName() + QStringLiteral(".json");
	QUrl url(baseUrl);
	url.setPath(QStringLiteral("/download/%1/%2").arg(convertedFolder, jsonName));
	return url.toString();
}
