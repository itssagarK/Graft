#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "object_store.h"
#include "repo_db.h"

namespace fs = std::filesystem;
using graft::vcs::BranchInfo;
using graft::vcs::CommitMeta;
using graft::vcs::ObjectStore;
using graft::vcs::RepoDb;
using graft::vcs::TreeEntry;

static int g_run = 0;
static int g_pass = 0;

#define CHECK(expr, msg) do { \
    ++g_run; \
    if (!(expr)) { \
        std::cerr << "FAIL: " << msg << " (" << #expr << ") at line " << __LINE__ << "\n"; \
        return false; \
    } \
    ++g_pass; \
} while (0)

static fs::path make_temp_repo(const std::string& tag) {
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path dir = fs::temp_directory_path() / ("graft_vcs_test_" + tag + "_" + std::to_string(stamp));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

static bool test_sha256_known_vector() {
    const std::string digest = ObjectStore::compute_sha256("abc");
    CHECK(digest == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256('abc') must match NIST vector");
    CHECK(ObjectStore::is_valid_object_id(digest), "digest must be valid ObjectId");
    CHECK(!ObjectStore::is_valid_object_id("../etc/passwd"), "path traversal must be rejected");
    CHECK(!ObjectStore::is_valid_object_id("ABCDEF"), "short uppercase must be rejected");
    return true;
}

static bool test_blob_roundtrip_dedup_and_compression() {
    fs::path dir = make_temp_repo("blob");
    ObjectStore store(dir);
    std::string err;
    CHECK(store.init(&err), "ObjectStore::init succeeds");

    // Repetitive text should compress well below original size.
    std::string payload;
    for (int i = 0; i < 500; ++i) payload += "graft-vcs-content-addressed-line\n";
    std::vector<uint8_t> raw(payload.begin(), payload.end());

    std::string hash1, hash2;
    CHECK(store.put_blob(raw, hash1, &err), "first put_blob succeeds");
    CHECK(store.exists(hash1), "stored object exists on disk");

    const auto obj_file = store.object_path(hash1);
    const uint64_t stored_size = fs::file_size(obj_file);
    CHECK(stored_size < raw.size(), "zlib-compressed object must be smaller than repetitive input");

    // Deduplication: writing the same bytes again gives identical hash & single file.
    CHECK(store.put_blob(raw, hash2, &err), "second put_blob succeeds");
    CHECK(hash1 == hash2, "identical content produces identical hash");

    // Roundtrip read & SHA-256 verification.
    std::vector<uint8_t> read_back;
    CHECK(store.get_blob(hash1, read_back, &err), "get_blob succeeds");
    CHECK(read_back == raw, "decompressed blob matches original bytes");

    // Empty blob roundtrip.
    std::vector<uint8_t> empty_in, empty_out;
    std::string empty_hash;
    CHECK(store.put_blob(empty_in, empty_hash, &err), "empty put_blob succeeds");
    CHECK(store.get_blob(empty_hash, empty_out, &err), "empty get_blob succeeds");
    CHECK(empty_out.empty(), "empty blob roundtrip is empty");

    // put_file roundtrip + missing file error.
    fs::path sample = dir / "hello.txt";
    {
        std::ofstream f(sample, std::ios::binary);
        f << "hello from file";
    }
    std::string file_hash;
    uint64_t file_size = 0;
    CHECK(store.put_file(sample, file_hash, &file_size, &err), "put_file succeeds");
    CHECK(file_size == 15, "put_file reports exact byte count");
    CHECK(!store.put_file(dir / "missing.txt", file_hash, nullptr, &err), "missing file returns false");

    // Corrupt object detection: flip a byte near the end of the stored file.
    {
        std::fstream corrupt(obj_file, std::ios::binary | std::ios::in | std::ios::out);
        corrupt.seekg(-1, std::ios::end);
        char b = 0;
        corrupt.get(b);
        corrupt.seekp(-1, std::ios::end);
        corrupt.put(static_cast<char>(b ^ 0xFF));
    }
    std::vector<uint8_t> corrupt_out;
    CHECK(!store.get_blob(hash1, corrupt_out, &err), "corrupted object must fail verification");

    std::error_code ec;
    fs::remove_all(dir, ec);
    return true;
}

static bool test_sqlite_schema_trees_commits_branches_and_reopen() {
    fs::path dir = make_temp_repo("db");
    fs::path db_path = dir / ".graft-vcs" / "repo.sqlite";
    std::string err;

    std::string tree_id_1, commit_id_1, commit_id_2;

    {
        RepoDb db;
        CHECK(db.open(db_path, &err), "RepoDb::open succeeds");
        CHECK(db.init_schema("main", &err), "RepoDb::init_schema succeeds");

        std::string version, head;
        CHECK(db.get_meta("schema_version", version, &err) && version == "1", "schema_version == 1");
        CHECK(db.get_head_ref(head, &err) && head == "main", "HEAD defaults to main");

        TreeEntry a{"src/a.cpp", ObjectStore::compute_sha256("a"), 1, 0100644};
        TreeEntry b{"src/b.cpp", ObjectStore::compute_sha256("b"), 1, 0100644};

        // Tree id must be deterministic regardless of entry order.
        std::string tid_ab = RepoDb::compute_tree_id({a, b});
        std::string tid_ba = RepoDb::compute_tree_id({b, a});
        CHECK(tid_ab == tid_ba, "compute_tree_id must be order-independent");
        tree_id_1 = tid_ab;

        CHECK(db.put_tree(tree_id_1, {b, a}, &err), "put_tree succeeds");

        commit_id_1 = RepoDb::compute_commit_id(tree_id_1, "", "initial commit", 1000);
        CommitMeta c1{commit_id_1, tree_id_1, "", "main", "alice", "initial commit", 1000};
        CHECK(db.create_commit(c1, true, &err), "create_commit c1 succeeds");

        commit_id_2 = RepoDb::compute_commit_id(tree_id_1, commit_id_1, "second commit", 2000);
        CommitMeta c2{commit_id_2, tree_id_1, commit_id_1, "main", "alice", "second commit", 2000};
        CHECK(db.create_commit(c2, true, &err), "create_commit c2 succeeds");

        CHECK(db.create_branch("feature/test", commit_id_2, 2000, &err), "create_branch succeeds");
        CHECK(db.set_head_ref("feature/test", &err), "set_head_ref succeeds");

        db.close();
    }

    // Reopen from disk and confirm persistence.
    {
        RepoDb db;
        CHECK(db.open(db_path, &err), "RepoDb reopen succeeds");

        std::string head;
        CHECK(db.get_head_ref(head, &err) && head == "feature/test", "HEAD persists across reopen");

        std::vector<TreeEntry> entries;
        CHECK(db.get_tree(tree_id_1, entries, &err), "get_tree succeeds");
        CHECK(entries.size() == 2 && entries[0].path == "src/a.cpp" && entries[1].path == "src/b.cpp",
              "tree entries persist sorted by path");

        std::vector<CommitMeta> page1, page2;
        CHECK(db.list_commits("main", 1, 0, page1, &err), "list_commits page 1 succeeds");
        CHECK(page1.size() == 1 && page1[0].id == commit_id_2, "newest commit returned first");
        CHECK(db.list_commits("main", 1, 1, page2, &err), "list_commits page 2 succeeds");
        CHECK(page2.size() == 1 && page2[0].id == commit_id_1, "pagination offset returns older commit");

        BranchInfo main_branch;
        CHECK(db.get_branch("main", main_branch, &err), "get_branch('main') succeeds");
        CHECK(main_branch.head_id == commit_id_2, "main branch head updated by commit");

        std::vector<BranchInfo> branches;
        CHECK(db.list_branches(branches, &err) && branches.size() == 2, "list_branches returns 2 branches");

        CHECK(db.delete_branch("feature/test", &err), "delete_branch succeeds");
        CHECK(!db.delete_branch("nonexistent", &err), "deleting missing branch returns false");
    }

    std::error_code ec;
    fs::remove_all(dir, ec);
    return true;
}

int main() {
    bool ok = true;
    ok &= test_sha256_known_vector();
    ok &= test_blob_roundtrip_dedup_and_compression();
    ok &= test_sqlite_schema_trees_commits_branches_and_reopen();

    std::cout << "graft-vcs storage tests: " << g_pass << "/" << g_run << " passed.\n";
    return ok ? 0 : 1;
}
