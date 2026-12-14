#include "audiobackend.h"
#include <qdebug.h>

// ------- GLOBAL POINTER -------
static AudioBackend* g_mainWindowInstance = nullptr;

#ifdef Q_OS_ANDROID
extern "C"
    JNIEXPORT void JNICALL
    Java_org_verya_QMLWalkieTalkie_TestBridge_onMessageFromKotlin(JNIEnv* env, jclass /*clazz*/, jstring msg)
{
    if (!g_mainWindowInstance)
        return;

    QString qmsg = QJniObject(msg).toString();

    // 🧵 انتقال امن به Thread اصلی UI با Qt
    QMetaObject::invokeMethod(g_mainWindowInstance, [=]() {
        g_mainWindowInstance->showMessageBox(QStringLiteral("From Kotlin: %1").arg(qmsg));
    }, Qt::QueuedConnection);
}

extern "C"
    JNIEXPORT void JNICALL
    Java_org_verya_QMLWalkieTalkie_TestBridge_nativeOnNotificationAction(JNIEnv *, jclass /*clazz*/, jstring msg)
{
    if (!g_mainWindowInstance)
        return;

    QMetaObject::invokeMethod(g_mainWindowInstance, [=]() {
        g_mainWindowInstance->showMessageBox(QStringLiteral("Action pressed"));
    }, Qt::QueuedConnection);
}

extern "C"
    JNIEXPORT void JNICALL
        Java_org_verya_QMLWalkieTalkie_TestBridge_nativeOnPermissionResult
    (JNIEnv *env, jclass /*clazz*/, jstring msg)
{
    if (!g_mainWindowInstance)
        return;

    // تبدیل jstring به QString در همان thread JNI
    QString jsonStr = QJniObject(msg).toString();

    QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
    QJsonObject root = doc.object();
    QJsonArray perms = root["results"].toArray();

    for (const QJsonValue &v : perms) {
        QJsonObject o = v.toObject();
        QString permission = o["permission"].toString();
        bool granted = o["granted"].toBool();
        qDebug() << permission << (granted ? "✅" : "❌");
    }

    // QMetaObject::invokeMethod(g_mainWindowInstance, [=]() {
    //     QString str = (qMsg == "start") ? "Play" : "Pause";

    //     qDebug() << "str:" << str << "--msg:" << qMsg;

    //     g_mainWindowInstance->onPlayPause(str);
    // }, Qt::QueuedConnection);
}
#endif

AudioBackend::AudioBackend(Translator &translator, QObject *parent)
    : QObject{parent}, translator(translator)
{
    qWarning() << QString("app version : %1").arg(VERSION_STRING);
    QSettings preferences("Verya", "QMLWalkieTalkie");
    preferredCamera = preferences.value("camera/device").toString();
    preferredSize = preferences.value("camera/size").toSize();
    startTimeout.setSingleShot(true);
    connect(&startTimeout, &QTimer::timeout, this, [this] {
        if (captureStatus == "pending") onCameraStatusChanged(Error, {});
    });
    CurrentID = getOrCreatePersistentId();
    _myId = 1;
    _sendToId = 255;
    _inputDeviceIndex = 0;
    _outputDeviceIndex = 0;
    _bufferSize = 1024;

    latestVersion = VERSION_CODE;

    makeUDPserver();
    g_mainWindowInstance = this;


    refreshAudioDevices();
    initializeAudio();

    processPacketsTimer.setInterval(5);
    connect(&processPacketsTimer,&QTimer::timeout,this,&AudioBackend::onProcessPacketsTimerTimeout);
    processPacketsTimer.start();

#ifdef Q_OS_ANDROID
    QJniObject jMsg = QJniObject::fromString("Hello From C++");

    QJniObject::callStaticMethod<void>(
        cls,
        "notifyCPlusPlus",
        "(Ljava/lang/String;)V",
        jMsg.object<jstring>()
        );

    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return;

    QJniObject::callStaticMethod<void>(
        "org/verya/QMLWalkieTalkie/MainActivity",
        "manageScreenAndWakeLock",
        "(Landroid/content/Context;ZZ)V",
        context.object(),
        (jboolean)true,  // screenAlwaysOn
        (jboolean)true    // wakeLock
        );

    QJniObject::callStaticMethod<void>(
        "org/verya/QMLWalkieTalkie/MainActivity",
        "setDimTimeoutFromQt",
        "(J)V",
        10000
        );

#endif
}

