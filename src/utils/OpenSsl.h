/*
 * OpenSsl.h
 *
 * OpenSSL's headers. They declare a type called UI, which can't stand beside DuetScreen's namespace UI: here it has
 * another name. Include this rather than them.
 */

#pragma once

#define UI OPENSSL_UI
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#undef UI
