"""A certificate for localhost, its CA and a revocation list, shared by the HTTP client tests."""
import ssl
import subprocess


def tls(root, plain, tool="openssl"):
    """Writes ca.pem into root and returns the context of a server. plain has to answer /ca.crl with plain.crl."""
    def openssl(*args):
        subprocess.run([tool, *args], cwd=root, check=True, timeout=30,
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)

    key = ["-newkey", "rsa:2048", "-nodes", "-batch"]
    openssl("req", "-x509", *key, "-days", "1", "-subj", "/CN=HTTP test CA",
            "-addext", "basicConstraints=critical,CA:TRUE", "-keyout", "ca.key", "-out", "ca.pem")
    openssl("req", "-new", *key, "-subj", "/CN=localhost", "-keyout", "server.key", "-out", "server.csr")
    # Give Schannel a local revocation list so it can check the leaf normally.
    (root / "index").touch()
    (root / "ca.conf").write_text("[ca]\ndefault_ca=test\n[test]\ndatabase=index\n"
                                  "certificate=ca.pem\nprivate_key=ca.key\ndefault_md=sha256\n")
    openssl("ca", "-config", "ca.conf", "-gencrl", "-crldays", "1", "-out", "ca.crl")
    openssl("crl", "-in", "ca.crl", "-outform", "DER", "-out", "ca.der")
    plain.crl = (root / "ca.der").read_bytes()
    (root / "extensions").write_text("subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n"
                                      f"crlDistributionPoints=URI:http://127.0.0.1:{plain.server_port}/ca.crl\n")
    openssl("x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca.key",
            "-CAcreateserial", "-days", "1", "-extfile", "extensions", "-out", "server.pem")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(root / "server.pem", root / "server.key")
    return context