AudioBackend::~AudioBackend()
{
    if (worker.isRunning()) {
        disconnect(&cam, nullptr, this, nullptr);
        QMetaObject::invokeMethod(&cam, [this] {
            cam.stopCamera();
            cam.moveToThread(thread());
        }, Qt::BlockingQueuedConnection);
        worker.quit();
        worker.wait();
    }
}

QAbstractItemModel *AudioBackend::inputDevicesModel()
{
    return &m_inputDevices;
}

QAbstractItemModel *AudioBackend::outputDevicesModel()
{
    return &m_outputDevices;
}

void AudioBackend::showMessageBox(const QString &message)
{
    qDebug() << message;
}

void AudioBackend::onSettingapplied(int myId, int sendToId, int inputDeviceIndex, int outputDeviceIndex, int outputBufferSize)
{
    _myId = myId;
    _sendToId = sendToId;
    _inputDeviceIndex = inputDeviceIndex;
    _outputDeviceIndex = outputDeviceIndex;
    _bufferSize = outputBufferSize;
    initializeAudio();
    updateNotification(translator.text("app.title"), translator.text("notify.changed"));
}

void AudioBackend::onStartSend()
{
#ifdef Q_OS_ANDROID
    // فعال‌سازی Echo Cancellation هنگام شروع ارسال
    QJniObject activity = QJniObject::callStaticObjectMethod(
        "org/qtproject/qt/android/QtNative",
        "activity",
        "()Landroid/app/Activity;"
        );

    if (activity.isValid()) {
        QJniObject::callStaticMethod<void>(
            "org/verya/QMLWalkieTalkie/MainActivity",
            "enableEchoCancellation",
            "(Landroid/content/Context;)V",
            activity.object()
            );
    }
#endif
    initializeAudio();
    if(!m_audioInput)
    {
        emit debugMessage(false, "audio.inputError");
        return;
    }
    m_input = m_audioInput->start();
    //m_audioInput->setBufferSize(BufferSize);
    connect(m_input,&QIODevice::readyRead,this,&AudioBackend::onReadInput);
}

void AudioBackend::onStopSend()
{
    if(!m_audioInput)
    {
        return;
    }
    m_audioInput->stop();
    disconnect(m_input,&QIODevice::readyRead,this,&AudioBackend::onReadInput);
#ifdef Q_OS_ANDROID
    // غیرفعال‌سازی Echo Cancellation هنگام توقف ارسال
    QJniObject::callStaticMethod<void>(
        "org/verya/QMLWalkieTalkie/MainActivity",
        "disableEchoCancellation",
        "()V"
        );
#endif
}

void AudioBackend::onSendMessage(QString _msg)
{
    if(_myId == 0)
    {
        emit debugMessage(false, "audio.denied");
        return;
    }

    QByteArray _buffer,payload;
    QJsonObject header;
    header["type"] = TextMessage;
    header["senderID"] = CurrentID;
    header["senderGP"] = QString::number(_myId);
    header["recipientID"] = QString::number(255);
    header["recipientGP"] = QString::number(_sendToId);
    header["ver"] = QString::number(VERSION_CODE);
    header["msg"] = _msg;
    QJsonDocument doc(header);
    DataHeader bufferheader;
    bufferheader.jsonSize = doc.toJson(QJsonDocument::Compact).size();
    bufferheader.payloadSize = payload.size();
    _buffer.append((char *)&bufferheader,sizeof(DataHeader));
    _buffer.append(doc.toJson(QJsonDocument::Compact));
    _buffer.append(payload);
    Client->writeDatagram(_buffer,multicastAddress,PortNumber);
    emit newTextMessage(QString("<p style=\"color: green;\">%1</p>").arg(_msg),QString("me"));
}

