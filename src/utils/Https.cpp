/*
 * Https.cpp
 */

#include "Https.h"
#include "Debug.h"
#include "UI/Styles/Styles.h"
#include "utils/OpenSsl.h"
#include <array>
#include <fmt/format.h>
#include <hv/requests.h>
#include <memory>

namespace Https
{
	namespace
	{
		constexpr int maxRedirects = 5;					  ///< Most redirects followed: GitHub's downloads take one
		constexpr std::time_t clockUnset = 1'735'689'600; ///< A clock before 2025 hasn't been set
		constexpr std::string_view scheme = "https://";	  ///< What every URL must start with

		/** An OpenSSL context, freed with it. */
		using Context = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;

		/** Told of each certificate checked (`SSL_verify_cb`): log why one is refused, which libhv doesn't say */
		int certificateChecked(int ok, X509_STORE_CTX* store)
		{
			if (ok == 0)
			{
				LOG_ERROR("Certificate refused: {:s}", X509_verify_cert_error_string(X509_STORE_CTX_get_error(store)));
			}
			return ok;
		}

		/** A context that connects only to the server called `host`; null if it can't be made */
		Context contextFor(const std::string& host, const Options& options)
		{
			Context context(SSL_CTX_new(TLS_client_method()), &SSL_CTX_free);
			if (!context)
			{
				return context;
			}
			if (SSL_CTX_load_verify_locations(context.get(), options.trusted.c_str(), nullptr) != 1)
			{
				LOG_ERROR("Can't read the certificate authorities in {:s}", options.trusted.string());
				return {nullptr, &SSL_CTX_free};
			}
			SSL_CTX_set_verify(context.get(), SSL_VERIFY_PEER, certificateChecked);
			SSL_CTX_set_mode(context.get(), SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER); // as libhv's own contexts
			X509_VERIFY_PARAM* checks = SSL_CTX_get0_param(context.get());
			if (X509_VERIFY_PARAM_set1_host(checks, host.c_str(), host.size()) != 1)
			{
				return {nullptr, &SSL_CTX_free};
			}
			if (options.now < clockUnset)
			{
				LOG_WARN("The clock isn't set: not checking the dates of the certificate of {:s}", host);
				X509_VERIFY_PARAM_set_flags(checks, X509_V_FLAG_NO_CHECK_TIME);
			}
			else
			{
				X509_VERIFY_PARAM_set_time(checks, options.now);
			}
			return context;
		}
	} // namespace

	std::filesystem::path authorities()
	{
		return ASSETS_FOLDER "certs/ca-certificates.crt";
	}

	std::expected<std::string, std::string> get(std::string url, const Options& options)
	{
		ZoneScoped;
		for (int redirects = 0; redirects <= maxRedirects; redirects++)
		{
			if (!url.starts_with(scheme))
			{
				return std::unexpected(fmt::format("{:s} isn't an https address", url));
			}
			HttpRequest request;
			request.method = HTTP_GET;
			request.url = url;
			request.ParseUrl();
			request.headers["User-Agent"] = "DuetScreen";
			request.timeout = static_cast<uint16_t>(options.timeout.count());
			// Followed here: libhv would connect to where it leads without checking who answers
			request.redirect = 0;

			const Context context = contextFor(request.host, options); // Kept until the client is gone
			if (!context)
			{
				return std::unexpected("a secure connection can't be set up");
			}
			hv::HttpClient client;
			client.setSslCtx(context.get());
			HttpResponse response;
			if (const int error = client.send(&request, &response); error != 0)
			{
				return std::unexpected(fmt::format("no secure connection to {:s} ({:d})", request.host, error));
			}
			if (HTTP_STATUS_IS_REDIRECT(response.status_code))
			{
				url = response.GetHeader("Location");
				continue;
			}
			if (response.status_code != HTTP_STATUS_OK)
			{
				return std::unexpected(
					fmt::format("{:s} answered {:d}", request.host, static_cast<int>(response.status_code)));
			}
			return std::move(response.body);
		}
		return std::unexpected("too many redirects");
	}

	std::string sha256(std::string_view data)
	{
		std::array<unsigned char, EVP_MAX_MD_SIZE> hash{};
		unsigned length = 0;
		if (EVP_Digest(data.data(), data.size(), hash.data(), &length, EVP_sha256(), nullptr) != 1)
		{
			return {};
		}
		std::string text;
		for (unsigned i = 0; i < length; i++)
		{
			text += fmt::format("{:02x}", hash[i]);
		}
		return text;
	}
} // namespace Https
