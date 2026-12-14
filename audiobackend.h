#ifndef AUDIOBACKEND_H
#define AUDIOBACKEND_H

// ---------- Project Headers ----------
#include <../../QtLibraries/packetStructs.hpp>
#include <version.h>
#include "translator.h"

// ---------- C++ Standard ----------
#include <utility>

// ---------- Qt Core ----------
#include <QObject>
#include <QMetaObject>
#include <QTimer>
#include <QDebug>

#include <QString>
#include <QStringList>
#include <QByteArray>

#include <QSettings>
#include <QUuid>

#include <QAbstractItemModel>
#include <QStringListModel>

// ---------- Qt JSON ----------
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QJsonParseError>

// ---------- Qt Network ----------
#include <QUdpSocket>
#include <QHostAddress>

// ---------- Qt Multimedia ----------
#include <QAudio>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QAudioSink>
#include <QMediaDevices>

// ---------- Qt IO ----------
#include <QIODevice>

// ---------- Android / JNI ----------
#ifdef Q_OS_ANDROID
#include <jni.h>
#include <QJniObject>
#include <QJniEnvironment>
#include <QCoreApplication>
#include <QtCore/qnativeinterface.h>
#endif

// ---------- camer ----------
#include <../../QtLibraries/camera/camera.h>

#define BufferSize 3000
#define PortNumber 1255


class AudioBackend : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString cameraStatus READ cameraStatus NOTIFY cameraStatusUpdated)
    Q_PROPERTY(QVariantList availableCameras READ availableCameras NOTIFY cameraListResponse)
    Q_PROPERTY(QString cameraKey READ cameraKey NOTIFY cameraPreferencesChanged)
    Q_PROPERTY(QSize cameraSize READ cameraSize NOTIFY cameraPreferencesChanged)
    Q_PROPERTY(QAbstractItemModel* inputDevicesModel
                   READ inputDevicesModel
                       NOTIFY devicesChanged)

    Q_PROPERTY(QAbstractItemModel* outputDevicesModel
                   READ outputDevicesModel
                       NOTIFY devicesChanged)

public:
    explicit AudioBackend(Translator &translator, QObject *parent = nullptr);
    ~AudioBackend();

    QAbstractItemModel* inputDevicesModel();
    QAbstractItemModel* outputDevicesModel();
    void showMessageBox(const QString &message);
    /*!
     * \brief Starts or stops the camera stream.
     * \param state true to select and start the configured camera; false to stop it.
     */
    Q_INVOKABLE void changeCameraState(bool state);
    QString cameraStatus() const { return captureStatus; }
    QVariantList availableCameras() const { return cameraChoices; }
    QString cameraKey() const { return preferredCamera; }
    QSize cameraSize() const { return preferredSize; }
    Q_INVOKABLE void requestCameraList(void);
    Q_INVOKABLE void selectedCamera(int camera, const QSize &size = {});
    Q_INVOKABLE void selectedCameraURL(QString url);

signals:
    void setWindowsTittle(const QString &Tittle);
    void devicesChanged();
    void newVersionFound(uint32_t versionCode);
    void debugMessage(bool _state,const QString &key, const QVariantList &args = {});
    void newTextMessage(const QString &_msg,const QString &_frm);
    void setUUID(const QString &UUID);

    /*!
     * \brief Selects a camera by its numeric index.
     * \param _camera Camera index to select.
     * \param autoReconnect Whether the camera controller should reconnect automatically.
     */
    void cameraSelected(int index, bool reconnect, const QSize &size, const QByteArray &expectedId);

    /*!
     * \brief Selects a camera stream by its URL.
     * \param url Stream URL to open.
     * \param autoReconnect Whether the camera controller should reconnect automatically.
     */
    void cameraSelected(const QString &url, bool autoReconnect = false);

    /*! \brief Requests that the camera stream stop. */
    void stopCamera(void);

    /*! \brief Requests that the camera stream start. */
    void startCamera(void);

    /*!
     * \brief Supplies the QML video sink to the camera controller.
     * \param _sink Video sink supplied by QML; nullptr asks the camera controller to create an internal sink.
     */
    void setVideoSink(QVideoSink *_sink = nullptr);

    void cameraListRequest(void);
    void cameraStatusUpdated();
    void cameraPreferencesChanged();

    void cameraListResponse(const QVariantList &_cameras);
    void reportFrameRate(int _FPS);

public slots:
    void onSettingapplied(int myId,int sendToId,int inputDeviceIndex,int outputDeviceIndex,int outputBufferSize);
    void onStartSend();
    void onStopSend();
    void onSendMessage(QString _msg);
    void onQmlLoaded(void);

    void onCameraStatusChanged(CameraState _state, const QString &_description);

private:
    void refreshAudioDevices(void);
    void updateNotification(QString Tittle,QString Text, bool alert = false);
    void makeUDPserver(void);
    void initializeAudio(void);
    void createAudioInput(void);
    void createAudioOutput(void);
    void processBuffer(void);
    QString getOrCreatePersistentId(void);
    void askForPermission(const QStringList &permissions, int requestCode);

    Translator &translator;
    QByteArray buffer;
    QList<QByteArray> packets;
    QTimer processPacketsTimer;
    uint32_t latestVersion = 0;

    const char* cls = "org/verya/QMLWalkieTalkie/TestBridge";
    QStringListModel m_inputDevices;
    QStringListModel m_outputDevices;

    QUdpSocket *Server = nullptr;
    QUdpSocket *Client = nullptr;
    QHostAddress multicastAddress;

    int _myId,_sendToId,_inputDeviceIndex,_outputDeviceIndex,_bufferSize;

    QAudioFormat m_format;
    QAudioDevice m_Inputdevice;
    QAudioDevice m_Outputdevice;

    QAudioSource *m_audioInput = nullptr;
    QAudioSink *m_audioOutput = nullptr;

    QIODevice *m_input = nullptr;
    QIODevice *m_output = nullptr;

    QString CurrentID;

    void setCaptureStatus(const QString &status);
    QString captureStatus = "off", preferredCamera, activeCamera;
    QSize preferredSize;
    QVariantList cameraChoices;
    QMediaDevices mediaDevices;
    QTimer startTimeout;
    Camera cam;
    QThread worker;
    QVideoSink *videoSink;

#ifdef Q_OS_ANDROID
    QJniObject g_wifiLock;
    QJniObject g_multicastLock;
    QJniObject g_wakeLock;
#endif

private slots:
    void onUDPReadyRead(void);
    void onReadInput(void);
    void onProcessPacketsTimerTimeout(void);
    void handleInputError(QAudio::Error err);
    void handleOutputError(QAudio::Error err);

    void onCameraListResponse(const QVariantList &_cameras);
    void onNewFrameRecieved(CameraFrame *_frame);
    void onReportFrameRate(int _FPS);
};

#endif // AUDIOBACKEND_H
