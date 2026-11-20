#include <QtTest>
#include <QPointer>
#include <QLabel>
#include "HttpFixture.h"
#include "../network/ApiClient.h"
#include "../components/ProfileMenu.h"
class ProfilePageTest:public QObject {
 Q_OBJECT
 struct Pending {QPointer<QTcpSocket> socket;QString user;};
 Fixture server;QVector<Pending> pending;bool hold=false,failSave=false,done=false;QString error;ApiClient* api=nullptr;
 static QByteArray avatar(const QString& user){
  QByteArray pixel;pixel.append(user=="alice"?char(255):char(0));pixel.append(char(0));pixel.append(user=="alice"?char(0):char(255));pixel.append(char(255));
  return QJsonDocument(QJsonObject{{"avatar",QJsonObject{{"width",1},{"height",1},{"rgba_base64",QString::fromLatin1(pixel.toBase64())}}}}).toJson();
 }
 void login(const QString& user){done=false;error.clear();api->login(user,"synthetic-password",this,[this](const QJsonValue&,const QString& e){error=e;done=true;});}
private slots:
 void initTestCase(){
  qputenv("BUDGY_API_BASE_URL",server.base());api=ApiClient::instance();
  server.handler=[this](QTcpSocket* socket,const Incoming& request){
   if(request.path.endsWith("/login")){auto user=QJsonDocument::fromJson(request.body).object()["username"].toString();Fixture::respond(socket,200,Fixture::session(user,QString(64,user=="alice"?'a':'b')));return;}
   if(request.path.endsWith("/api/profile/avatar")){
    const auto user=request.headers.value("authorization").endsWith(QByteArray(64,'a'))?QString("alice"):QString("bob");
    if(request.method=="PUT" && failSave){Fixture::respond(socket,500,R"({"error":"save failed"})");return;}
    if(hold){pending.append({socket,user});return;}
    Fixture::respond(socket,200,avatar(user));return;
   }
   Fixture::respond(socket,204,{});
  };
 }
 void init(){hold=false;failSave=false;pending.clear();api->logout();}
 void cleanup(){api->logout();for(const auto& item:pending)if(item.socket)item.socket->disconnectFromHost();pending.clear();}
 void oldAccountReplyCannotRestorePicture(){
  ProfileMenu menu;hold=true;login("alice");QTRY_VERIFY(done);QVERIFY(error.isEmpty());QTRY_COMPARE(pending.size(),1);
  login("bob");QTRY_VERIFY(done);QVERIFY(error.isEmpty());QTRY_COMPARE(pending.size(),2);QVERIFY(menu.profilePicture().isNull());
  Fixture::respond(pending[1].socket,200,avatar("bob"));QTRY_VERIFY(!menu.profilePicture().isNull());QCOMPARE(menu.profilePicture().toImage().pixelColor(0,0),QColor(Qt::blue));
  Fixture::respond(pending[0].socket,200,avatar("alice"));QTest::qWait(50);QCOMPARE(menu.profilePicture().toImage().pixelColor(0,0),QColor(Qt::blue));
  api->logout();QVERIFY(menu.profilePicture().isNull());
 }
 void failedSaveIsNotDisplayedAsSaved(){
  ProfileMenu menu;login("alice");QTRY_VERIFY(done);QVERIFY(error.isEmpty());QTRY_VERIFY(!menu.profilePicture().isNull());
  failSave=true;QImage image(16,16,QImage::Format_RGBA8888);image.fill(Qt::green);menu.setProfilePicture(image);
  auto* status=menu.findChild<QLabel*>("profileBackendStatus");QVERIFY(status);QTRY_VERIFY(status->text().contains("save failed"));QVERIFY(menu.profilePicture().isNull());
  menu.show();QTRY_COMPARE(status->text(),QString("Profile loaded from server"));QCOMPARE(menu.profilePicture().toImage().pixelColor(0,0),QColor(Qt::red));menu.hide();
 }
 void expiredSessionClearsPicture(){
  ProfileMenu menu;login("alice");QTRY_VERIFY(done);QVERIFY(error.isEmpty());QTRY_VERIFY(!menu.profilePicture().isNull());
  hold=true;menu.show();QTRY_COMPARE(pending.size(),1);Fixture::respond(pending[0].socket,401,R"({"error":"Session expired"})");
  QTRY_VERIFY(!api->authenticated());QVERIFY(menu.profilePicture().isNull());QVERIFY(!menu.isVisible());
 }
};
QTEST_MAIN(ProfilePageTest)
#include "ProfilePageTest.moc"
