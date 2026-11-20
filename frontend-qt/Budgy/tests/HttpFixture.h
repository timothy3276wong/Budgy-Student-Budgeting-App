#pragma once
#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <functional>
#include <memory>
struct Incoming {
    QByteArray method,path,body;
    QMap<QByteArray,QByteArray> headers;
};
class Fixture : public QTcpServer {
public:
    QList<Incoming> requests;
    std::function<void(QTcpSocket*,const Incoming&)> handler;
    Fixture() {
        if(!listen(QHostAddress::LocalHost,0)) qFatal("Cannot start localhost fixture");
        connect(this,&QTcpServer::newConnection,this,[this] {
            while(hasPendingConnections()) {
                auto* socket=nextPendingConnection();
                auto buffer=std::make_shared<QByteArray>();
                connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
                connect(socket,&QTcpSocket::readyRead,this,[this,socket,buffer] {
                    *buffer+=socket->readAll();const auto split=buffer->indexOf("\r\n\r\n");if(split<0) return;
                    auto lines=buffer->left(split).split('\n');auto first=lines.takeFirst().trimmed().split(' ');
                    Incoming request;request.method=first[0];request.path=first[1];
                    for(const auto& line:lines) {auto i=line.indexOf(':');if(i>0) request.headers[line.left(i).toLower()]=line.mid(i+1).trimmed();}
                    const auto length=request.headers.value("content-length").toInt();
                    if(buffer->size()<split+4+length) return;
                    request.body=buffer->mid(split+4,length);buffer->clear();requests.append(request);
                    if(handler) handler(socket,request);else respond(socket,200,"{\"ok\":true}");
                });
            }
        });
    }
    QByteArray base() const {return "http://127.0.0.1:"+QByteArray::number(serverPort())+"/budgy-debug/";}
    static void respond(QTcpSocket* socket,int status,const QByteArray& body,const QByteArray& contentType="application/json",const QByteArray& extra={}) {
        socket->write("HTTP/1.1 "+QByteArray::number(status)+" Response\r\nContent-Type: "+contentType+
            "\r\nContent-Length: "+QByteArray::number(body.size())+"\r\nX-Request-Id: fixture-request\r\nConnection: close\r\n"+extra+"\r\n"+body);
        socket->disconnectFromHost();
    }
    static QByteArray session(const QString& user="alice",const QString& token=QString(64,'a')) {
        return QJsonDocument(QJsonObject{{"username",user},{"token",token},{"role","user"},{"enabled",true},{"expires_in",28800}}).toJson();
    }
};
