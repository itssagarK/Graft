#include "repo_db.h"
#include "object_store.h"

#include <algorithm>
#include <chrono>
#include <sstream>
#include <sqlite3.h>

namespace graft {
namespace vcs {

namespace {

void set_error(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

std::string col_text(sqlite3_stmt* stmt, int col) {
    const unsigned char* text = sqlite3_column_text(stmt, col);
    if (!text) return "";
    int bytes = sqlite3_column_bytes(stmt, col);
    return std::string(reinterpret_cast<const char*>(text), static_cast<size_t>(bytes));
}

class Stmt {
public:
    Stmt() = default;
    ~Stmt() { reset(); }

    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;

    bool prepare(sqlite3* db, const char* sql, std::string* err) {
        reset();
        if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK) {
            set_error(err, sqlite3_errmsg(db));
            return false;
        }
        return true;
    }

    sqlite3_stmt* get() const { return stmt_; }

    void reset() {
        if (stmt_) {
            sqlite3_finalize(stmt_);
            stmt_ = nullptr;
        }
    }

private:
    sqlite3_stmt* stmt_ = nullptr;
};

class Transaction {
public:
    explicit Transaction(sqlite3* db) : db_(db) {}
    ~Transaction() {
        if (active_ && db_) {
            sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr);
        }
    }

    bool begin(std::string* err) {
        char* errmsg = nullptr;
        if (sqlite3_exec(db_, "BEGIN IMMEDIATE;", nullptr, nullptr, &errmsg) != SQLITE_OK) {
            set_error(err, errmsg ? errmsg : sqlite3_errmsg(db_));
            sqlite3_free(errmsg);
            return false;
        }
        active_ = true;
        return true;
    }

    bool commit(std::string* err) {
        if (!active_) return false;
        char* errmsg = nullptr;
        if (sqlite3_exec(db_, "COMMIT;", nullptr, nullptr, &errmsg) != SQLITE_OK) {
            set_error(err, errmsg ? errmsg : sqlite3_errmsg(db_));
            sqlite3_free(errmsg);
            return false;
        }
        active_ = false;
        return true;
    }

private:
    sqlite3* db_ = nullptr;
    bool active_ = false;
};

} // namespace

RepoDb::~RepoDb() {
    close();
}

bool RepoDb::open(const std::filesystem::path& db_path, std::string* err) {
    close();

    std::error_code ec;
    if (db_path.has_parent_path()) {
        std::filesystem::create_directories(db_path.parent_path(), ec);
        if (ec) {
            set_error(err, "Failed to create database directory: " + ec.message());
            return false;
        }
    }

    const std::string utf8_path = db_path.u8string();
    int rc = sqlite3_open_v2(
        utf8_path.c_str(),
        &db_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
        nullptr
    );
    if (rc != SQLITE_OK) {
        set_error(err, db_ ? sqlite3_errmsg(db_) : "Failed to open SQLite database");
        close();
        return false;
    }

    sqlite3_busy_timeout(db_, 5000);
    if (!exec_sql("PRAGMA journal_mode=WAL;", err)) return false;
    if (!exec_sql("PRAGMA foreign_keys=ON;", err)) return false;
    return true;
}

void RepoDb::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool RepoDb::exec_sql(const char* sql, std::string* err) const {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }
    char* errmsg = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        set_error(err, errmsg ? errmsg : sqlite3_errmsg(db_));
        sqlite3_free(errmsg);
        return false;
    }
    return true;
}

