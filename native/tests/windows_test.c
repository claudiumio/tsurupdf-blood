/* Windows bridge tests, run on the windows CI job from the repository root.
   Includes the bridge to reach the internal print-to-file entry point. */
#include "../src/windows.c"

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { printf("FAIL %s:%d %s (%s)\n", __FILE__, __LINE__, #cond, (char *)out); failures++; } \
} while (0)

static unsigned char out[65536];

static unsigned char *read_file(const char *path, size_t *len) {
    FILE *file = fopen(path, "rb");
    if (!file) { printf("FAIL cannot open %s\n", path); exit(1); }
    fseek(file, 0, SEEK_END);
    *len = (size_t)ftell(file);
    fseek(file, 0, SEEK_SET);
    unsigned char *data = (unsigned char *)malloc(*len + 1);
    if (!data || fread(data, 1, *len, file) != *len) exit(1);
    data[*len] = 0;
    fclose(file);
    return data;
}

static const unsigned char *find(const unsigned char *data, size_t len, const char *needle) {
    size_t n = strlen(needle);
    for (size_t i = 0; i + n <= len; i++) {
        if (memcmp(data + i, needle, n) == 0) return data + i + n;
    }
    printf("FAIL missing %s\n", needle);
    exit(1);
}

static int verify(const unsigned char *der, size_t der_len, const unsigned char *content, size_t content_len) {
    return tsuro_native_verify_cms(der, der_len, content, content_len, out, sizeof(out));
}

static void test_signed_sample(void) {
    size_t len = 0;
    unsigned char *pdf = read_file("samples/contrato-assinado.pdf", &len);
    unsigned long r[4];
    if (sscanf((const char *)find(pdf, len, "/ByteRange"), " [%lu %lu %lu %lu",
               &r[0], &r[1], &r[2], &r[3]) != 4) exit(1);
    size_t content_len = r[1] + r[3];
    unsigned char *content = (unsigned char *)malloc(content_len);
    memcpy(content, pdf + r[0], r[1]);
    memcpy(content + r[1], pdf + r[2], r[3]);

    const unsigned char *hex = find(pdf, len, "/Contents <");
    size_t der_len = 0;
    unsigned char *der = (unsigned char *)malloc(len);
    unsigned int byte = 0;
    while (*hex != '>' && sscanf((const char *)hex, "%2x", &byte) == 1) {
        der[der_len++] = (unsigned char)byte;
        hex += 2;
    }

    CHECK(verify(der, der_len, content, content_len) == 0);
    CHECK(strstr((char *)out, "subject=/C=BR/") != NULL);
    CHECK(strstr((char *)out, "/CN=Maria Silva") != NULL);

    content[100] ^= 1;
    CHECK(verify(der, der_len, content, content_len) == 1);
    content[100] ^= 1;

    der[der_total_len(der, der_len) - 1] ^= 1;
    CHECK(verify(der, der_len, content, content_len) == 1);

    free(der);
    free(content);
    free(pdf);
}

/* Signs `text` with a fresh self-signed certificate valid from now+from to now+to days. */
static DWORD sign(const char *text, int from_days, int to_days, BOOL detached,
                  unsigned char *der, DWORD der_cap) {
    BYTE name[256];
    DWORD name_len = sizeof(name);
    if (!CertStrToNameW(X509_ASN_ENCODING, L"CN=Tsuro Test", CERT_X500_NAME_STR, NULL, name, &name_len, NULL)) return 0;
    CERT_NAME_BLOB subject = {name_len, name};

    HCRYPTPROV provider = 0;
    HCRYPTKEY key = 0;
    if (!CryptAcquireContextW(&provider, L"tsuro-test", MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, CRYPT_NEWKEYSET) &&
        !CryptAcquireContextW(&provider, L"tsuro-test", MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, 0)) return 0;
    if (!CryptGenKey(provider, AT_SIGNATURE, 2048u << 16, &key)) return 0;
    CryptDestroyKey(key);

    CRYPT_KEY_PROV_INFO key_info;
    memset(&key_info, 0, sizeof(key_info));
    key_info.pwszContainerName = (LPWSTR)L"tsuro-test";
    key_info.pwszProvName = (LPWSTR)MS_ENH_RSA_AES_PROV_W;
    key_info.dwProvType = PROV_RSA_AES;
    key_info.dwKeySpec = AT_SIGNATURE;

    ULARGE_INTEGER now;
    FILETIME file_time;
    GetSystemTimeAsFileTime(&file_time);
    now.LowPart = file_time.dwLowDateTime;
    now.HighPart = file_time.dwHighDateTime;
    SYSTEMTIME start;
    SYSTEMTIME end;
    const long long day = 24LL * 60 * 60 * 10000000;
    ULARGE_INTEGER at;
    FILETIME ft;
    at.QuadPart = now.QuadPart + (unsigned long long)(from_days * day);
    ft.dwLowDateTime = at.LowPart;
    ft.dwHighDateTime = at.HighPart;
    FileTimeToSystemTime(&ft, &start);
    at.QuadPart = now.QuadPart + (unsigned long long)(to_days * day);
    ft.dwLowDateTime = at.LowPart;
    ft.dwHighDateTime = at.HighPart;
    FileTimeToSystemTime(&ft, &end);

    CRYPT_ALGORITHM_IDENTIFIER algorithm;
    memset(&algorithm, 0, sizeof(algorithm));
    algorithm.pszObjId = (LPSTR)szOID_RSA_SHA256RSA;
    PCCERT_CONTEXT cert = CertCreateSelfSignCertificate(provider, &subject, 0, &key_info, &algorithm,
                                                        &start, &end, NULL);
    if (!cert) return 0;

    CRYPT_SIGN_MESSAGE_PARA para;
    memset(&para, 0, sizeof(para));
    para.cbSize = sizeof(para);
    para.dwMsgEncodingType = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
    para.pSigningCert = cert;
    para.HashAlgorithm.pszObjId = (LPSTR)szOID_NIST_sha256;
    para.cMsgCert = 1;
    para.rgpMsgCert = &cert;
    const BYTE *parts[1] = {(const BYTE *)text};
    DWORD sizes[1] = {(DWORD)strlen(text)};
    DWORD der_len = der_cap;
    BOOL ok = CryptSignMessage(&para, detached, 1, parts, sizes, der, &der_len);
    CertFreeCertificateContext(cert);
    CryptReleaseContext(provider, 0);
    return ok ? der_len : 0;
}

static void test_generated_signatures(void) {
    static unsigned char der[16384];
    const char *text = "tsuro signed bytes";
    const unsigned char *content = (const unsigned char *)text;
    size_t content_len = strlen(text);

    DWORD len = sign(text, -1, 30, TRUE, der, sizeof(der));
    CHECK(len > 0);
    CHECK(verify(der, len, content, content_len) == 0);
    CHECK(strcmp((char *)out, "subject=/CN=Tsuro Test\n") == 0);
    CHECK(verify(der, sizeof(der), content, content_len) == 0);
    CHECK(verify(der, len, (const unsigned char *)"tsuro forged bytes", 18) == 1);
    CHECK(verify(der, len / 2, content, content_len) == 2);

    len = sign(text, -30, -1, TRUE, der, sizeof(der));
    CHECK(verify(der, len, content, content_len) == 3);
    CHECK(strstr((char *)out, "detail=certificate_expired") != NULL);

    len = sign(text, 1, 30, TRUE, der, sizeof(der));
    CHECK(verify(der, len, content, content_len) == 4);
    CHECK(strstr((char *)out, "detail=certificate_not_yet_valid") != NULL);

    len = sign(text, -1, 30, FALSE, der, sizeof(der));
    CHECK(len > 0);
    CHECK(verify(der, len, (const unsigned char *)"unrelated document", 18) == 1);
}

static void test_verify_rejects_bad_input(void) {
    const unsigned char junk[] = "not a CMS message";
    CHECK(verify(junk, sizeof(junk), junk, sizeof(junk)) == 2);
    CHECK(strstr((char *)out, "CMS invalido") != NULL);
    CHECK(verify(NULL, 0, junk, sizeof(junk)) == 2);
    CHECK(verify(junk, sizeof(junk), NULL, 0) == 2);
}

static void test_printer_listing(void) {
    int n = tsuro_native_printers(out, sizeof(out));
    CHECK(n >= 0);
    CHECK(n == (int)strlen((char *)out));
    for (const char *line = (const char *)out; *line; line = strchr(line, '\n') + 1) {
        CHECK((line[0] == '0' || line[0] == '1') && line[1] == '\t' && strchr(line, '\n') != NULL);
        if (!strchr(line, '\n')) break;
    }
    printf("printers:\n%s", (char *)out);
}

static int spool(const char *printer, const unsigned char *pdf, size_t pdf_len) {
    return tsuro_native_spool((const unsigned char *)printer, strlen(printer), pdf, pdf_len,
                              (const unsigned char *)"teste", 5, out, sizeof(out));
}

static void test_spool_errors(void) {
    const unsigned char pdf[] = "%PDF-1.4";
    CHECK(spool("", pdf, sizeof(pdf)) == -1);
    CHECK(strcmp((char *)out, "Trabalho de impressao invalido") == 0);
    CHECK(spool("any", pdf, 0) == -1);
    CHECK(spool("tsuro-no-such-printer", pdf, sizeof(pdf)) == -1);
    CHECK(strstr((char *)out, "Impressora nao encontrada") != NULL);
}

/* The OS renderer must turn a real page into visible ink, printer or not. */
static void test_render_page(void) {
    size_t len = 0;
    unsigned char *pdf = read_file("samples/guia-folio.pdf", &len);
    PdfDocument *document = NULL;
    PdfPage *page = NULL;
    UINT32 pages = 0;
    unsigned char *pixels = NULL;
    UINT width = 0;
    UINT height = 0;
    HRESULT ro = RoInitialize(RO_INIT_MULTITHREADED);
    HRESULT hr = load_pdf(pdf, (UINT)len, &document);
    if (SUCCEEDED(hr)) hr = document->lpVtbl->get_PageCount(document, &pages);
    if (SUCCEEDED(hr)) hr = document->lpVtbl->GetPage(document, 0, &page);
    if (SUCCEEDED(hr)) hr = render_page(page, 600, 800, &pixels, &width, &height);
    snprintf((char *)out, sizeof(out), "hr=0x%08lX pages=%u %ux%u", (unsigned long)hr,
             (unsigned)pages, width, height);
    printf("render: %s\n", (char *)out);
    CHECK(SUCCEEDED(hr) && pages > 0 && width > 0 && height > 0);
    size_t dark = 0;
    size_t light = 0;
    for (size_t i = 0; SUCCEEDED(hr) && i < (size_t)width * height; i++) {
        int sum = pixels[4 * i] + pixels[4 * i + 1] + pixels[4 * i + 2];
        dark += sum < 200;
        light += sum > 700;
    }
    CHECK(dark > 100 && light > dark);
    free(pixels);
    release(page);
    release(document);
    CHECK(load_pdf((const unsigned char *)"garbage", 7, &document) != S_OK);
    if (SUCCEEDED(ro)) RoUninitialize();
    free(pdf);
}

/* End to end through the spooler, with the job redirected to a file. */
static void test_print_to_file(void) {
    const WCHAR *printer = L"Microsoft Print to PDF";
    HANDLE handle = NULL;
    if (!OpenPrinterW((WCHAR *)printer, &handle, NULL)) {
        printf("SKIP print to file: Microsoft Print to PDF is not installed\n");
        return;
    }
    ClosePrinter(handle);
    size_t len = 0;
    unsigned char *pdf = read_file("samples/guia-folio.pdf", &len);
    WCHAR target[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH - 32, target);
    CHECK(n > 0);
    wcscat(target, L"tsuro-print-test.pdf");
    DeleteFileW(target);

    int job = print_document(printer, pdf, (UINT)len, L"tsuro test", target, out, sizeof(out));
    CHECK(job > 0);

    LARGE_INTEGER size;
    size.QuadPart = 0;
    for (int i = 0; job > 0 && i < 600 && size.QuadPart < 1000; i++) {
        Sleep(100);
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (GetFileAttributesExW(target, GetFileExInfoStandard, &info)) {
            size.HighPart = (LONG)info.nFileSizeHigh;
            size.LowPart = info.nFileSizeLow;
        }
    }
    printf("print to file: job=%d bytes=%lld\n", job, (long long)size.QuadPart);
    CHECK(size.QuadPart >= 1000);
    free(pdf);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    test_verify_rejects_bad_input();
    test_signed_sample();
    test_generated_signatures();
    test_printer_listing();
    test_spool_errors();
    test_render_page();
    test_print_to_file();
    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures != 0;
}
