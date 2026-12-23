#pragma once

#include "common.h"

#include <esp_random.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>

#include <cstring>
#include <vector>

namespace express {

/**
 * Server certificate and its private key, used by `SecureServer`.
 *
 * Both PEM and DER are accepted. The certificate may be a PEM chain: the server certificate first, then the
 * intermediate ones. The private key must not be password protected.
 */
class Certificate {

	// PEM data includes the terminating NUL, mbedTLS requires it
	std::vector<uint8_t> _cert;
	std::vector<uint8_t> _key;

  public:

	/** Creates an empty certificate, a server can't be started with it. */
	Certificate() = default;

	/**
	 * Creates the certificate from PEM strings.
	 * @param cert Certificate (chain) in the PEM format.
	 * @param key Private key in the PEM format.
	 */
	static Certificate fromPem(const string_t &cert, const string_t &key) {
		return Certificate::fromBuffer(
			reinterpret_cast<const uint8_t*>(cert.c_str()), cert.length(),
			reinterpret_cast<const uint8_t*>(key.c_str()), key.length()
		);
	}

	/**
	 * Creates the certificate from data in memory. The data is copied.
	 * @param cert Certificate in the PEM or DER format.
	 * @param certLen Length of the certificate in bytes, the terminating NUL of PEM data may be left out.
	 * @param key Private key in the PEM or DER format.
	 * @param keyLen Length of the private key in bytes, the terminating NUL of PEM data may be left out.
	 */
	static Certificate fromBuffer(const uint8_t* cert, size_t certLen, const uint8_t* key, size_t keyLen) {
		Certificate certificate;
		if(cert) {
			certificate._cert.reserve(certLen + 1);
			certificate._cert.assign(cert, cert + certLen);
			Certificate::_terminatePem(certificate._cert);
		}
		if(key) {
			certificate._key.reserve(keyLen + 1);
			certificate._key.assign(key, key + keyLen);
			Certificate::_terminatePem(certificate._key);
		}
		return certificate;
	}

	/**
	 * Loads the certificate from files (PEM or DER), e.g. on LittleFS or SPIFFS. The result is empty if a file can't be read.
	 * Keep the files out of directories served by `serveStatic`.
	 * @param fs Mounted file system.
	 * @param certPath Path to the certificate.
	 * @param keyPath Path to the private key.
	 */
	static Certificate fromFile(FS &fs, const string_t &certPath, const string_t &keyPath) {
		Certificate certificate;
		if(!Certificate::_readFile(fs, certPath, certificate._cert) || !Certificate::_readFile(fs, keyPath, certificate._key)) {
			return Certificate();
		}
		return certificate;
	}

	/** @return `true` if the certificate or the private key is missing. */
	bool isEmpty() const {
		return _cert.empty() || _key.empty();
	}

	/**
	 * Parses the certificate and the key and checks that they belong together. The validity period is not checked.
	 * @return `true` if a server can use them.
	 */
	bool isValid() const {
		if(this->isEmpty()) {
			express_log_e("Certificate: the certificate or the private key is missing");
			return false;
		}

		auto random = [](void*, unsigned char* buf, size_t len) -> int {
			esp_fill_random(buf, len);
			return 0;
		};

		mbedtls_x509_crt cert;
		mbedtls_pk_context key;
		mbedtls_x509_crt_init(&cert);
		mbedtls_pk_init(&key);

		const char* step = "parsing the certificate";
		int ret = mbedtls_x509_crt_parse(&cert, _cert.data(), _cert.size());
		if(ret == 0) {
			step = "parsing the private key";
			ret = mbedtls_pk_parse_key(&key, _key.data(), _key.size(), nullptr, 0, random, nullptr);
		}
		if(ret == 0) {
			step = "matching the private key to the certificate";
			ret = mbedtls_pk_check_pair(&cert.pk, &key, random, nullptr);
		}
		if(ret != 0) {
			express_log_e("Certificate: %s failed, mbedTLS error %s0x%04x", step, ret < 0 ? "-" : "", ret < 0 ? -ret : ret);
		}

		mbedtls_pk_free(&key);
		mbedtls_x509_crt_free(&cert);
		return ret == 0;
	}

	/** @return Certificate data, PEM data includes the terminating NUL. */
	const std::vector<uint8_t> &cert() const {
		return _cert;
	}

	/** @return Private key data, PEM data includes the terminating NUL. */
	const std::vector<uint8_t> &key() const {
		return _key;
	}

  protected:

	static void _terminatePem(std::vector<uint8_t> &data) {
		static constexpr char pemStart[] = "-----BEGIN";
		constexpr size_t len = sizeof(pemStart) - 1;
		if(data.size() > len && memcmp(data.data(), pemStart, len) == 0 && data.back() != '\0') {
			data.push_back('\0');
		}
	}

	static bool _readFile(FS &fs, const string_t &path, std::vector<uint8_t> &data) {
		File file = fs.open(path.c_str(), "r");
		if(!file || file.isDirectory()) {
			express_log_e("Certificate: failed to open %s", path.c_str());
			return false;
		}
		const size_t size = file.size();
		data.reserve(size + 1);
		data.resize(size);
		if(size == 0 || file.read(data.data(), size) != size) {
			express_log_e("Certificate: failed to read %s", path.c_str());
			return false;
		}
		Certificate::_terminatePem(data);
		return true;
	}
};

} // namespace express
