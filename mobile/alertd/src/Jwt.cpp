#include "Jwt.h"

#include <QJsonDocument>

#include <memory>

#include <openssl/bio.h>
#include <openssl/ecdsa.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

namespace AetherSDR::alertd {

namespace {
QByteArray base64Url(const QByteArray& data)
{
    return data.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

// JOSE wants the two numbers side by side, 32 bytes each; OpenSSL gives DER.
QByteArray joseFromDer(const QByteArray& der)
{
    const auto* p = reinterpret_cast<const unsigned char*>(der.constData());
    const std::unique_ptr<ECDSA_SIG, decltype(&ECDSA_SIG_free)> sig(d2i_ECDSA_SIG(nullptr, &p, long(der.size())),
                                                                    ECDSA_SIG_free);
    if (!sig) {
        return {};
    }
    QByteArray out(64, '\0');
    auto* o = reinterpret_cast<unsigned char*>(out.data());
    if (BN_bn2binpad(ECDSA_SIG_get0_r(sig.get()), o, 32) != 32
        || BN_bn2binpad(ECDSA_SIG_get0_s(sig.get()), o + 32, 32) != 32) {
        return {};
    }
    return out;
}
} // namespace

QByteArray signedJwt(JwtKind kind, const QByteArray& pemKey, const QJsonObject& header, const QJsonObject& claims,
                     QByteArray* why)
{
    const auto fail = [why](const char* what) {
        if (why) {
            *why = what;
        }
        return QByteArray();
    };
    const std::unique_ptr<BIO, decltype(&BIO_free)> bio(BIO_new_mem_buf(pemKey.constData(), int(pemKey.size())), BIO_free);
    const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
        bio ? PEM_read_bio_PrivateKey(bio.get(), nullptr, nullptr, nullptr) : nullptr, EVP_PKEY_free);
    if (!key) {
        return fail("not a private key in PEM form");
    }
    const bool ec = kind == JwtKind::Es256;
    if (EVP_PKEY_get_base_id(key.get()) != (ec ? EVP_PKEY_EC : EVP_PKEY_RSA) || (ec && EVP_PKEY_get_bits(key.get()) != 256)) {
        return fail("the key is of another kind");
    }
    QJsonObject head = header;
    head.insert(QStringLiteral("alg"), ec ? QStringLiteral("ES256") : QStringLiteral("RS256"));
    const QByteArray body = base64Url(QJsonDocument(head).toJson(QJsonDocument::Compact)) + '.'
        + base64Url(QJsonDocument(claims).toJson(QJsonDocument::Compact));

    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    const auto* text = reinterpret_cast<const unsigned char*>(body.constData());
    size_t size = 0;
    if (!ctx || EVP_DigestSignInit(ctx.get(), nullptr, EVP_sha256(), nullptr, key.get()) != 1
        || EVP_DigestSign(ctx.get(), nullptr, &size, text, size_t(body.size())) != 1) {
        return fail("the key does not sign");
    }
    QByteArray sig(qsizetype(size), '\0');
    if (EVP_DigestSign(ctx.get(), reinterpret_cast<unsigned char*>(sig.data()), &size, text, size_t(body.size())) != 1) {
        return fail("the key does not sign");
    }
    sig.resize(qsizetype(size));
    if (ec) {
        sig = joseFromDer(sig);
        if (sig.isEmpty()) {
            return fail("the signature is not readable");
        }
    }
    return body + '.' + base64Url(sig);
}

} // namespace AetherSDR::alertd
