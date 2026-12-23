#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <sqlite3.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <limits>
#include <algorithm>
#include <ctime>
#include <cstdlib>

#pragma comment(lib, "bcrypt.lib")
using namespace std;

static sqlite3* db = nullptr;

string input(const string& prompt) {
    cout << prompt;
    string s; getline(cin, s); return s;
}
int number(const string& prompt) {
    while (true) {
        string s = input(prompt);
        try { size_t p; int n = stoi(s, &p); if (p == s.size()) return n; } catch (...) {}
        cout << "Informe um numero inteiro valido.\n";
    }
}
double money(const string& prompt) {
    while (true) {
        string s = input(prompt);
        replace(s.begin(), s.end(), ',', '.');
        try { size_t p; double n = stod(s, &p); if (p == s.size() && n >= 0) return n; } catch (...) {}
        cout << "Informe um valor valido.\n";
    }
}
void pause() { cout << "\nPressione ENTER para continuar..."; string s; getline(cin, s); }
void execSql(const char* sql) {
    char* err = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &err) != SQLITE_OK) {
        cerr << "Erro no banco de dados: " << (err ? err : "desconhecido") << "\n";
        sqlite3_free(err);
    }
}
bool queryOne(const string& sql, vector<string>& values) {
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) return false;
    bool ok = sqlite3_step(st) == SQLITE_ROW;
    if (ok) for (int i=0; i<sqlite3_column_count(st); ++i) {
        const unsigned char* t = sqlite3_column_text(st, i);
        values.push_back(t ? reinterpret_cast<const char*>(t) : "");
    }
    sqlite3_finalize(st); return ok;
}
bool run(const string& sql, const vector<string>& vals = {}) {
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) {
        cerr << "Falha ao preparar comando SQL.\n"; return false;
    }
    for (int i=0; i<(int)vals.size(); ++i)
        sqlite3_bind_text(st, i+1, vals[i].c_str(), -1, SQLITE_TRANSIENT);
    bool ok = sqlite3_step(st) == SQLITE_DONE;
    if (!ok) cerr << "Falha ao gravar: " << sqlite3_errmsg(db) << "\n";
    sqlite3_finalize(st); return ok;
}
string hex(const vector<unsigned char>& v) {
    stringstream ss; ss << hex << setfill('0');
    for (auto b : v) ss << setw(2) << (int)b;
    return ss.str();
}
bool hashPassword(const string& password, string& saltHex, string& hashHex) {
    vector<unsigned char> salt(16), hash(32);
    if (BCryptGenRandom(nullptr, salt.data(), (ULONG)salt.size(), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return false;
    if (BCryptDeriveKeyPBKDF2(BCRYPT_SHA256_ALGORITHM,
        (PUCHAR)password.data(), (ULONG)password.size(),
        salt.data(), (ULONG)salt.size(), 200000,
        hash.data(), (ULONG)hash.size(), 0) != 0) return false;
    saltHex = ::hex(salt); hashHex = ::hex(hash); return true;
}
string hexToBytes(const string& h) {
    string out;
    for (size_t i=0; i+1<h.size(); i+=2) {
        unsigned int x=0; stringstream ss; ss << std::hex << h.substr(i,2); ss >> x; out.push_back((char)x);
    }
    return out;
}
bool verifyPassword(const string& password, const string& saltHex, const string& expectedHex) {
    string salt = hexToBytes(saltHex);
    vector<unsigned char> hash(32);
    if (BCryptDeriveKeyPBKDF2(BCRYPT_SHA256_ALGORITHM,
        (PUCHAR)password.data(), (ULONG)password.size(),
        (PUCHAR)salt.data(), (ULONG)salt.size(), 200000,
        hash.data(), (ULONG)hash.size(), 0) != 0) return false;
    string actual = ::hex(hash);
    if (actual.size()!=expectedHex.size()) return false;
    unsigned char diff=0;
    for (size_t i=0;i<actual.size();++i) diff |= (unsigned char)(actual[i]^expectedHex[i]);
    return diff==0;
}
void initDb() {
    execSql("PRAGMA foreign_keys=ON;");
    execSql("PRAGMA journal_mode=WAL;");
    execSql("CREATE TABLE IF NOT EXISTS users("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, username TEXT UNIQUE NOT NULL,"
            "salt TEXT NOT NULL, passhash TEXT NOT NULL, role TEXT NOT NULL, active INTEGER NOT NULL DEFAULT 1);");
    execSql("CREATE TABLE IF NOT EXISTS owners("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, document TEXT, phone TEXT, email TEXT);");
    execSql("CREATE TABLE IF NOT EXISTS horses("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, owner_id INTEGER NOT NULL REFERENCES owners(id),"
            "name TEXT NOT NULL, breed TEXT, sex TEXT, birth_date TEXT, registration TEXT, notes TEXT);");
    execSql("CREATE TABLE IF NOT EXISTS procedures("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, horse_id INTEGER NOT NULL REFERENCES horses(id),"
            "date TEXT NOT NULL, kind TEXT NOT NULL, description TEXT, veterinarian TEXT,"
            "status TEXT, return_date TEXT, value REAL NOT NULL DEFAULT 0);");
    execSql("CREATE TABLE IF NOT EXISTS audit("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, username TEXT, action TEXT, created_at TEXT DEFAULT CURRENT_TIMESTAMP);");
    vector<string> exists;
    if (!queryOne("SELECT username FROM users WHERE username='admin';", exists)) {
        string s,h; hashPassword("Trocar@123",s,h);
        run("INSERT INTO users(username,salt,passhash,role,active) VALUES(?,?,?,?,1);",
            {"admin",s,h,"ADMIN"});
    }
}
void audit(const string& user, const string& action) {
    run("INSERT INTO audit(username,action) VALUES(?,?);", {user,action});
}
bool login(string& user, string& role) {
    cout << "\n=== ACESSO AO SISTEMA ===\n";
    for (int attempt=0; attempt<3; ++attempt) {
        user=input("Usuario: "); string pass=input("Senha: ");
        sqlite3_stmt* st=nullptr;
        sqlite3_prepare_v2(db,"SELECT salt,passhash,role FROM users WHERE username=? AND active=1;",-1,&st,nullptr);
        sqlite3_bind_text(st,1,user.c_str(),-1,SQLITE_TRANSIENT);
        bool ok=false;
        if (sqlite3_step(st)==SQLITE_ROW) {
            string salt=(const char*)sqlite3_column_text(st,0);
            string hash=(const char*)sqlite3_column_text(st,1);
            role=(const char*)sqlite3_column_text(st,2);
            ok=verifyPassword(pass,salt,hash);
        }
        sqlite3_finalize(st);
        if (ok) { audit(user,"LOGIN"); return true; }
        cout << "Credenciais invalidas. Tentativas restantes: " << 2-attempt << "\n";
    }
    return false;
}
bool adminOnly(const string& role) {
    if (role=="ADMIN") return true;
    cout << "Acesso permitido somente ao administrador.\n"; return false;
}
void addUser() {
    cout << "\n--- CRIAR USUARIO ---\n";
    string u=input("Nome de usuario: "), p=input("Senha (minimo 10 caracteres): ");
    if (u.empty() || p.size()<10) { cout<<"Usuario invalido ou senha curta.\n"; return; }
    string role=input("Perfil (ADMIN/VETERINARIO/ATENDENTE): ");
    if(role!="ADMIN" && role!="VETERINARIO" && role!="ATENDENTE"){cout<<"Perfil invalido.\n";return;}
    string s,h; if(!hashPassword(p,s,h)){cout<<"Nao foi possivel proteger a senha.\n";return;}
    if(run("INSERT INTO users(username,salt,passhash,role,active) VALUES(?,?,?,?,1);",{u,s,h,role}))
        cout<<"Usuario criado.\n";
}
void changePassword(const string& user) {
    string p=input("Nova senha (minimo 10 caracteres): ");
    if(p.size()<10){cout<<"A senha precisa ter ao menos 10 caracteres.\n";return;}
    string s,h; if(!hashPassword(p,s,h)){cout<<"Erro ao gerar hash.\n";return;}
    run("UPDATE users SET salt=?,passhash=? WHERE username=?;",{s,h,user});
    cout<<"Senha atualizada.\n";
}
void addOwner() {
    string n=input("Nome completo: "); if(n.empty()){cout<<"Nome obrigatorio.\n";return;}
    run("INSERT INTO owners(name,document,phone,email) VALUES(?,?,?,?);",
        {n,input("CPF/CNPJ: "),input("Telefone: "),input("E-mail: ")});
    cout<<"Proprietario cadastrado. ID: "<<sqlite3_last_insert_rowid(db)<<"\n";
}
void listOwners() {
    sqlite3_stmt* st=nullptr;
    sqlite3_prepare_v2(db,"SELECT id,name,document,phone,email FROM owners ORDER BY name;",-1,&st,nullptr);
    cout<<"\nID | PROPRIETARIO | DOCUMENTO | TELEFONE | EMAIL\n";
    while(sqlite3_step(st)==SQLITE_ROW) {
        cout<<sqlite3_column_int(st,0)<<" | "<<sqlite3_column_text(st,1)<<" | "
            <<sqlite3_column_text(st,2)<<" | "<<sqlite3_column_text(st,3)<<" | "
            <<sqlite3_column_text(st,4)<<"\n";
    } sqlite3_finalize(st);
}
void addHorse() {
    listOwners(); int id=number("\nID do proprietario: ");
    vector<string> v; if(!queryOne("SELECT id FROM owners WHERE id="+to_string(id)+";",v)){cout<<"Proprietario nao encontrado.\n";return;}
    string n=input("Nome do equino: "); if(n.empty()){cout<<"Nome obrigatorio.\n";return;}
    run("INSERT INTO horses(owner_id,name,breed,sex,birth_date,registration,notes) VALUES(?,?,?,?,?,?,?);",
        {to_string(id),n,input("Raca: "),input("Sexo: "),input("Nascimento (DD/MM/AAAA): "),
         input("Registro/passaporte: "),input("Observacoes: ")});
    cout<<"Equino cadastrado. ID: "<<sqlite3_last_insert_rowid(db)<<"\n";
}
void listHorses() {
    sqlite3_stmt* st=nullptr;
    const char* sql="SELECT h.id,h.name,h.breed,h.sex,o.name FROM horses h JOIN owners o ON o.id=h.owner_id ORDER BY h.name;";
    sqlite3_prepare_v2(db,sql,-1,&st,nullptr);
    cout<<"\nID | EQUINO | RACA | SEXO | PROPRIETARIO\n";
    while(sqlite3_step(st)==SQLITE_ROW)
        cout<<sqlite3_column_int(st,0)<<" | "<<sqlite3_column_text(st,1)<<" | "
            <<sqlite3_column_text(st,2)<<" | "<<sqlite3_column_text(st,3)<<" | "
            <<sqlite3_column_text(st,4)<<"\n";
    sqlite3_finalize(st);
}
void addProcedure() {
    listHorses(); int id=number("\nID do equino: ");
    vector<string> v; if(!queryOne("SELECT id FROM horses WHERE id="+to_string(id)+";",v)){cout<<"Equino nao encontrado.\n";return;}
    string date=input("Data (DD/MM/AAAA): "), kind=input("Tipo (US, inseminacao, coleta, transferencia embrionaria etc.): ");
    string desc=input("Descricao/observacoes: "), vet=input("Veterinario responsavel: ");
    string status=input("Resultado/status: "), ret=input("Data de retorno (opcional): ");
    double val=money("Valor (R$): ");
    run("INSERT INTO procedures(horse_id,date,kind,description,veterinarian,status,return_date,value) VALUES(?,?,?,?,?,?,?,?);",
        {to_string(id),date,kind,desc,vet,status,ret,to_string(val)});
    cout<<"Procedimento registrado. ID: "<<sqlite3_last_insert_rowid(db)<<"\n";
}
void history() {
    listHorses(); int id=number("\nID do equino para consultar historico: ");
    sqlite3_stmt* st=nullptr;
    sqlite3_prepare_v2(db,"SELECT date,kind,description,veterinarian,status,return_date,value FROM procedures WHERE horse_id=? ORDER BY id DESC;",-1,&st,nullptr);
    sqlite3_bind_int(st,1,id); bool found=false;
    while(sqlite3_step(st)==SQLITE_ROW) {
        found=true;
        cout<<"\nData: "<<sqlite3_column_text(st,0)<<"\nTipo: "<<sqlite3_column_text(st,1)
            <<"\nDescricao: "<<sqlite3_column_text(st,2)<<"\nVeterinario: "<<sqlite3_column_text(st,3)
            <<"\nStatus: "<<sqlite3_column_text(st,4)<<"\nRetorno: "<<sqlite3_column_text(st,5)
            <<"\nValor: R$ "<<fixed<<setprecision(2)<<sqlite3_column_double(st,6)<<"\n";
    }
    if(!found) cout<<"Nenhum procedimento encontrado para este equino.\n";
    sqlite3_finalize(st);
}
void dashboard() {
    auto count=[](const char* table) {
        sqlite3_stmt* st=nullptr; string sql=string("SELECT COUNT(*) FROM ")+table;
        sqlite3_prepare_v2(db,sql.c_str(),-1,&st,nullptr); int n=0;
        if(sqlite3_step(st)==SQLITE_ROW)n=sqlite3_column_int(st,0);
        sqlite3_finalize(st); return n;
    };
    cout<<"\n=== PAINEL DA CLINICA ===\n"
        <<"Proprietarios: "<<count("owners")<<"\nEquinos: "<<count("horses")
        <<"\nProcedimentos: "<<count("procedures")<<"\nUsuarios: "<<count("users")<<"\n";
}
int main() {
    SetConsoleOutputCP(CP_UTF8); SetConsoleCP(CP_UTF8);
    CreateDirectoryA("dados",nullptr);
    if(sqlite3_open("dados\\clinica_equinos.db",&db)!=SQLITE_OK) {
        cerr<<"Nao foi possivel abrir o banco SQLite.\n"; return 1;
    }
    initDb();
    cout<<"====================================================\n";
    cout<<" CONTROLE CLINICA EQUINA | GESTAO REPRODUTIVA\n";
    cout<<"====================================================\n";
    cout<<"Primeiro acesso: admin / Trocar@123\n";
    cout<<"Altere a senha imediatamente no menu de seguranca.\n";
    string user,role;
    if(!login(user,role)){cout<<"Acesso bloqueado.\n";sqlite3_close(db);return 0;}
    int op=0;
    do {
        cout<<"\n===== MENU PRINCIPAL ["<<user<<" - "<<role<<"] =====\n"
            <<"1 - Painel geral\n2 - Cadastrar proprietario\n3 - Listar proprietarios\n"
            <<"4 - Cadastrar equino\n5 - Listar equinos\n6 - Registrar procedimento reprodutivo\n"
            <<"7 - Historico reprodutivo do equino\n8 - Alterar minha senha\n";
        if(role=="ADMIN") cout<<"9 - Criar usuario\n";
        cout<<"0 - Sair\n";
        op=number("Opcao: ");
        switch(op) {
            case 1: dashboard(); pause(); break;
            case 2: if(role=="ADMIN"||role=="ATENDENTE") addOwner(); else cout<<"Sem permissao.\n"; pause(); break;
            case 3: listOwners(); pause(); break;
            case 4: if(role=="ADMIN"||role=="ATENDENTE"||role=="VETERINARIO") addHorse(); else cout<<"Sem permissao.\n"; pause(); break;
            case 5: listHorses(); pause(); break;
            case 6: if(role=="ADMIN"||role=="VETERINARIO") addProcedure(); else cout<<"Sem permissao.\n"; pause(); break;
            case 7: history(); pause(); break;
            case 8: changePassword(user); pause(); break;
            case 9: if(adminOnly(role)) addUser(); pause(); break;
            case 0: audit(user,"LOGOUT"); cout<<"Encerrando. Banco salvo.\n"; break;
            default: cout<<"Opcao invalida.\n"; pause();
        }
    } while(op!=0);
    sqlite3_close(db); return 0;
}