bool RepoDb::init_schema(const std::string& default_branch, std::string* err) {
    static constexpr const char* kSchemaSql = R"sql(
        CREATE TABLE IF NOT EXISTS branches (
            name       TEXT PRIMARY KEY,
            head_id    TEXT,
            updated_at INTEGER NOT NULL
        );

        CREATE TABLE IF NOT EXISTS commits (
            id         TEXT PRIMARY KEY,
            tree_id    TEXT NOT NULL,
            parent_id  TEXT,
            branch     TEXT NOT NULL,
            author     TEXT NOT NULL,
            message    TEXT NOT NULL,
            created_at INTEGER NOT NULL
        );

        CREATE INDEX IF NOT EXISTS idx_commits_branch_time
            ON commits(branch, created_at DESC);

        CREATE TABLE IF NOT EXISTS tree_entries (
            tree_id    TEXT NOT NULL,
            path       TEXT NOT NULL,
            blob_hash  TEXT NOT NULL,
            size_bytes INTEGER NOT NULL,
            mode       INTEGER NOT NULL,
            PRIMARY KEY (tree_id, path)
        );

        CREATE TABLE IF NOT EXISTS meta (
            key   TEXT PRIMARY KEY,
            value TEXT NOT NULL
        );
    )sql";

    if (!exec_sql(kSchemaSql, err)) return false;

    std::string existing_version;
    if (!get_meta("schema_version", existing_version)) {
        if (!set_meta("schema_version", std::to_string(kSchemaVersion), err)) return false;
    }

    std::string existing_head;
    if (!get_meta("HEAD", existing_head)) {
        if (!set_meta("HEAD", default_branch, err)) return false;
    }

    BranchInfo branch_info;
    if (!get_branch(default_branch, branch_info)) {
        if (!create_branch(default_branch, "", now_ms(), err)) return false;
    }

    return true;
}

bool RepoDb::put_tree(const std::string& tree_id,
                      const std::vector<TreeEntry>& entries,
                      std::string* err) {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Transaction tx(db_);
    if (!tx.begin(err)) return false;

    Stmt stmt;
    if (!stmt.prepare(db_,
        "INSERT OR REPLACE INTO tree_entries (tree_id, path, blob_hash, size_bytes, mode) "
        "VALUES (?1, ?2, ?3, ?4, ?5);", err)) {
        return false;
    }

    for (const auto& entry : entries) {
        sqlite3_reset(stmt.get());
        sqlite3_clear_bindings(stmt.get());
        sqlite3_bind_text(stmt.get(), 1, tree_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 2, entry.path.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 3, entry.blob_hash.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt.get(), 4, static_cast<sqlite3_int64>(entry.size_bytes));
        sqlite3_bind_int(stmt.get(), 5, static_cast<int>(entry.mode));

        if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
            set_error(err, sqlite3_errmsg(db_));
            return false;
        }
    }

    return tx.commit(err);
}

bool RepoDb::get_tree(const std::string& tree_id,
                      std::vector<TreeEntry>& out_entries,
                      std::string* err) const {
    out_entries.clear();
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "SELECT path, blob_hash, size_bytes, mode "
        "FROM tree_entries WHERE tree_id = ?1 ORDER BY path ASC;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, tree_id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        TreeEntry entry;
        entry.path = col_text(stmt.get(), 0);
        entry.blob_hash = col_text(stmt.get(), 1);
        entry.size_bytes = static_cast<uint64_t>(sqlite3_column_int64(stmt.get(), 2));
        entry.mode = static_cast<uint32_t>(sqlite3_column_int(stmt.get(), 3));
        out_entries.push_back(std::move(entry));
    }

    if (rc != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    return true;
}

