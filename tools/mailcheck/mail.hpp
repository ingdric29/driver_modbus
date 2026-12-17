#pragma once
#include <curl/curl.h>
#include <string>
#include <ctime>
#include <vector>
using std::string;
struct Settings {
    string host, security = "tls", user, pass, from, to;
    bool explicitFrom = false;
    int port = 465, timeout = 6;
};
struct Result {
    int port = 0, code = 0, transport = 0;
    long smtp = 0;
    long networkError = 0;
    double dns = 0, tcp = 0, tls = 0, total = 0;
    string phase = "CONEXION", capabilities, security;
    string extended, reply;
    bool greeting = false, mailAccepted = false, recipientAccepted = false;
    bool authenticated = false;
};
Result probe(const Settings &, const string &);
int number(const string &, int, int);
void endpoint(Settings &, string);
void load(Settings &, const string &);
void identity(Settings &, const string &);
void password(Settings &);
bool useUserAsSender(const Settings &);
void validate(const Settings &, const string &);
string root();
struct Report {
    std::time_t started = std::time(nullptr);
    string host, mode;
    std::vector<Result> rows;
    int status = 0;
};
void display(const Report &, bool);
void save(const Report &, string, string);
struct Diagnosis {
    string title, description, causes, advice;
};
Diagnosis diagnose(const Result &);
struct LocalError {
    int code;
    const char *reason;
};
bool showHelp(const string &);
void helpMenu();
