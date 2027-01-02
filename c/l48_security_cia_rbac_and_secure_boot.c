/*
 * L48: Secure Boot Check, AAA + RBAC Access Control & XOR Stream Toy Cipher
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l48_security_cia_rbac_and_secure_boot.c -o l48_security_cia_rbac_and_secure_boot.out
 *
 * Models L48 security concepts on host C (educational only — real firmware uses
 * AES-GCM / ChaCha20-Poly1305 and Ed25519 / ECDSA + SHA-256):
 *   1. Secure Boot: verifies firmware image FNV-1a integrity tag before jumping
 *   2. AAA + RBAC: Authentication, Authorization (role bitmask), Accounting log
 *   3. Encryption in transit: reversible XOR stream cipher round-trip demo
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---- 1. Secure Boot integrity check (educational FNV-1a 32-bit tag) ---- */
static uint32_t fnv1a_32(const uint8_t *data, size_t len) {
    uint32_t h = 2166136261U;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint32_t)data[i];
        h *= 16777619U;
    }
    return h;
}

static bool secure_boot_verify(const uint8_t *image, size_t len, uint32_t expected_tag) {
    return fnv1a_32(image, len) == expected_tag;
}

/* ---- 2. AAA + RBAC permission matrix ---- */
enum {
    PERM_READ_TELEM = (1U << 0),
    PERM_CONFIG_NET = (1U << 1),
    PERM_OTA_FLASH  = (1U << 2)
};

typedef struct {
    const char *user;
    uint32_t    pin_hash;
    uint32_t    role_perms;
} Account;

static int audit_events = 0;

static bool aaa_authorize(const Account *acct, uint32_t entered_pin_hash, uint32_t perm) {
    audit_events++;
    if (acct->pin_hash != entered_pin_hash) {
        printf("  [AUDIT] %s auth FAILED\n", acct->user);
        return false;
    }
    bool allowed = (acct->role_perms & perm) != 0U;
    printf("  [AUDIT] %s perm=0x%X -> %s\n",
           acct->user, (unsigned)perm, allowed ? "ALLOW" : "DENY");
    return allowed;
}

/* ---- 3. Educational XOR stream cipher (encryption in transit concept) ---- */
static void xor_crypt(uint8_t *buf, size_t len, uint8_t key_seed) {
    uint8_t k = key_seed;
    for (size_t i = 0; i < len; i++) {
        k = (uint8_t)(k * 37U + 17U);
        buf[i] ^= k;
    }
}

int main(void) {
    /* 1. Secure Boot */
    uint8_t fw[8] = { 0x10U, 0x20U, 0x30U, 0x40U, 0xDEU, 0xADU, 0xBEU, 0xEFU };
    uint32_t signed_tag = fnv1a_32(fw, sizeof(fw));
    assert(secure_boot_verify(fw, sizeof(fw), signed_tag));
    printf("Secure Boot: genuine image ACCEPTED (tag=0x%08X)\n", (unsigned)signed_tag);

    fw[2] ^= 0x01U; /* attacker flips 1 bit in Flash */
    assert(!secure_boot_verify(fw, sizeof(fw), signed_tag));
    printf("Secure Boot: tampered image REJECTED\n");

    /* 2. AAA + RBAC */
    const Account viewer = { "viewer", 0x1111U, PERM_READ_TELEM };
    const Account admin  = { "admin",  0x9999U, PERM_READ_TELEM | PERM_CONFIG_NET | PERM_OTA_FLASH };
    printf("\nAAA + RBAC checks:\n");
    assert(aaa_authorize(&viewer, 0x1111U, PERM_READ_TELEM));
    assert(!aaa_authorize(&viewer, 0x1111U, PERM_OTA_FLASH));
    assert(!aaa_authorize(&admin,  0x0000U, PERM_OTA_FLASH));
    assert(aaa_authorize(&admin,   0x9999U, PERM_OTA_FLASH));
    assert(audit_events == 4);

    /* 3. Educational encryption in transit */
    uint8_t payload[] = "TEMP=26.4C";
    size_t len = sizeof(payload) - 1U;
    xor_crypt(payload, len, 0x5AU);
    assert(memcmp(payload, "TEMP=26.4C", len) != 0);
    xor_crypt(payload, len, 0x5AU);
    assert(memcmp(payload, "TEMP=26.4C", len) == 0);
    printf("\nEncryption in transit round-trip verified: \"%s\"\n", (char *)payload);
    return 0;
}