void AudioBackend::onQmlLoaded()
{
    videoSink = nullptr;
    QStringList permissions = {"android.permission.POST_NOTIFICATIONS","android.permission.RECORD_AUDIO",QStringLiteral("android.permission.CAMERA")};
    askForPermission(permissions,125);
    emit setUUID(CurrentID);

    if(!worker.isRunning())
    {
        connect(this, qOverload<int,bool,const QSize&,const QByteArray&>(&AudioBackend::cameraSelected),
                &cam, qOverload<int,bool,const QSize&,const QByteArray&>(&Camera::cameraSelected));
        connect(this,qOverload<const QString&,bool>(&AudioBackend::cameraSelected),&cam,qOverload<const QString&,bool>(&Camera::cameraSelected));
        connect(this,&AudioBackend::stopCamera,&cam,&Camera::stopCamera);
        connect(this,&AudioBackend::setVideoSink,&cam,&Camera::setVideoSink);
        connect(this,&AudioBackend::startCamera,&cam,&Camera::startCamera);
        connect(&cam,&Camera::cameraStatusChanged,this,&AudioBackend::onCameraStatusChanged);
        connect(this,&AudioBackend::cameraListRequest,&cam,&Camera::camerListRequest);
        connect(&cam,&Camera::cameraListResponse,this,&AudioBackend::onCameraListResponse);
        connect(&cam,&Camera::reportFrameRate,this,&AudioBackend::onReportFrameRate);

        connect(&mediaDevices, &QMediaDevices::videoInputsChanged, this, &AudioBackend::requestCameraList);
        cam.moveToThread(&worker);
        worker.start(QThread::HighPriority);
    }

    emit setVideoSink(videoSink);
    requestCameraList();
}

void AudioBackend::changeCameraState(bool state)
{
    if (state && captureStatus == "off") {
        if (cameraChoices.isEmpty()) { emit debugMessage(false, "camera.none"); return; }
        const QString key = preferredCamera.isEmpty()
            ? cameraChoices.first().toMap().value("deviceKey").toString() : preferredCamera;
        int index = 0;
        while (index < cameraChoices.size() && cameraChoices.at(index).toMap().value("deviceKey").toString() != key)
            ++index;
        if (index == cameraChoices.size()) { emit debugMessage(false, "camera.none"); return; }
        activeCamera = key;
        setCaptureStatus("pending");
        startTimeout.start(10000);
        emit cameraSelected(index, false, preferredSize, QByteArray::fromHex(key.toLatin1()));
    } else if (!state && (captureStatus == "on" || captureStatus == "pending")) {
        startTimeout.stop();
        setCaptureStatus("stopping");
        emit stopCamera();
    }
}

void AudioBackend::selectedCamera(int index, const QSize &size)
{
    if (captureStatus != "off" || index < 0 || index >= cameraChoices.size()) return;
    const auto entry = cameraChoices.at(index).toMap();
    if (size.isValid() && !entry.value("sizes").toList().contains(size)) return;
    preferredCamera = entry.value("deviceKey").toString();
    preferredSize = size;
    QSettings settings("Verya", "QMLWalkieTalkie");
    settings.setValue("camera/device", preferredCamera);
    settings.setValue("camera/size", size);
    emit cameraPreferencesChanged();
}

void AudioBackend::setCaptureStatus(const QString &status)
{
    if (captureStatus == status) return;
    captureStatus = status;
    emit cameraStatusUpdated();
}

void AudioBackend::requestCameraList()
{
    emit cameraListRequest();
}

void AudioBackend::selectedCameraURL(QString url)
{
    emit cameraSelected(url);
}

void AudioBackend::onCameraStatusChanged(CameraState _state, const QString &_description)
{
    if (_state == Starting && captureStatus != "stopping") {
        setCaptureStatus("pending");
        emit startCamera();
    } else if (_state == Running && captureStatus == "pending") {
        startTimeout.stop();
        setCaptureStatus("on");
    } else if ((_state == Error || _state == Stopped) &&
               (captureStatus == "on" || (_state == Error && captureStatus == "pending"))) {
        const bool wasRunning = captureStatus == "on";
        if (!_description.isEmpty()) qWarning() << _description;
        startTimeout.stop();
        setCaptureStatus("stopping");
        emit debugMessage(false, wasRunning ? "camera.lost" : "camera.failed");
        emit stopCamera();
    } else if (_state == Stopped && captureStatus == "stopping") {
        activeCamera.clear();
        setCaptureStatus("off");
    }
}

void AudioBackend::refreshAudioDevices()
{
    QStringList inputs;
    const auto inputDevices = QMediaDevices::audioInputs();
    for (const auto &dev : std::as_const(inputDevices))
        inputs << dev.description();

    QStringList outputs;
    const auto outputDevices = QMediaDevices::audioOutputs();
    for (const auto &dev : std::as_const(outputDevices))
        outputs << dev.description();

    m_inputDevices.setStringList(inputs);
    m_outputDevices.setStringList(outputs);

    emit devicesChanged();
}

