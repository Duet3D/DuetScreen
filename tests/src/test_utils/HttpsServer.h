/*
 * HttpsServer.h
 *
 * A local HTTPS server for tests, whose certificate is made as it starts: for a name and dates the test chooses, and
 * signed by itself, so only what trusts that certificate connects to it.
 */

#pragma once

#include "test_utils/LocalServer.h"
#include "utils/OpenSsl.h"
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fmt/format.h>
#include <hv/HttpServer.h>
#include <string>

class HttpsServer
{
  public:
	/**
	 * Listen on a free port of localhost, answering as `service` does
	 * @param folder Where its certificate and key are written; made if it isn't there
	 * @param name The name its certificate is for
	 * @param from,until When its certificate is valid, seconds from now
	 */
	HttpsServer(hv::HttpService& service,
				const std::filesystem::path& folder,
				const std::string& name = "localhost",
				long from = -86400,
				long until = 86400)
		: m_certificate(folder / "server.crt")
		, m_port(LocalServer::freePort())
	{
		std::filesystem::create_directories(folder);
		const std::filesystem::path key = folder / "server.key";
		makeCertificate(key, name, from, until);
		hssl_ctx_opt_t options{};
		options.crt_file = m_certificate.c_str();
		options.key_file = key.c_str();
		options.endpoint = HSSL_SERVER;
		m_server.registerHttpService(&service);
		m_server.setPort(0, m_port);
		m_server.newSslCtx(&options);
		m_server.setThreadNum(1);
		m_server.start();
	}

	/** Stop listening */
	~HttpsServer() { m_server.stop(); }

	HttpsServer(const HttpsServer&) = delete;
	HttpsServer& operator=(const HttpsServer&) = delete;

	/** The URL of `path` on it, e.g. "/file" */
	std::string url(const std::string& path) const { return fmt::format("https://localhost:{:d}{:s}", m_port, path); }

	/** Its certificate, a PEM file: what to trust to connect to it */
	const std::filesystem::path& certificate() const { return m_certificate; }

  private:
	/** Write a new key to `key`, and a certificate of it */
	void makeCertificate(const std::filesystem::path& key, const std::string& name, long from, long until) const
	{
		EVP_PKEY* pair = EVP_EC_gen("P-256");
		X509* x509 = X509_new();
		X509_set_version(x509, X509_VERSION_3);
		ASN1_INTEGER_set(X509_get_serialNumber(x509), 1);
		X509_gmtime_adj(X509_getm_notBefore(x509), from);
		X509_gmtime_adj(X509_getm_notAfter(x509), until);
		X509_set_pubkey(x509, pair);
		X509_NAME* subject = X509_NAME_new(); // Not the certificate's own, which OpenSSL 4 gives to read only
		X509_NAME_add_entry_by_txt(
			subject, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>(name.c_str()), -1, -1, 0);
		X509_set_subject_name(x509, subject);
		X509_set_issuer_name(x509, subject);
		X509_NAME_free(subject);
		X509_EXTENSION* names = X509V3_EXT_conf_nid(nullptr, nullptr, NID_subject_alt_name, ("DNS:" + name).c_str());
		X509_add_ext(x509, names, -1);
		X509_EXTENSION_free(names);
		X509_sign(x509, pair, EVP_sha256());
		if (FILE* file = std::fopen(m_certificate.c_str(), "w"))
		{
			PEM_write_X509(file, x509);
			std::fclose(file);
		}
		if (FILE* file = std::fopen(key.c_str(), "w"))
		{
			PEM_write_PrivateKey(file, pair, nullptr, nullptr, 0, nullptr, nullptr);
			std::fclose(file);
		}
		X509_free(x509);
		EVP_PKEY_free(pair);
	}

	std::filesystem::path m_certificate; //!< Its certificate's file
	int m_port;							 //!< The port it listens on
	hv::HttpServer m_server;			 //!< The server
};