bool RepoDb::create_commit(const CommitMeta& commit,
                           bool update_branch_head,
                           std::string* err) {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Transaction tx(db_);
    if (!tx.begin(err)) return false;

    Stmt stmt;
    if (!stmt.prepare(db_,
        "INSERT INTO commits (id, tree_id, parent_id, branch, author, message, created_at) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7);", err)) {
        return false;
    }

    sqlite3_bind_text(stmt.get(), 1, commit.id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, commit.tree_id.c_str(), -1, SQLITE_TRANSIENT);
    if (commit.parent_id.empty()) {
        sqlite3_bind_null(stmt.get(), 3);
    } else {
        sqlite3_bind_text(stmt.get(), 3, commit.parent_id.c_str(), -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_text(stmt.get(), 4, commit.branch.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 5, commit.author.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 6, commit.message.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt.get(), 7, commit.created_at_ms);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }

    if (update_branch_head && !commit.branch.empty()) {
        Stmt branch_stmt;
        if (!branch_stmt.prepare(db_,
            "INSERT INTO branches (name, head_id, updated_at) VALUES (?1, ?2, ?3) "
            "ON CONFLICT(name) DO UPDATE SET head_id = excluded.head_id, updated_at = excluded.updated_at;",
            err)) {
            return false;
        }
        sqlite3_bind_text(branch_stmt.get(), 1, commit.branch.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(branch_stmt.get(), 2, commit.id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(branch_stmt.get(), 3, commit.created_at_ms);

        if (sqlite3_step(branch_stmt.get()) != SQLITE_DONE) {
            set_error(err, sqlite3_errmsg(db_));
            return false;
        }
    }

    return tx.commit(err);
}

bool RepoDb::get_commit(const std::string& commit_id,
                        CommitMeta& out_commit,
                        std::string* err) const {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "SELECT id, tree_id, parent_id, branch, author, message, created_at "
        "FROM commits WHERE id = ?1;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, commit_id.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) {
        out_commit.id = col_text(stmt.get(), 0);
        out_commit.tree_id = col_text(stmt.get(), 1);
        out_commit.parent_id = col_text(stmt.get(), 2);
        out_commit.branch = col_text(stmt.get(), 3);
        out_commit.author = col_text(stmt.get(), 4);
        out_commit.message = col_text(stmt.get(), 5);
        out_commit.created_at_ms = sqlite3_column_int64(stmt.get(), 6);
        return true;
    }

    set_error(err, rc == SQLITE_DONE ? "Commit not found: " + commit_id : sqlite3_errmsg(db_));
    return false;
}

bool RepoDb::list_commits(const std::string& branch,
                          int limit,
                          int offset,
                          std::vector<CommitMeta>& out_commits,
                          std::string* err) const {
    out_commits.clear();
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    if (limit <= 0) limit = 50;
    if (offset < 0) offset = 0;

    Stmt stmt;
    if (branch.empty()) {
        if (!stmt.prepare(db_,
            "SELECT id, tree_id, parent_id, branch, author, message, created_at "
            "FROM commits ORDER BY created_at DESC, rowid DESC LIMIT ?1 OFFSET ?2;", err)) {
            return false;
        }
        sqlite3_bind_int(stmt.get(), 1, limit);
        sqlite3_bind_int(stmt.get(), 2, offset);
    } else {
        if (!stmt.prepare(db_,
            "SELECT id, tree_id, parent_id, branch, author, message, created_at "
            "FROM commits WHERE branch = ?1 ORDER BY created_at DESC, rowid DESC LIMIT ?2 OFFSET ?3;", err)) {
            return false;
        }
        sqlite3_bind_text(stmt.get(), 1, branch.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt.get(), 2, limit);
        sqlite3_bind_int(stmt.get(), 3, offset);
    }

    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        CommitMeta c;
        c.id = col_text(stmt.get(), 0);
        c.tree_id = col_text(stmt.get(), 1);
        c.parent_id = col_text(stmt.get(), 2);
        c.branch = col_text(stmt.get(), 3);
        c.author = col_text(stmt.get(), 4);
        c.message = col_text(stmt.get(), 5);
        c.created_at_ms = sqlite3_column_int64(stmt.get(), 6);
        out_commits.push_back(std::move(c));
    }

    if (rc != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    return true;
}

bool RepoDb::create_branch(const std::string& name,
                           const std::string& head_id,
                           int64_t updated_at_ms,
                           std::string* err) {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "INSERT INTO branches (name, head_id, updated_at) VALUES (?1, ?2, ?3);", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, name.c_str(), -1, SQLITE_TRANSIENT);
    if (head_id.empty()) {
        sqlite3_bind_null(stmt.get(), 2);
    } else {
        sqlite3_bind_text(stmt.get(), 2, head_id.c_str(), -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_int64(stmt.get(), 3, updated_at_ms);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    return true;
}

bool RepoDb::delete_branch(const std::string& name, std::string* err) {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_, "DELETE FROM branches WHERE name = ?1;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, name.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    if (sqlite3_changes(db_) == 0) {
        set_error(err, "Branch not found: " + name);
        return false;
    }
    return true;
}

bool RepoDb::get_branch(const std::string& name,
                        BranchInfo& out_branch,
                        std::string* err) const {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "SELECT name, head_id, updated_at FROM branches WHERE name = ?1;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, name.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) {
        out_branch.name = col_text(stmt.get(), 0);
        out_branch.head_id = col_text(stmt.get(), 1);
        out_branch.updated_at_ms = sqlite3_column_int64(stmt.get(), 2);
        return true;
    }

    set_error(err, rc == SQLITE_DONE ? "Branch not found: " + name : sqlite3_errmsg(db_));
    return false;
}

bool RepoDb::set_branch_head(const std::string& name,
                             const std::string& head_id,
                             int64_t updated_at_ms,
                             std::string* err) {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "UPDATE branches SET head_id = ?2, updated_at = ?3 WHERE name = ?1;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, name.c_str(), -1, SQLITE_TRANSIENT);
    if (head_id.empty()) {
        sqlite3_bind_null(stmt.get(), 2);
    } else {
        sqlite3_bind_text(stmt.get(), 2, head_id.c_str(), -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_int64(stmt.get(), 3, updated_at_ms);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    if (sqlite3_changes(db_) == 0) {
        set_error(err, "Branch not found: " + name);
        return false;
    }
    return true;
}

bool RepoDb::list_branches(std::vector<BranchInfo>& out_branches, std::string* err) const {
    out_branches.clear();
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "SELECT name, head_id, updated_at FROM branches ORDER BY name ASC;", err)) {
        return false;
    }

    int rc = SQLITE_OK;
    while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
        BranchInfo b;
        b.name = col_text(stmt.get(), 0);
        b.head_id = col_text(stmt.get(), 1);
        b.updated_at_ms = sqlite3_column_int64(stmt.get(), 2);
        out_branches.push_back(std::move(b));
    }

    if (rc != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    return true;
}

bool RepoDb::set_meta(const std::string& key, const std::string& value, std::string* err) {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_,
        "INSERT INTO meta (key, value) VALUES (?1, ?2) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, key.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, value.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        set_error(err, sqlite3_errmsg(db_));
        return false;
    }
    return true;
}

