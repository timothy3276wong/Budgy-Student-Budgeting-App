#include "AuthStore.hpp"
#include "FinanceStore.hpp"
#include <crow.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/crypto.h>
#include "database/TransactionRepository.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace db = budgy::database;
namespace auth = budgy::auth;
namespace {
constexpr int iterations = 600000;
std::string hex(const unsigned char* bytes, size_t n) {
    const char* digits = "0123456789abcdef";
    std::string out;
    for (size_t i=0; i<n; ++i) { out += digits[bytes[i] >> 4]; out += digits[bytes[i] & 15]; }
    return out;
}
std::string derive(const std::string& password, const std::string& salt) {
    unsigned char key[32];
    if (PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
        reinterpret_cast<const unsigned char*>(salt.data()), static_cast<int>(salt.size()),
        iterations, EVP_sha256(), sizeof key, key) != 1) throw std::runtime_error("Password hashing failed");
    return hex(key, sizeof key);
}
bool validUser(const std::string& user) {
    return !user.empty() && user.size() <= 64 && user.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.@") == std::string::npos;
}
struct Account { std::string salt, hash; };
std::map<std::string, Account> loadAccounts(const std::string& path) {
    struct stat st{};
    if (stat(path.c_str(), &st) || !S_ISREG(st.st_mode) || (st.st_mode & 0077))
        throw std::runtime_error("Accounts file must exist with mode 0600");
    std::ifstream in(path);
    std::map<std::string, Account> accounts;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string user, salt, hash, extra;
        if (!(row >> user >> salt >> hash) || (row >> extra) || !validUser(user) ||
            salt.size()!=32 || hash.size()!=64 ||
            salt.find_first_not_of("0123456789abcdef")!=std::string::npos ||
            hash.find_first_not_of("0123456789abcdef")!=std::string::npos ||
            !accounts.emplace(user, Account{salt, hash}).second)
            throw std::runtime_error("Invalid or duplicate account record");
    }
    if (in.bad() || accounts.empty()) throw std::runtime_error("Cannot read accounts");
    return accounts;
}
crow::response error(int status, const char* message) {
    crow::json::wvalue value; value["error"] = message;
    crow::response response(value); response.code=status; return response;
}
struct Guard {
    struct context { std::string user,role,token; std::string requestId=auth::randomHex(8); };
    std::string database;
    std::mutex mutex;
    unsigned attempts=0;
    std::chrono::steady_clock::time_point window=std::chrono::steady_clock::now();
    void before_handle(crow::request& req,crow::response& res,context& ctx) {
        const bool publicRoute=req.url=="/" || req.url=="/app.js" || req.url=="/style.css" || req.url=="/api-docs" || req.url=="/openapi.json" || req.url=="/api/health";
        if(publicRoute) return;
        if(req.method!=crow::HTTPMethod::GET) {
            if(req.body.size()>8192) {res=error(413,"Request too large");res.end();return;}
            if(req.get_header_value("X-Budgy-Request")!="1" || req.get_header_value("Sec-Fetch-Site")=="cross-site") {
                res=error(403,"Request verification required");res.end();return;
            }
        }
        if(req.url=="/api/auth/login" || req.url=="/api/auth/register") {
            std::lock_guard<std::mutex> lock(mutex);
            auto now=std::chrono::steady_clock::now();
            if(now-window>std::chrono::seconds(60)) {attempts=0;window=now;}
            if(++attempts>30) {res=error(429,"Too many attempts; try again in a minute");res.end();}
            return;
        }
        try {
            auto header=req.get_header_value("Authorization");
            if(header.compare(0,7,"Bearer ")==0) ctx.token=header.substr(7);
            auto user=auth::Store(database).authenticate(ctx.token);
            if(!user) {res=error(401,"Sign in required");res.end();return;}
            ctx.user=user->username;ctx.role=user->role;
            if(req.url.compare(0,11,"/api/admin/")==0 && ctx.role!="admin") {
                res=error(403,"Administrator access required");res.end();
            }
        } catch(const std::exception&) {res=error(500,"Authentication service unavailable");res.end();}
    }
    void after_handle(crow::request& req,crow::response& res,context& ctx) {
        res.set_header("X-Request-Id",ctx.requestId);
        if(req.url.compare(0,5,"/api/")==0) {
            std::ostringstream line;line << "request_id=" << ctx.requestId << " path=" << req.url << " status=" << res.code << '\n';
            std::clog << line.str();
        }
        res.set_header("Cache-Control","no-store");
        res.set_header("X-Content-Type-Options","nosniff");
        res.set_header("Content-Security-Policy","default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
    }
};
crow::json::wvalue userJson(const auth::User& user) {
    crow::json::wvalue out;out["username"]=user.username;out["role"]=user.role;out["enabled"]=user.enabled;return out;
}
crow::json::rvalue object(const crow::request& req,std::initializer_list<std::string> allowed) {
    if(req.get_header_value("Content-Type")!="application/json") throw auth::Error(400,"Expected application/json");
    auto body=crow::json::load(req.body);
    if(!body || body.t()!=crow::json::type::Object) throw auth::Error(400,"Expected a JSON object");
    for(const auto& key:body.keys())
        if(std::find(allowed.begin(),allowed.end(),key)==allowed.end()) throw auth::Error(400,"Unexpected field");
    return body;
}
std::string stringField(const crow::json::rvalue& body,const char* key) {
    if(!body.has(key) || body[key].t()!=crow::json::type::String) throw auth::Error(400,"Missing or invalid field");
    return body[key].s();
}
template<class F> crow::response authResponse(F action) {
    try {return action();}
    catch(const auth::Error& e) {return error(e.status,e.what());}
    catch(const std::invalid_argument&) {return error(400,"Invalid request");}
    catch(const std::out_of_range&) {return error(400,"Number out of range");}
    catch(const std::exception&) {return error(500,"Account operation failed");}
}
crow::json::wvalue serialize(const db::Transaction& t) {
    crow::json::wvalue row;
    row["id"]=t.id; row["name"]=t.fields.name; row["date"]=t.fields.date;
    row["amount_cents"]=t.fields.amountCents; row["category"]=t.categoryName;
    if (t.fields.categoryId) row["category_id"]=*t.fields.categoryId; else row["category_id"]=nullptr;
    return row;
}
db::TransactionInput input(const crow::request& req) {
    if (req.get_header_value("Content-Type")!="application/json") throw std::invalid_argument("Expected JSON");
    auto body=crow::json::load(req.body);
    if (!body || body.t()!=crow::json::type::Object) throw std::invalid_argument("Expected object");
    for (const auto& key:body.keys())
        if (key!="name" && key!="date" && key!="amount_cents" && key!="category_id") throw std::invalid_argument("Unknown field");
    if (!body.has("name") || body["name"].t()!=crow::json::type::String ||
        !body.has("date") || body["date"].t()!=crow::json::type::String ||
        !body.has("amount_cents") || body["amount_cents"].t()!=crow::json::type::Number ||
        body["amount_cents"].nt()==crow::json::num_type::Floating_point ||
        body["amount_cents"].d() > db::kMaxAmountCents || body["amount_cents"].d() < -db::kMaxAmountCents)
        throw std::invalid_argument("Invalid transaction types");
    db::TransactionInput value{body["name"].s(),std::nullopt,body["date"].s(),body["amount_cents"].i()};
    if (body.has("category_id") && body["category_id"].t()!=crow::json::type::Null) {
        if (body["category_id"].t()!=crow::json::type::Number ||
            body["category_id"].nt()==crow::json::num_type::Floating_point ||
            body["category_id"].d() < 1 || body["category_id"].d() > 9007199254740991.0) throw std::invalid_argument("Invalid category");
        value.categoryId=body["category_id"].i();
    }
    db::validateTransaction(value); return value;
}
int pageNumber(const char* text, int fallback) {
    if (!text) return fallback;
    std::string value(text); size_t used=0;
    if (value.empty() || value.find_first_not_of("0123456789")!=std::string::npos) throw std::invalid_argument("Invalid page");
    auto number=std::stoi(value,&used);
    if (used!=value.size()) throw std::invalid_argument("Invalid page");
    return number;
}
}
int main(int argc, char** argv) {
    try {
        if(argc==4 && std::string(argv[1])=="--set-user-password") {
            std::string password;std::getline(std::cin,password);
            auth::Store(argv[2]).resetPassword(argv[3],password);return 0;
        }
        if (argc==4 && (std::string(argv[1])=="--provision" || std::string(argv[1])=="--set-password")) {
            const bool reset = std::string(argv[1])=="--set-password";
            std::string path=argv[2], user=argv[3], password;
            if (!validUser(user)) throw std::runtime_error("Invalid username");
            auto accounts = std::filesystem::exists(path) ? loadAccounts(path) : std::map<std::string, Account>{};
            if (!reset && accounts.count(user)) throw std::runtime_error("Account already exists");
            if (reset && !accounts.count(user)) throw std::runtime_error("Account does not exist");
            std::cerr << "Password (stdin; use a hidden terminal prompt): ";
            std::getline(std::cin,password);
            if (password.size()<12 || password.size()>512) throw std::runtime_error("Password must be 12 to 512 bytes");
            unsigned char random[16];
            if (RAND_bytes(random,sizeof random)!=1) throw std::runtime_error("Random source failed");
            auto salt=hex(random,sizeof random);
            auto hash=derive(password,salt);
            auto record=user+" "+salt+" "+hash+"\n";
            std::string output=path;
            int flags=O_WRONLY|O_CREAT|O_APPEND|O_NOFOLLOW;
            if (reset) {
                accounts.at(user)={salt,hash};
                record.clear();
                for (const auto& account:accounts) record+=account.first+" "+account.second.salt+" "+account.second.hash+"\n";
                output=path+".new";
                flags=O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW;
            }
            int fd=open(output.c_str(),flags,0600);
            if (fd<0) throw std::runtime_error("Cannot open accounts file");
            auto written=write(fd,record.data(),record.size()); close(fd);
            if (written!=static_cast<ssize_t>(record.size())) throw std::runtime_error("Cannot save account");
            if (reset) std::filesystem::rename(output,path);
            return 0;
        }
        if (argc!=5) {
            std::cerr << "Usage: budgy_management DB ACCOUNTS WEB_DIRECTORY PORT\n"
                         "       budgy_management --provision ACCOUNTS USER (password on stdin)\n"
                         "       budgy_management --set-password ACCOUNTS USER (password on stdin)\n";
            return 1;
        }
        std::string database=std::filesystem::canonical(argv[1]).string();
        db::SqliteConnection check(database); check.verify();
        db::TransactionRepository(check).list("startup-check",1,0);
        auto web=std::filesystem::canonical(argv[3]);
        int port=pageNumber(argv[4],0);
        if (port<1024 || port>65535) throw std::runtime_error("Port must be 1024 to 65535");
        crow::App<Guard> app;
        auth::Store(database).initialize(argv[2]);
        budgy::finance::Store(database).initialize();
        app.get_middleware<Guard>().database=database;
        auto serve=[&](const char* file,const char* type) {
            std::ifstream stream(web/file,std::ios::binary);
            if (!stream) return error(500,"Page unavailable");
            std::ostringstream content; content << stream.rdbuf();
            crow::response res(content.str()); res.set_header("Content-Type",type); return res;
        };
        CROW_ROUTE(app,"/")([&]{return serve("index.html","text/html; charset=utf-8");});
        CROW_ROUTE(app,"/app.js")([&]{return serve("app.js","text/javascript; charset=utf-8");});
        CROW_ROUTE(app,"/style.css")([&]{return serve("style.css","text/css; charset=utf-8");});
        CROW_ROUTE(app,"/openapi.json")([&]{return serve("openapi.json","application/json");});
        CROW_ROUTE(app,"/api-docs")([&]{return serve("api.html","text/html; charset=utf-8");});
        CROW_ROUTE(app,"/api/health")([&] {
            try {db::SqliteConnection check(database);check.verify();crow::json::wvalue value;value["status"]="ok";value["service"]="budgy-cpp";return crow::response(value);}
            catch(const std::exception&) {return error(503,"Database unavailable");}
        });
        CROW_ROUTE(app,"/api/auth/register").methods(crow::HTTPMethod::POST)([&](const crow::request& req) {
            return authResponse([&] {
                auto body=object(req,{"username","password"});
                auto user=auth::Store(database).create(stringField(body,"username"),stringField(body,"password"));
                crow::response res(userJson(user));res.code=201;return res;
            });
        });
        CROW_ROUTE(app,"/api/auth/login").methods(crow::HTTPMethod::POST)([&](const crow::request& req) {
            return authResponse([&] {
                auto body=object(req,{"username","password"});
                auto login=auth::Store(database).login(stringField(body,"username"),stringField(body,"password"));
                auto value=userJson(login.user);value["token"]=login.token;value["expires_in"]=28800;
                return crow::response(value);
            });
        });
        CROW_ROUTE(app,"/api/me")([&](const crow::request& req) {
            const auto& ctx=app.get_context<Guard>(req);return userJson({ctx.user,ctx.role,true});
        });
        CROW_ROUTE(app,"/api/auth/logout").methods(crow::HTTPMethod::POST)([&](const crow::request& req) {
            return authResponse([&] {auth::Store(database).logout(app.get_context<Guard>(req).token);return crow::response(204);});
        });
        CROW_ROUTE(app,"/api/auth/password").methods(crow::HTTPMethod::POST)([&](const crow::request& req) {
            return authResponse([&] {
                auto body=object(req,{"current_password","new_password"});auto& ctx=app.get_context<Guard>(req);
                auth::Store store(database);
                auto verification=store.login(ctx.user,stringField(body,"current_password"));
                store.logout(verification.token);
                store.resetPassword(ctx.user,stringField(body,"new_password"));return crow::response(204);
            });
        });
        CROW_ROUTE(app,"/api/admin/users").methods(crow::HTTPMethod::GET,crow::HTTPMethod::POST)([&](const crow::request& req) {
            return authResponse([&] {
                auth::Store store(database);
                if(req.method==crow::HTTPMethod::GET) {
                    crow::json::wvalue::list rows;
                    for(const auto& user:store.users(pageNumber(req.url_params.get("limit"),100),pageNumber(req.url_params.get("offset"),0))) rows.push_back(userJson(user));
                    return crow::response(crow::json::wvalue(std::move(rows)));
                }
                auto body=object(req,{"username","password","role"});
                auto user=store.create(stringField(body,"username"),stringField(body,"password"),body.has("role") ? stringField(body,"role") : "user");
                crow::response res(userJson(user));res.code=201;return res;
            });
        });
        CROW_ROUTE(app,"/api/admin/users/<string>").methods(crow::HTTPMethod::PATCH)([&](const crow::request& req,std::string user) {
            return authResponse([&] {
                auto body=object(req,{"enabled"});
                if(!body.has("enabled") || (body["enabled"].t()!=crow::json::type::True && body["enabled"].t()!=crow::json::type::False)) throw auth::Error(400,"enabled must be boolean");
                auth::Store(database).setEnabled(app.get_context<Guard>(req).user,user,body["enabled"].b());return crow::response(204);
            });
        });
        CROW_ROUTE(app,"/api/categories").methods(crow::HTTPMethod::GET,crow::HTTPMethod::POST)([&](const crow::request& req) {
            return authResponse([&] {
                budgy::finance::Store store(database);const auto& user=app.get_context<Guard>(req).user;
                if(req.method==crow::HTTPMethod::GET) return crow::response(store.categories(user));
                auto body=object(req,{"name"});crow::response res(store.createCategory(user,stringField(body,"name")));res.code=201;return res;
            });
        });
        CROW_ROUTE(app,"/api/finance").methods(crow::HTTPMethod::GET,crow::HTTPMethod::PUT)([&](const crow::request& req) {
            return authResponse([&] {
                budgy::finance::Store store(database);const auto& user=app.get_context<Guard>(req).user;
                if(req.method==crow::HTTPMethod::GET) {
                    const auto* month=req.url_params.get("month");
                    return crow::response(store.summary(user,month ? month : ""));
                }
                auto body=object(req,{"month","limit_cents","category_id"});
                if(!body.has("limit_cents") || body["limit_cents"].t()!=crow::json::type::Number ||
                   body["limit_cents"].nt()==crow::json::num_type::Floating_point || body["limit_cents"].d()<0 || body["limit_cents"].d()>100000000000.0)
                    throw auth::Error(400,"limit_cents must be a nonnegative integer");
                std::optional<std::int64_t> category;
                if(body.has("category_id") && body["category_id"].t()!=crow::json::type::Null) {
                    if(body["category_id"].t()!=crow::json::type::Number || body["category_id"].nt()==crow::json::num_type::Floating_point || body["category_id"].d()<1 || body["category_id"].d()>9007199254740991.0)
                        throw auth::Error(400,"Invalid category");
                    category=body["category_id"].i();
                }
                store.budget(user,stringField(body,"month"),body["limit_cents"].i(),category);return crow::response(204);
            });
        });
        auto dispatch=[&](const crow::request& req,int64_t id) -> crow::response {
            try {
                auto& user=app.get_context<Guard>(req).user;
                db::SqliteConnection connection(database); db::TransactionRepository repo(connection);
                if (req.method==crow::HTTPMethod::GET) {
                    if (id) { auto row=repo.find(user,id); return row ? crow::response(serialize(*row)) : error(404,"Not found"); }
                    auto rows=repo.list(user,pageNumber(req.url_params.get("limit"),50),pageNumber(req.url_params.get("offset"),0));
                    crow::json::wvalue::list values;
                    for (const auto& row:rows) values.push_back(serialize(row));
                    return crow::response(crow::json::wvalue(std::move(values)));
                }
                if (req.method==crow::HTTPMethod::POST) {
                    auto fields=input(req);if(fields.categoryId) budgy::finance::Store(database).requireCategory(user,*fields.categoryId);
                    crow::response res(serialize(repo.create(user,fields))); res.code=201; return res;
                }
                if (req.method==crow::HTTPMethod::PUT) {
                    if(!repo.find(user,id)) return error(404,"Not found");
                    auto fields=input(req);if(fields.categoryId) budgy::finance::Store(database).requireCategory(user,*fields.categoryId);
                    auto row=repo.update(user,id,fields); return row ? crow::response(serialize(*row)) : error(404,"Not found");
                }
                return repo.remove(user,id) ? crow::response(204) : error(404,"Not found");
            } catch (const auth::Error& e) { return error(e.status,e.what()); }
              catch (const std::invalid_argument&) { return error(400,"Invalid request"); }
              catch (const std::out_of_range&) { return error(400,"Number out of range"); }
              catch (const std::exception&) { return error(500,"Database operation failed"); }
        };
        CROW_ROUTE(app,"/api/transactions").methods(crow::HTTPMethod::GET,crow::HTTPMethod::POST)
            ([&](const crow::request& req){return dispatch(req,0);});
        CROW_ROUTE(app,"/api/transactions/<int>").methods(crow::HTTPMethod::GET,crow::HTTPMethod::PUT,crow::HTTPMethod::DELETE)
            ([&](const crow::request& req,int64_t id){return id>0 ? dispatch(req,id) : error(404,"Not found");});
        // Explicit loopback binding; publish only through an HTTPS reverse proxy.
        app.bindaddr("127.0.0.1").port(static_cast<uint16_t>(port)).concurrency(2)
           .loglevel(crow::LogLevel::Warning).run();
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