void AudioBackend::updateNotification(QString Tittle, QString Text, bool alert)
{
#ifdef Q_OS_ANDROID
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return;

    int notifyId = 2025;
    QJniObject jTitle = QJniObject::fromString(Tittle);
    QJniObject jMsg   = QJniObject::fromString(Text);

    QJniObject::callStaticMethod<void>(
        cls,
        "postNotification",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;IZLjava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
        context.object(),
        jTitle.object<jstring>(),
        jMsg.object<jstring>(),
        notifyId,
        jboolean(alert),
        QJniObject::fromString(translator.text("notify.channel")).object<jstring>(),
        QJniObject::fromString(translator.text("notify.start")).object<jstring>(),
        QJniObject::fromString(translator.text("notify.stop")).object<jstring>());
#endif
}

void AudioBackend::makeUDPserver()
{
    Server = new QUdpSocket(this);
    //QHostAddress groupAddress("239.255.0.1");

    if(!Server->bind(QHostAddress::AnyIPv4, PortNumber,
                      QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
    {
        updateNotification(translator.text("app.title"), translator.text("notify.bind"));
    }
    else
    {
        multicastAddress = QHostAddress("239.99.55.11");
        Server->joinMulticastGroup(multicastAddress);
        updateNotification(translator.text("app.title"), translator.text("notify.ready"));
    }
    connect(Server,&QUdpSocket::readyRead,this,&AudioBackend::onUDPReadyRead);

    Client = new QUdpSocket(this);
}

void AudioBackend::initializeAudio()
{
    m_format.setSampleRate(16000);
    m_format.setChannelCount(1); //set channels to mono
    m_format.setSampleFormat(QAudioFormat::Int16); //set sample size to 16 bit

    if(m_Inputdevice != QMediaDevices::audioInputs().at(_inputDeviceIndex))
    {
        m_Inputdevice = QMediaDevices::audioInputs().at(_inputDeviceIndex);

        if(!m_Inputdevice.isFormatSupported(m_format))
        {
            m_format = m_Inputdevice.preferredFormat();
            qDebug() << QString("m_Inputdevice Replaced with preferredFormat(); sample rate : %1 , channel count : %2 , audio Format : %3 ")
                            .arg(m_format.sampleRate()).arg(m_format.channelCount()).arg(m_format.sampleFormat());
            emit debugMessage(true, "audio.inputFormat", {m_format.sampleRate(), m_format.channelCount(), int(m_format.sampleFormat())});
        }
        createAudioInput();
    }

    if(m_Outputdevice != QMediaDevices::audioOutputs().at(_outputDeviceIndex))
    {
        m_Outputdevice = QMediaDevices::audioOutputs().at(_outputDeviceIndex);
        if(!m_Outputdevice.isFormatSupported(m_format))
        {
            m_format = m_Inputdevice.preferredFormat();
            qDebug() << QString("m_Outputdevice Replaced with preferredFormat(); sample rate : %1 , channel count : %2 , audio Format : %3 ")
                            .arg(m_format.sampleRate()).arg(m_format.channelCount()).arg(m_format.sampleFormat());
            emit debugMessage(true, "audio.outputFormat", {m_format.sampleRate(), m_format.channelCount(), int(m_format.sampleFormat())});
        }
        createAudioOutput();
    }
}

void AudioBackend::createAudioInput()
{
    if (m_audioInput != nullptr) {
        m_audioInput->stop();
        m_audioInput->deleteLater();
        m_audioInput = nullptr;
    }

    m_audioInput = new QAudioSource(m_Inputdevice, m_format, this);
    if(!m_audioInput)
    {
        emit debugMessage(false, "audio.inputError");
        return;
    }

    connect(m_audioInput, &QAudioSource::stateChanged,
        this, [this](QAudio::State state)
        {
            if (state == QAudio::StoppedState)
            {
                QAudio::Error err = m_audioInput->error();

                if (err != QAudio::NoError)
                {
                    qWarning() << "Audio input error:" << err;

                    handleInputError(err);
                }
            }
        });
}

void AudioBackend::createAudioOutput()
{
    if (m_audioOutput != nullptr) {
        m_audioOutput->stop();
        m_audioOutput->deleteLater();
        m_audioOutput = nullptr;
    }

    m_audioOutput = new QAudioSink(m_Outputdevice, m_format, this);
    if(!m_audioOutput)
    {
        emit debugMessage(false, "audio.outputError");
        return;
    }
    m_output = m_audioOutput->start();

    connect(m_audioOutput, &QAudioSink::stateChanged,
        this, [this](QAudio::State state)
        {
            if (state == QAudio::StoppedState)
            {
                QAudio::Error err = m_audioOutput->error();

                if (err != QAudio::NoError)
                {
                    qWarning() << "Audio output error:" << err;

                    handleOutputError(err);
                }
            }
        });
}

void AudioBackend::processBuffer()
{
    //qDebug() << "Data entered...";
    while(true)
    {
        // اگر حتی هدر کامل نداریم
        if(buffer.size() < sizeof(DataHeader))
            return;

        DataHeader *header;
        while(buffer.size() >= sizeof(DataHeader))
        {
            header = (DataHeader *)buffer.data();
            if(header->startBytes != startByte)
            {
                buffer.remove(0,1);
                continue;
            }
            break;
        }

        int packetSize = sizeof(DataHeader) + header->jsonSize + header->payloadSize;

        // اگر پکت کامل هنوز نرسیده
        if(buffer.size() < packetSize)
            return;

        // استخراج پکت
        QByteArray packet = buffer.left(packetSize);
        packets.append(packet);

        // حذف از بافر
        buffer.remove(0, packetSize);
    }
}

QString AudioBackend::getOrCreatePersistentId()
{
    QSettings settings("Verya", "QMLWalkieTalkie");

    // اگر قبلاً ساخته شده بود، همان را برگردان
    if (settings.contains("device/uuid")) {
        return settings.value("device/uuid").toString();
    }

    // اولین بار → بساز و ذخیره کن
    const QString newId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    settings.setValue("device/uuid", newId);

    return newId;
}

void AudioBackend::askForPermission(const QStringList &permissions, int requestCode)
{
#ifdef ANDROID
    QJniEnvironment env;
    jobjectArray jPerms = env->NewObjectArray(permissions.size(),
                                              env->FindClass("java/lang/String"),
                                              nullptr);

    for (int i = 0; i < permissions.size(); ++i)
        env->SetObjectArrayElement(jPerms, i,
                                   QJniObject::fromString(permissions[i]).object<jstring>());

    QJniObject::callStaticMethod<void>(
        "org/verya/QMLWalkieTalkie/MainActivity",
        "requestAppPermissions",
        "([Ljava/lang/String;I)V",
        jPerms,
        requestCode
        );
#endif
}

void AudioBackend::onUDPReadyRead()
{
    if(buffer.size() >= MAX_PAYLOAD_SIZE)
    {
        buffer.clear();
        qWarning() << "Buffer overflow, cleared";
    }
    while(Server->hasPendingDatagrams())
    {
        QByteArray datagram;
        datagram.resize(Server->pendingDatagramSize());

        QHostAddress sender;
        quint16 senderPort;

        Server->readDatagram(datagram.data(), datagram.size(), &sender, &senderPort);

        // اضافه کردن به بافر تجمعی
        buffer.append(datagram);
    }
    processBuffer();
}

void AudioBackend::onReadInput()
{
    if(_myId == 0)
    {
        emit debugMessage(false, "audio.denied");
        return;
    }
    if(m_input->bytesAvailable() >= _bufferSize)
    {
        QByteArray _buffer,payload = m_input->read(_bufferSize);
        QJsonObject header;
        header["type"] = AudioMessage;
        header["senderID"] = CurrentID;
        header["senderGP"] = QString::number(_myId);
        header["recipientID"] = QString::number(255);
        header["recipientGP"] = QString::number(_sendToId);
        header["SF"] = QString::number(m_audioOutput->format().sampleFormat());
        header["SR"] = QString::number(m_audioOutput->format().sampleRate());
        header["CC"] = QString::number(m_audioOutput->format().channelCount());
        header["ver"] = QString::number(VERSION_CODE);
        QJsonDocument doc(header);
        DataHeader bufferheader;
        bufferheader.jsonSize = doc.toJson(QJsonDocument::Compact).size();
        bufferheader.payloadSize = payload.size();
        _buffer.append((char *)&bufferheader,sizeof(DataHeader));
        _buffer.append(doc.toJson(QJsonDocument::Compact));
        _buffer.append(payload);
        Client->writeDatagram(_buffer,multicastAddress,PortNumber);
    }
}

void AudioBackend::onProcessPacketsTimerTimeout()
{
    if(packets.size() > 0)
    {
        DataHeader *bufferheader;
        //qDebug() << "packet data size : " << packets.first().size();
        bufferheader = (DataHeader*)packets.first().data();
        if(bufferheader->jsonSize > MAX_JSON_SIZE || bufferheader->payloadSize > MAX_PAYLOAD_SIZE)
        {
            packets.removeFirst();
            return;
        }
        QByteArray jsonData = packets.first().mid(sizeof(DataHeader) ,bufferheader->jsonSize);
        QByteArray payload = packets.first().mid((sizeof(DataHeader) + bufferheader->jsonSize ), bufferheader->payloadSize);
        packets.removeFirst();
        // qDebug() << "jsonData : " << jsonData;
        // qDebug() << QString("payloadSize : %1").arg(payload.size());

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(jsonData, &err);

        if (err.error != QJsonParseError::NoError)
        {
            qWarning() << "json data : " << jsonData << "JSON parse error:" << err.errorString();
            return;
        }

        QJsonObject obj = doc.object();

        if(obj["senderID"].toString("0") == CurrentID)
        {
            return;
        }

        if(obj["ver"].toString("0").toULongLong() > latestVersion)
        {
            latestVersion = obj["ver"].toString("0").toULongLong();
            emit newVersionFound(latestVersion);
        }

        if(obj["recipientGP"].toString("0").toULongLong() == 255 || obj["recipientGP"].toString("0").toULongLong() == _myId)
        {
            if(obj["type"].toInt(0) == AudioMessage)
            {
                if(m_output != NULL)
                {
                    QAudioFormat outFmt = m_audioOutput->format();
                    bool needConvert = false;
                    if (obj["SF"].toString("0").toInt() != outFmt.sampleFormat() ||
                        obj["CC"].toString("0").toInt() != outFmt.channelCount() ||
                        obj["SR"].toString("0").toInt() != outFmt.sampleRate())
                    {
                        needConvert = true;
                    }
                    if (!needConvert)
                    {
                        //qDebug() << QString("Json Data : %1").arg(doc.toJson());
                        // مستقیماً بنویس چون فرمت یکیه
                    }
                    else
                    {
                        qDebug() << QString("Current sound not supported!");
                        emit debugMessage(false, "audio.unsupported");
                        return;
                    }

                    m_output->write(payload);
                }
                else
                {
                    qDebug() << QString("Data in : %1 \r\nm_output is null").arg(packets.first().size());
                    emit debugMessage(false, "audio.noOutput", {packets.first().size()});
                }
            }
            else if(obj["type"].toInt(0) == TextMessage)
            {
                emit newTextMessage(QString("<p style=\"color: white;\">%1</p>").arg(obj["msg"].toString("")),obj["senderID"].toString("0"));
                updateNotification(translator.text("app.title"), translator.text("notify.message", {obj["senderID"].toString("0"), obj["msg"].toString()}), true);
            }
        }
        else
        {
            qDebug() << QString("pack.Recipient : %1 - pack.Sender : %2").arg(obj["recipientGP"].toString("0").toULongLong()).arg(obj["senderGP"].toString("0").toULongLong());
            emit debugMessage(false, "status.groups", {obj["recipientGP"].toString("0"), obj["senderGP"].toString("0")});
        }
    }
}

void AudioBackend::handleInputError(QAudio::Error err)
{
    switch (err) {
    case QAudio::NoError:
        return;

    case QAudio::OpenError:
    case QAudio::IOError:
    case QAudio::UnderrunError:
    case QAudio::FatalError:
        qWarning() << "HandleInputError: audio input error" << err
                   << "- reinitializing audio input...";
        initializeAudio();
        break;
    }
}

void AudioBackend::handleOutputError(QAudio::Error err)
{
    switch (err) {
    case QAudio::NoError:
        return;

    case QAudio::OpenError:
    case QAudio::IOError:
    case QAudio::UnderrunError:
    case QAudio::FatalError:
        qWarning() << "HandleOutputError: audio output error" << err
                   << "- reinitializing audio output...";
        initializeAudio();
        break;
    }
}

void AudioBackend::onCameraListResponse(const QVariantList &_cameras)
{
    cameraChoices = _cameras;
    emit cameraListResponse(_cameras);
    if (captureStatus == "on" || captureStatus == "pending") {
        for (const auto &choice : cameraChoices)
            if (choice.toMap().value("deviceKey").toString() == activeCamera) return;
        onCameraStatusChanged(Error, {});
    }
}

void AudioBackend::onNewFrameRecieved(CameraFrame *_frame)
{
    _frame->inProgress.store(true, std::memory_order_release);
    //use camera frame;
    _frame->inProgress.store(true, std::memory_order_release);
}

void AudioBackend::onReportFrameRate(int _FPS)
{
    emit reportFrameRate(_FPS);
}