bool RepoDb::get_meta(const std::string& key, std::string& out_value, std::string* err) const {
    if (!db_) {
        set_error(err, "Database is not open");
        return false;
    }

    Stmt stmt;
    if (!stmt.prepare(db_, "SELECT value FROM meta WHERE key = ?1;", err)) {
        return false;
    }
    sqlite3_bind_text(stmt.get(), 1, key.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt.get());
    if (rc == SQLITE_ROW) {
        out_value = col_text(stmt.get(), 0);
        return true;
    }
    set_error(err, rc == SQLITE_DONE ? "Meta key not found: " + key : sqlite3_errmsg(db_));
    return false;
}

bool RepoDb::set_head_ref(const std::string& head_ref, std::string* err) {
    return set_meta("HEAD", head_ref, err);
}

bool RepoDb::get_head_ref(std::string& out_head_ref, std::string* err) const {
    return get_meta("HEAD", out_head_ref, err);
}

std::string RepoDb::compute_tree_id(std::vector<TreeEntry> entries) {
    std::sort(entries.begin(), entries.end(), [](const TreeEntry& a, const TreeEntry& b) {
        return a.path < b.path;
    });

    std::ostringstream oss;
    for (const auto& e : entries) {
        oss << e.mode << ' ' << e.blob_hash << ' ' << e.size_bytes << ' ' << e.path << '\n';
    }
    return ObjectStore::compute_sha256(oss.str());
}

std::string RepoDb::compute_commit_id(const std::string& tree_id,
                                      const std::string& parent_id,
                                      const std::string& message,
                                      int64_t created_at_ms) {
    std::ostringstream oss;
    oss << tree_id << '\n'
        << parent_id << '\n'
        << created_at_ms << '\n'
        << message;
    return ObjectStore::compute_sha256(oss.str());
}

} // namespace vcs
} // namespace graft
