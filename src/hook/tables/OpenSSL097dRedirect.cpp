// The SSL library: OpenSSL 0.9.7d, linked into the image as library code, replaced by our build of it (the target ts2openssl;
// db/third-party.jsonl). cRZNetSSLManager and cRZNetStreamSSLSocket, its only users in the game, call ours directly; these hooks
// catch any other caller, so that a context, session or certificate of ours never meets the image's copy. They are every function
// of the library that code outside it calls. All or none: an object must stay with the library that made it.
#include "hook/hooks.h"

#include <openssl/bio.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <cstddef>

namespace {

// The image's copy was built with the options of ours (CMakeLists.txt, "OpenSSL 0.9.7d"): these layouts depend on them.
static_assert(sizeof(SSL_CTX) == 0xf8 && sizeof(SSL) == 0x10c && sizeof(SSL_METHOD) == 0x64 && sizeof(BIO) == 0x40,
              "OpenSSL 0.9.7d layout");
static_assert(offsetof(SSL, shutdown) == 0x30 && offsetof(SSL, verify_result) == 0xe4, "OpenSSL 0.9.7d SSL layout");
static_assert(offsetof(SSL_SESSION, references) == 0x9c, "OpenSSL 0.9.7d SSL_SESSION layout");
// X509_STORE_CTX is not the image's: that has a time of 32 bits, ours one of 64. Only the library looks into it.

const HookSpec kHooks[] = {
    {"OpenSSL097d_sk_num", 0xf1d70, 15, 0x2ad7a5f1, reinterpret_cast<void *>(&sk_num)},
    {"OpenSSL097d_sk_value", 0xf1d80, 20, 0x9b2f2a3b, reinterpret_cast<void *>(&sk_value)},
    {"OpenSSL097d_CRYPTO_num_locks", 0xf2010, 6, 0xb997a505, reinterpret_cast<void *>(&CRYPTO_num_locks)},
    {"OpenSSL097d_CRYPTO_set_dynlock_create_callback", 0xf2180, 10, 0x40563910, reinterpret_cast<void *>(&CRYPTO_set_dynlock_create_callback)},
    {"OpenSSL097d_CRYPTO_set_dynlock_lock_callback", 0xf2190, 10, 0x85a6d411, reinterpret_cast<void *>(&CRYPTO_set_dynlock_lock_callback)},
    {"OpenSSL097d_CRYPTO_set_dynlock_destroy_callback", 0xf21a0, 10, 0x702672d1, reinterpret_cast<void *>(&CRYPTO_set_dynlock_destroy_callback)},
    {"OpenSSL097d_CRYPTO_set_locking_callback", 0xf21b0, 10, 0x24876c97, reinterpret_cast<void *>(&CRYPTO_set_locking_callback)},
    {"OpenSSL097d_CRYPTO_set_id_callback", 0xf21c0, 10, 0xb5d69fd0, reinterpret_cast<void *>(&CRYPTO_set_id_callback)},
    {"OpenSSL097d_CRYPTO_add_lock", 0xf22a0, 32, 0x8abc7e53, reinterpret_cast<void *>(&CRYPTO_add_lock)},
    {"OpenSSL097d_BIO_new_file", 0xf27a0, 32, 0x83ef6fa0, reinterpret_cast<void *>(&BIO_new_file)},
    {"OpenSSL097d_BIO_free", 0xf28e0, 32, 0x0bc7eccc, reinterpret_cast<void *>(&BIO_free)},
    {"OpenSSL097d_BIO_new", 0xf2e50, 32, 0x60ddf350, reinterpret_cast<void *>(&BIO_new)},
    {"OpenSSL097d_RAND_seed", 0xf2ee0, 32, 0x01c744d2, reinterpret_cast<void *>(&RAND_seed)},
    {"OpenSSL097d_ASN1_item_d2i", 0xf4700, 32, 0x352b4d93, reinterpret_cast<void *>(&ASN1_item_d2i)},
    {"OpenSSL097d_OBJ_nid2sn", 0xf47e0, 32, 0xdd452c5a, reinterpret_cast<void *>(&OBJ_nid2sn)},
    {"OpenSSL097d_OBJ_obj2nid", 0xf4960, 32, 0x5aa072e3, reinterpret_cast<void *>(&OBJ_obj2nid)},
    {"OpenSSL097d_X509_STORE_CTX_get_error", 0xf5330, 8, 0xec2bcbc7, reinterpret_cast<void *>(&X509_STORE_CTX_get_error)},
    {"OpenSSL097d_X509_STORE_CTX_get_error_depth", 0xf5340, 8, 0x88470ec3, reinterpret_cast<void *>(&X509_STORE_CTX_get_error_depth)},
    {"OpenSSL097d_X509_STORE_CTX_get_current_cert", 0xf5350, 8, 0x9fd8b238, reinterpret_cast<void *>(&X509_STORE_CTX_get_current_cert)},
    {"OpenSSL097d_X509_verify_cert_error_string", 0xf5fe0, 32, 0x7b81ab3d, reinterpret_cast<void *>(&X509_verify_cert_error_string)},
    {"OpenSSL097d_X509_free", 0xf62f0, 19, 0xcfa42947, reinterpret_cast<void *>(&X509_free)},
    {"OpenSSL097d_X509_NAME_oneline", 0xf6370, 32, 0xd9777b67, reinterpret_cast<void *>(&X509_NAME_oneline)},
    {"OpenSSL097d_X509_get_issuer_name", 0xf66b0, 10, 0x56bd2525, reinterpret_cast<void *>(&X509_get_issuer_name)},
    {"OpenSSL097d_X509_get_subject_name", 0xf66c0, 10, 0xd4a6bd7c, reinterpret_cast<void *>(&X509_get_subject_name)},
    {"OpenSSL097d_X509_EXTENSION_get_object", 0xf6d80, 12, 0x2df7123e, reinterpret_cast<void *>(&X509_EXTENSION_get_object)},
    {"OpenSSL097d_X509_NAME_get_text_by_NID", 0xf6e50, 30, 0xedb12408, reinterpret_cast<void *>(&X509_NAME_get_text_by_NID)},
    {"OpenSSL097d_X509_get_ext_count", 0xf6e70, 18, 0x6ec416ed, reinterpret_cast<void *>(&X509_get_ext_count)},
    {"OpenSSL097d_X509_get_ext", 0xf6eb0, 18, 0x86a488a6, reinterpret_cast<void *>(&X509_get_ext)},
    {"OpenSSL097d_PEM_read_bio_DHparams", 0xf7010, 32, 0x113856ef, reinterpret_cast<void *>(&PEM_read_bio_DHparams)},
    {"OpenSSL097d_SSL_set_bio", 0xf7100, 32, 0x3f665346, reinterpret_cast<void *>(&SSL_set_bio)},
    {"OpenSSL097d_SSL_get_peer_certificate", 0xf7190, 32, 0xb1d65649, reinterpret_cast<void *>(&SSL_get_peer_certificate)},
    {"OpenSSL097d_SSL_read", 0xf71e0, 32, 0xf6d53d52, reinterpret_cast<void *>(&SSL_read)},
    {"OpenSSL097d_SSL_write", 0xf7270, 32, 0x8f3d5c1b, reinterpret_cast<void *>(&SSL_write)},
    {"OpenSSL097d_SSL_ctrl", 0xf72e0, 32, 0x8544ad65, reinterpret_cast<void *>(&SSL_ctrl)},
    {"OpenSSL097d_SSL_CTX_ctrl", 0xf73e0, 32, 0x04cd196c, reinterpret_cast<void *>(&SSL_CTX_ctrl)},
    {"OpenSSL097d_SSL_CTX_set_cipher_list", 0xf7650, 32, 0x87afc0c7, reinterpret_cast<void *>(&SSL_CTX_set_cipher_list)},
    {"OpenSSL097d_SSL_CTX_free", 0xf7840, 32, 0x555ac919, reinterpret_cast<void *>(&SSL_CTX_free)},
    {"OpenSSL097d_SSL_CTX_set_verify", 0xf7930, 19, 0x6b96000f, reinterpret_cast<void *>(&SSL_CTX_set_verify)},
    {"OpenSSL097d_SSL_CTX_set_verify_depth", 0xf7950, 15, 0xfe57ec36, reinterpret_cast<void *>(&SSL_CTX_set_verify_depth)},
    {"OpenSSL097d_SSL_get_shutdown", 0xf7f90, 8, 0x2563ef6c, reinterpret_cast<void *>(&SSL_get_shutdown)},
    {"OpenSSL097d_SSL_CTX_set_default_verify_paths", 0xf7fa0, 16, 0x6e6853d2, reinterpret_cast<void *>(&SSL_CTX_set_default_verify_paths)},
    {"OpenSSL097d_SSL_CTX_load_verify_locations", 0xf7fb0, 16, 0x3d143635, reinterpret_cast<void *>(&SSL_CTX_load_verify_locations)},
    {"OpenSSL097d_SSL_get_verify_result", 0xf7fd0, 11, 0xb8d9217d, reinterpret_cast<void *>(&SSL_get_verify_result)},
    {"OpenSSL097d_SSL_CTX_set_tmp_dh_callback", 0xf7ff0, 21, 0x3324e0bb, reinterpret_cast<void *>(&SSL_CTX_set_tmp_dh_callback)},
    {"OpenSSL097d_SSL_clear", 0xf8010, 32, 0xa0b30698, reinterpret_cast<void *>(&SSL_clear)},
    {"OpenSSL097d_SSL_new", 0xf8130, 32, 0xb363eac9, reinterpret_cast<void *>(&SSL_new)},
    {"OpenSSL097d_SSL_free", 0xf8360, 32, 0x5bf3e9b4, reinterpret_cast<void *>(&SSL_free)},
    {"OpenSSL097d_SSL_shutdown", 0xf84b0, 32, 0x3666a24c, reinterpret_cast<void *>(&SSL_shutdown)},
    {"OpenSSL097d_SSL_CTX_new", 0xf8500, 32, 0xb4a04416, reinterpret_cast<void *>(&SSL_CTX_new)},
    {"OpenSSL097d_SSL_accept", 0xf8790, 32, 0xfd1121ec, reinterpret_cast<void *>(&SSL_accept)},
    {"OpenSSL097d_SSL_connect", 0xf87d0, 32, 0x44367a74, reinterpret_cast<void *>(&SSL_connect)},
    {"OpenSSL097d_SSL_get1_session", 0xf8810, 32, 0xb481f4ee, reinterpret_cast<void *>(&SSL_get1_session)},
    {"OpenSSL097d_SSL_SESSION_free", 0xf8940, 32, 0xfe43b595, reinterpret_cast<void *>(&SSL_SESSION_free)},
    {"OpenSSL097d_SSL_set_session", 0xf8a00, 32, 0xa7e6b956, reinterpret_cast<void *>(&SSL_set_session)},
    {"OpenSSL097d_SSLv23_method", 0xf9480, 32, 0xebef0182, reinterpret_cast<void *>(&SSLv23_method)},
    {"OpenSSL097d_SSLv23_server_method", 0xf9ca0, 32, 0x684b701d, reinterpret_cast<void *>(&SSLv23_server_method)},
    {"OpenSSL097d_SSLv23_client_method", 0xfa4f0, 32, 0x24138e63, reinterpret_cast<void *>(&SSLv23_client_method)},
    {"OpenSSL097d_SSL_library_init", 0xfa570, 32, 0xc7b7b4d1, reinterpret_cast<void *>(&SSL_library_init)},
    {"OpenSSL097d_X509V3_EXT_get", 0xfa720, 29, 0xd39b4b83, reinterpret_cast<void *>(&X509V3_EXT_get)},
    {"OpenSSL097d_BIO_sock_non_fatal_error", 0xfaa40, 30, 0xa7540c40, reinterpret_cast<void *>(&BIO_sock_non_fatal_error)},
};

} // namespace

REGISTER_HOOKS(kHooks);
