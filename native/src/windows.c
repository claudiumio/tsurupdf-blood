#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#include "tsuro_native.h"

#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <shcore.h>
#include <roapi.h>
#include <winstring.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <winspool.h>
#include <windows.data.pdf.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_text(unsigned char *out, size_t cap, const char *text) {
    if (!out || cap == 0) return;
    size_t n = strlen(text);
    if (n >= cap) n = cap - 1;
    memcpy(out, text, n);
    out[n] = 0;
}

static void put_failure(unsigned char *out, size_t cap, const char *what, unsigned long code) {
    char msg[256];
    snprintf(msg, sizeof(msg), "%s (0x%08lX)", what, code);
    put_text(out, cap, msg);
}

static size_t append_clean(unsigned char *out, size_t cap, size_t used, const char *text) {
    if (!out || cap == 0) return 0;
    for (size_t i = 0; text[i] && used + 1 < cap; i++) {
        unsigned char c = (unsigned char)text[i];
        out[used++] = (c < 0x20 || c == 0x7f) ? ' ' : c;
    }
    out[used] = 0;
    return used;
}

static size_t append_raw(unsigned char *out, size_t cap, size_t used, const char *text) {
    if (!out || cap == 0) return 0;
    for (size_t i = 0; text[i] && used + 1 < cap; i++) out[used++] = (unsigned char)text[i];
    out[used] = 0;
    return used;
}

static size_t append_wide(unsigned char *out, size_t cap, size_t used, const WCHAR *text) {
    int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    char *utf8 = size > 0 ? (char *)malloc((size_t)size) : NULL;
    if (utf8 && WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, size, NULL, NULL) > 0) {
        used = append_clean(out, cap, used, utf8);
    }
    free(utf8);
    return used;
}

/* NULL when the text cannot be converted. */
static WCHAR *wide_from_utf8(const unsigned char *text, size_t len) {
    if (len > (size_t)INT_MAX) return NULL;
    WCHAR *w = (WCHAR *)calloc(len + 1, sizeof(WCHAR));
    if (w && len > 0 && MultiByteToWideChar(CP_UTF8, 0, (const char *)text, (int)len, w, (int)len) <= 0) {
        free(w);
        return NULL;
    }
    return w;
}

/* --- Printer listing (winspool). --- */

int tsuro_native_printers(unsigned char *out, size_t out_cap) {
    if (!out || out_cap == 0) return -1;
    out[0] = 0;
    const DWORD flags = PRINTER_ENUM_LOCAL | PRINTER_ENUM_CONNECTIONS;
    DWORD needed = 0;
    DWORD count = 0;
    if (EnumPrintersW(flags, NULL, 4, NULL, 0, &needed, &count)) return 0;
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        put_failure(out, out_cap, "Servico de impressao do Windows indisponivel", GetLastError());
        return -1;
    }
    BYTE *buf = (BYTE *)malloc(needed);
    if (!buf || !EnumPrintersW(flags, NULL, 4, buf, needed, &needed, &count)) {
        put_failure(out, out_cap, "Falha ao listar impressoras", GetLastError());
        free(buf);
        return -1;
    }
    WCHAR fallback[512];
    DWORD fallback_len = 512;
    if (!GetDefaultPrinterW(fallback, &fallback_len)) fallback[0] = 0;
    const PRINTER_INFO_4W *info = (const PRINTER_INFO_4W *)buf;
    size_t used = 0;
    for (DWORD i = 0; i < count; i++) {
        if (!info[i].pPrinterName || !info[i].pPrinterName[0]) continue;
        int is_default = wcscmp(info[i].pPrinterName, fallback) == 0;
        used = append_raw(out, out_cap, used, is_default ? "1\t" : "0\t");
        used = append_wide(out, out_cap, used, info[i].pPrinterName);
        used = append_raw(out, out_cap, used, "\n");
    }
    free(buf);
    return (int)used;
}

/* --- Printing: the OS PDF renderer (Windows.Data.Pdf) rasterizes each page and
   GDI sends it to the chosen printer. RAW spooling would only work on printers
   that interpret PDF, and the "printto" verb needs a third-party reader. --- */

#define TSURO_PRINT_DPI 200.0
#define TSURO_ASYNC_TIMEOUT_MS 60000

typedef __x_ABI_CWindows_CData_CPdf_CIPdfDocumentStatics PdfStatics;
typedef __x_ABI_CWindows_CData_CPdf_CIPdfDocument PdfDocument;
typedef __x_ABI_CWindows_CData_CPdf_CIPdfPage PdfPage;
typedef __x_ABI_CWindows_CData_CPdf_CIPdfPageRenderOptions PdfRenderOptions;
typedef __x_ABI_CWindows_CStorage_CStreams_CIRandomAccessStream RandomStream;
typedef __FIAsyncOperation_1_Windows__CData__CPdf__CPdfDocument PdfLoadOperation;
typedef __x_ABI_CWindows_CFoundation_CIAsyncAction AsyncAction;

static const GUID TSURO_IID_PDF_STATICS =
    {0x433a0b5f, 0xc007, 0x4788, {0x90, 0xf2, 0x08, 0x14, 0x3d, 0x92, 0x25, 0x99}};
static const GUID TSURO_IID_PDF_RENDER_OPTIONS =
    {0x3c98056f, 0xb7cf, 0x4c29, {0x9a, 0x04, 0x52, 0xd9, 0x02, 0x67, 0xf4, 0x25}};
static const GUID TSURO_IID_RANDOM_STREAM =
    {0x905a0fe1, 0xbc53, 0x11df, {0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const GUID TSURO_IID_ASYNC_INFO =
    {0x00000036, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

static void release(void *object) {
    if (object) IUnknown_Release((IUnknown *)object);
}

static HRESULT wait_async(void *operation) {
    IAsyncInfo *info = NULL;
    HRESULT hr = IUnknown_QueryInterface((IUnknown *)operation, &TSURO_IID_ASYNC_INFO, (void **)&info);
    if (FAILED(hr)) return hr;
    AsyncStatus status = Started;
    ULONGLONG deadline = GetTickCount64() + TSURO_ASYNC_TIMEOUT_MS;
    for (;;) {
        hr = IAsyncInfo_get_Status(info, &status);
        if (FAILED(hr) || status != Started || GetTickCount64() > deadline) break;
        Sleep(2);
    }
    if (SUCCEEDED(hr) && status != Completed) {
        HRESULT error = E_FAIL;
        if (status == Error && SUCCEEDED(IAsyncInfo_get_ErrorCode(info, &error))) hr = error;
        else hr = E_ABORT;
    }
    release(info);
    return hr;
}

/* A WinRT stream over an in-memory copy of `data` (empty when len is 0). */
static HRESULT memory_stream(const unsigned char *data, UINT len, IStream **stream, RandomStream **random) {
    *stream = SHCreateMemStream(data, len);
    if (!*stream) return E_OUTOFMEMORY;
    return CreateRandomAccessStreamOverStream(*stream, BSOS_DEFAULT, &TSURO_IID_RANDOM_STREAM, (void **)random);
}

static HRESULT runtime_class(const WCHAR *name, HSTRING_HEADER *header, HSTRING *out) {
    return WindowsCreateStringReference(name, (UINT32)wcslen(name), header, out);
}

static HRESULT load_pdf(const unsigned char *pdf, UINT len, PdfDocument **document) {
    HSTRING_HEADER header;
    HSTRING name = NULL;
    PdfStatics *statics = NULL;
    IStream *stream = NULL;
    RandomStream *random = NULL;
    PdfLoadOperation *operation = NULL;
    HRESULT hr = runtime_class(L"Windows.Data.Pdf.PdfDocument", &header, &name);
    if (SUCCEEDED(hr)) hr = RoGetActivationFactory(name, &TSURO_IID_PDF_STATICS, (void **)&statics);
    if (SUCCEEDED(hr)) hr = memory_stream(pdf, len, &stream, &random);
    if (SUCCEEDED(hr)) hr = statics->lpVtbl->LoadFromStreamAsync(statics, random, &operation);
    if (SUCCEEDED(hr)) hr = wait_async(operation);
    if (SUCCEEDED(hr)) hr = operation->lpVtbl->GetResults(operation, document);
    release(operation);
    release(random);
    release(stream);
    release(statics);
    return hr;
}

/* Decodes an encoded image stream into top-down 32bpp BGR pixels. */
static HRESULT decode_bitmap(IStream *stream, unsigned char **pixels, UINT *width, UINT *height) {
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapSource *source = NULL;
    LARGE_INTEGER start;
    start.QuadPart = 0;
    HRESULT hr = IStream_Seek(stream, start, STREAM_SEEK_SET, NULL);
    if (SUCCEEDED(hr)) {
        hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                              &IID_IWICImagingFactory, (void **)&factory);
    }
    if (SUCCEEDED(hr)) {
        hr = IWICImagingFactory_CreateDecoderFromStream(factory, stream, NULL,
                                                        WICDecodeMetadataCacheOnDemand, &decoder);
    }
    if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
    if (SUCCEEDED(hr)) {
        hr = WICConvertBitmapSource(&GUID_WICPixelFormat32bppBGR, (IWICBitmapSource *)frame, &source);
    }
    if (SUCCEEDED(hr)) hr = IWICBitmapSource_GetSize(source, width, height);
    if (SUCCEEDED(hr) && (*width == 0 || *height == 0 || *width > 16384 || *height > 16384)) hr = E_FAIL;
    if (SUCCEEDED(hr)) {
        UINT bytes = *width * *height * 4;
        *pixels = (unsigned char *)malloc(bytes);
        hr = *pixels ? IWICBitmapSource_CopyPixels(source, NULL, *width * 4, bytes, *pixels) : E_OUTOFMEMORY;
    }
    release(source);
    release(frame);
    release(decoder);
    release(factory);
    return hr;
}

static HRESULT render_page(PdfPage *page, UINT want_w, UINT want_h,
                           unsigned char **pixels, UINT *width, UINT *height) {
    HSTRING_HEADER header;
    HSTRING name = NULL;
    IInspectable *instance = NULL;
    PdfRenderOptions *options = NULL;
    IStream *stream = NULL;
    RandomStream *random = NULL;
    AsyncAction *action = NULL;
    HRESULT hr = runtime_class(L"Windows.Data.Pdf.PdfPageRenderOptions", &header, &name);
    if (SUCCEEDED(hr)) hr = RoActivateInstance(name, &instance);
    if (SUCCEEDED(hr)) {
        hr = IUnknown_QueryInterface((IUnknown *)instance, &TSURO_IID_PDF_RENDER_OPTIONS, (void **)&options);
    }
    if (SUCCEEDED(hr)) hr = options->lpVtbl->put_DestinationWidth(options, want_w);
    if (SUCCEEDED(hr)) hr = options->lpVtbl->put_DestinationHeight(options, want_h);
    if (SUCCEEDED(hr)) hr = memory_stream(NULL, 0, &stream, &random);
    if (SUCCEEDED(hr)) hr = page->lpVtbl->RenderWithOptionsToStreamAsync(page, random, options, &action);
    if (SUCCEEDED(hr)) hr = wait_async(action);
    if (SUCCEEDED(hr)) hr = decode_bitmap(stream, pixels, width, height);
    release(action);
    release(random);
    release(stream);
    release(options);
    release(instance);
    return hr;
}

/* Prints one page at its physical size, shrunk and centered when it does not
   fit the printable area, turning the sheet to match the page. */
static HRESULT print_page(HDC dc, DEVMODEW *mode, PdfPage *page) {
    __x_ABI_CWindows_CFoundation_CSize size = {0};
    HRESULT hr = page->lpVtbl->get_Size(page, &size);
    if (FAILED(hr)) return hr;
    if (size.Width <= 0 || size.Height <= 0) return E_FAIL;
    double inches_w = size.Width / 96.0;
    double inches_h = size.Height / 96.0;

    mode->dmFields |= DM_ORIENTATION;
    mode->dmOrientation = inches_w > inches_h ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT;
    if (!ResetDCW(dc, mode)) return E_FAIL;

    double area_w = GetDeviceCaps(dc, HORZRES);
    double area_h = GetDeviceCaps(dc, VERTRES);
    double target_w = inches_w * GetDeviceCaps(dc, LOGPIXELSX);
    double target_h = inches_h * GetDeviceCaps(dc, LOGPIXELSY);
    double scale = 1.0;
    if (target_w > area_w) scale = area_w / target_w;
    if (target_h * scale > area_h) scale = area_h / target_h;
    target_w *= scale;
    target_h *= scale;

    unsigned char *pixels = NULL;
    UINT width = 0;
    UINT height = 0;
    hr = render_page(page, (UINT)(inches_w * TSURO_PRINT_DPI + 0.5),
                     (UINT)(inches_h * TSURO_PRINT_DPI + 0.5), &pixels, &width, &height);
    if (SUCCEEDED(hr) && StartPage(dc) <= 0) hr = E_FAIL;
    if (SUCCEEDED(hr)) {
        BITMAPINFO info;
        memset(&info, 0, sizeof(info));
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = (LONG)width;
        info.bmiHeader.biHeight = -(LONG)height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        int lines = StretchDIBits(dc, (int)((area_w - target_w) / 2), (int)((area_h - target_h) / 2),
                                  (int)target_w, (int)target_h, 0, 0, (int)width, (int)height,
                                  pixels, &info, DIB_RGB_COLORS, SRCCOPY);
        if (lines == 0 || lines == (int)GDI_ERROR || EndPage(dc) <= 0) hr = E_FAIL;
    }
    free(pixels);
    return hr;
}

/* Returns the spooler job id, or -1 with a message in `out`. `output` sends the
   job to a file instead of the printer port (used by the tests). */
static int print_document(const WCHAR *printer, const unsigned char *pdf, UINT pdf_len,
                          const WCHAR *title, const WCHAR *output,
                          unsigned char *out, size_t out_cap) {
    HANDLE handle = NULL;
    DEVMODEW *mode = NULL;
    HDC dc = NULL;
    PdfDocument *document = NULL;
    UINT32 pages = 0;
    int job = -1;
    int result = -1;
    HRESULT ro = RoInitialize(RO_INIT_MULTITHREADED);

    if (!OpenPrinterW((WCHAR *)printer, &handle, NULL)) {
        put_failure(out, out_cap, "Impressora nao encontrada", GetLastError());
        goto done;
    }
    LONG mode_size = DocumentPropertiesW(NULL, handle, (WCHAR *)printer, NULL, NULL, 0);
    if (mode_size > 0) mode = (DEVMODEW *)malloc((size_t)mode_size);
    if (!mode || DocumentPropertiesW(NULL, handle, (WCHAR *)printer, mode, NULL, DM_OUT_BUFFER) != IDOK) {
        put_failure(out, out_cap, "Nao foi possivel ler a configuracao da impressora", GetLastError());
        goto done;
    }
    /* The print PDF already repeats pages per copy. */
    mode->dmCopies = 1;
    mode->dmFields |= DM_COPIES;
    dc = CreateDCW(L"WINSPOOL", printer, NULL, mode);
    if (!dc) {
        put_failure(out, out_cap, "Nao foi possivel abrir a impressora", GetLastError());
        goto done;
    }
    HRESULT hr = load_pdf(pdf, pdf_len, &document);
    if (SUCCEEDED(hr)) hr = document->lpVtbl->get_PageCount(document, &pages);
    if (FAILED(hr) || pages == 0) {
        put_failure(out, out_cap, "O Windows nao conseguiu abrir o PDF de impressao", (unsigned long)hr);
        goto done;
    }

    DOCINFOW info;
    memset(&info, 0, sizeof(info));
    info.cbSize = sizeof(info);
    info.lpszDocName = title[0] ? title : L"TsuruPDF";
    info.lpszOutput = output;
    job = StartDocW(dc, &info);
    if (job <= 0) {
        put_failure(out, out_cap, "Nao foi possivel enviar o trabalho a impressora", GetLastError());
        goto done;
    }
    for (UINT32 i = 0; i < pages; i++) {
        PdfPage *page = NULL;
        hr = document->lpVtbl->GetPage(document, i, &page);
        if (SUCCEEDED(hr)) hr = print_page(dc, mode, page);
        release(page);
        if (FAILED(hr)) {
            put_failure(out, out_cap, "Falha ao imprimir uma pagina", (unsigned long)hr);
            AbortDoc(dc);
            goto done;
        }
    }
    if (EndDoc(dc) <= 0) {
        put_failure(out, out_cap, "Falha ao concluir o trabalho de impressao", GetLastError());
        goto done;
    }
    result = job;

done:
    release(document);
    if (dc) DeleteDC(dc);
    free(mode);
    if (handle) ClosePrinter(handle);
    if (SUCCEEDED(ro)) RoUninitialize();
    return result;
}

typedef struct {
    const WCHAR *printer;
    const unsigned char *pdf;
    UINT pdf_len;
    const WCHAR *title;
    unsigned char *out;
    size_t out_cap;
    int job;
} PrintTask;

static DWORD WINAPI print_thread(LPVOID arg) {
    PrintTask *task = (PrintTask *)arg;
    task->job = print_document(task->printer, task->pdf, task->pdf_len, task->title, NULL,
                               task->out, task->out_cap);
    return 0;
}

/* The job runs on its own thread so WinRT gets a multithreaded apartment no
   matter how the caller initialized COM. */
int tsuro_native_spool(const unsigned char *printer, size_t printer_len,
                       const unsigned char *pdf, size_t pdf_len,
                       const unsigned char *title, size_t title_len,
                       unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap == 0 || !printer || printer_len == 0 ||
        !pdf || pdf_len == 0 || pdf_len > (size_t)INT_MAX) {
        put_text(out, out_cap, "Trabalho de impressao invalido");
        return -1;
    }
    WCHAR *printer_w = wide_from_utf8(printer, printer_len);
    WCHAR *title_w = wide_from_utf8(title, title ? title_len : 0);
    PrintTask task = {printer_w, pdf, (UINT)pdf_len, title_w ? title_w : L"", out, out_cap, -1};
    HANDLE thread = NULL;
    if (printer_w) thread = CreateThread(NULL, 0, print_thread, &task, 0, NULL);
    if (thread) {
        /* A driver dialog may SendMessage to our window while we wait. */
        while (MsgWaitForMultipleObjects(1, &thread, FALSE, INFINITE, QS_SENDMESSAGE) == WAIT_OBJECT_0 + 1) {
            MSG message;
            PeekMessageW(&message, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
        }
        CloseHandle(thread);
    } else {
        put_text(out, out_cap, printer_w ? "Sem memoria para imprimir" : "Nome de impressora invalido");
    }
    free(printer_w);
    free(title_w);
    return task.job;
}

/* --- Detached CMS verification through CryptoAPI (crypt32), part of Windows:
   integrity of every signature plus the signer certificate's validity window.
   No chain, trust or revocation checks, matching the OpenSSL path. --- */

/* /Contents is zero padded; keep only the outer DER SEQUENCE. */
static size_t der_total_len(const unsigned char *der, size_t len) {
    if (len < 2 || der[0] != 0x30) return len;
    size_t head = 2;
    size_t body = der[1];
    if (body >= 0x80) {
        size_t count = body & 0x7f;
        if (count == 0 || count > 4 || len < 2 + count) return len;
        body = 0;
        for (size_t i = 0; i < count; i++) body = (body << 8) | der[2 + i];
        head += count;
    }
    return body <= len - head ? head + body : len;
}

/* OpenSSL's oneline form (`/C=BR/CN=Name`), which the UI parses. */
static size_t append_subject(unsigned char *out, size_t cap, size_t used, PCCERT_CONTEXT cert) {
    WCHAR name[512];
    DWORD n = CertNameToStrW(X509_ASN_ENCODING, &cert->pCertInfo->Subject,
                             CERT_X500_NAME_STR | CERT_NAME_STR_CRLF_FLAG | CERT_NAME_STR_NO_QUOTING_FLAG,
                             name, 512);
    if (n <= 1) return used;
    WCHAR oneline[514];
    size_t at = 0;
    oneline[at++] = L'/';
    for (size_t i = 0; name[i] && at < 513; i++) {
        if (name[i] == L'\r') continue;
        oneline[at++] = name[i] == L'\n' ? L'/' : name[i];
    }
    oneline[at] = 0;
    used = append_raw(out, cap, used, "subject=");
    used = append_wide(out, cap, used, oneline);
    return append_raw(out, cap, used, "\n");
}

static DWORD message_dword(HCRYPTMSG message, DWORD param, DWORD fallback) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    return CryptMsgGetParam(message, param, 0, &value, &size) ? value : fallback;
}

static PCCERT_CONTEXT signer_certificate(HCRYPTMSG message, HCERTSTORE store, DWORD index) {
    DWORD size = 0;
    if (!CryptMsgGetParam(message, CMSG_SIGNER_CERT_INFO_PARAM, index, NULL, &size) || size == 0) return NULL;
    CERT_INFO *info = (CERT_INFO *)malloc(size);
    PCCERT_CONTEXT cert = NULL;
    if (info && CryptMsgGetParam(message, CMSG_SIGNER_CERT_INFO_PARAM, index, info, &size)) {
        cert = CertGetSubjectCertificateFromStore(store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, info);
    }
    free(info);
    return cert;
}

int tsuro_native_verify_cms(const unsigned char *der, size_t der_len,
                            const unsigned char *content, size_t content_len,
                            unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap == 0) return -1;
    if (!der || der_len == 0) {
        put_text(out, out_cap, "Assinatura sem conteudo CMS");
        return 2;
    }
    if (content_len > (size_t)INT_MAX || der_len > (size_t)INT_MAX) {
        put_text(out, out_cap, "Documento grande demais para verificacao");
        return 2;
    }
    if (!content || content_len == 0) {
        put_text(out, out_cap, "Conteudo assinado ausente");
        return 2;
    }

    const DWORD encoding = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
    HCRYPTMSG message = CryptMsgOpenToDecode(encoding, CMSG_DETACHED_FLAG, 0, 0, NULL, NULL);
    HCERTSTORE store = NULL;
    int result = 2;
    if (!message || !CryptMsgUpdate(message, der, (DWORD)der_total_len(der, der_len), TRUE) ||
        message_dword(message, CMSG_TYPE_PARAM, 0) != CMSG_SIGNED) {
        put_failure(out, out_cap, "CMS invalido ou nao suportado", GetLastError());
        goto done;
    }

    /* Embedded content would be verified instead of the PDF bytes. */
    DWORD embedded = 0;
    int has_embedded = CryptMsgGetParam(message, CMSG_CONTENT_PARAM, 0, NULL, &embedded) && embedded > 0;
    result = 1;
    if (has_embedded || !CryptMsgUpdate(message, content, (DWORD)content_len, TRUE)) {
        put_text(out, out_cap, "detail=signed content mismatch\n");
        goto done;
    }
    DWORD signers = message_dword(message, CMSG_SIGNER_COUNT_PARAM, 0);
    store = CertOpenStore(CERT_STORE_PROV_MSG, encoding, 0, 0, message);
    if (signers == 0 || !store) {
        put_text(out, out_cap, "detail=no signature in CMS\n");
        goto done;
    }

    size_t used = 0;
    int clock_code = 0;
    for (DWORD i = 0; i < signers; i++) {
        PCCERT_CONTEXT cert = signer_certificate(message, store, i);
        if (!cert) {
            append_raw(out, out_cap, used, "detail=signer certificate not found\n");
            goto done;
        }
        if (i == 0) {
            used = append_subject(out, out_cap, used, cert);
            LONG validity = CertVerifyTimeValidity(NULL, cert->pCertInfo);
            clock_code = validity < 0 ? 4 : validity > 0 ? 3 : 0;
        }
        CMSG_CTRL_VERIFY_SIGNATURE_EX_PARA para;
        memset(&para, 0, sizeof(para));
        para.cbSize = sizeof(para);
        para.dwSignerIndex = i;
        para.dwSignerType = CMSG_VERIFY_SIGNER_CERT;
        para.pvSigner = (void *)cert;
        BOOL ok = CryptMsgControl(message, 0, CMSG_CTRL_VERIFY_SIGNATURE_EX, &para);
        DWORD error = ok ? 0 : GetLastError();
        CertFreeCertificateContext(cert);
        if (!ok) {
            char detail[64];
            snprintf(detail, sizeof(detail), "detail=CryptoAPI 0x%08lX\n", (unsigned long)error);
            append_raw(out, out_cap, used, detail);
            if (error == (DWORD)CRYPT_E_UNKNOWN_ALGO || error == (DWORD)NTE_BAD_ALGID) result = 2;
            goto done;
        }
    }
    if (clock_code != 0) {
        append_raw(out, out_cap, used, clock_code == 4
            ? "detail=certificate_not_yet_valid\n" : "detail=certificate_expired\n");
    }
    result = clock_code;

done:
    if (store) CertCloseStore(store, 0);
    if (message) CryptMsgClose(message);
    return result;
}
/* --- OS appearance probe for ThemePref.System (1 dark, 0 light, -1 unknown). --- */

int tsuro_native_prefers_dark(void) {
    const char *value = getenv("TSURO_OS_THEME");
    if (value && value[0]) {
        if (_stricmp(value, "dark") == 0) return 1;
        if (_stricmp(value, "light") == 0) return 0;
    }
    DWORD light = 1;
    DWORD size = sizeof(light);
    LONG r = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    if (r != ERROR_SUCCESS) return -1;
    return light == 0 ? 1 : 0;
}


/* --- SHA-256 of a downloaded update through Windows CNG. --- */

typedef struct {
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_HASH_HANDLE hash;
    PUCHAR object;
    ULONG hash_len;
} Sha256Ctx;

static void sha256_close(Sha256Ctx *ctx) {
    if (ctx->hash) BCryptDestroyHash(ctx->hash);
    if (ctx->object) free(ctx->object);
    if (ctx->alg) BCryptCloseAlgorithmProvider(ctx->alg, 0);
    memset(ctx, 0, sizeof(*ctx));
}

static int sha256_open(Sha256Ctx *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    ULONG result = 0;
    ULONG object_len = 0;
    if (BCryptOpenAlgorithmProvider(&ctx->alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0) return -1;
    if (BCryptGetProperty(ctx->alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object_len,
                          sizeof(object_len), &result, 0) < 0) {
        sha256_close(ctx);
        return -1;
    }
    if (BCryptGetProperty(ctx->alg, BCRYPT_HASH_LENGTH, (PUCHAR)&ctx->hash_len,
                          sizeof(ctx->hash_len), &result, 0) < 0 ||
        ctx->hash_len != 32u || object_len == 0) {
        sha256_close(ctx);
        return -1;
    }
    ctx->object = (PUCHAR)malloc(object_len);
    if (!ctx->object ||
        BCryptCreateHash(ctx->alg, &ctx->hash, ctx->object, object_len, NULL, 0, 0) < 0) {
        sha256_close(ctx);
        return -1;
    }
    return 0;
}

static int sha256_update(Sha256Ctx *ctx, const unsigned char *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        size_t remain = len - off;
        ULONG chunk = remain > (size_t)0x40000000u ? 0x40000000u : (ULONG)remain;
        if (BCryptHashData(ctx->hash, (PUCHAR)(data + off), chunk, 0) < 0) return -1;
        off += chunk;
    }
    return 0;
}

static int sha256_finish(Sha256Ctx *ctx, unsigned char *out) {
    unsigned char md[32];
    if (ctx->hash_len != 32u || BCryptFinishHash(ctx->hash, md, 32u, 0) < 0) return -1;
    static const char hex[] = "0123456789abcdef";
    for (unsigned int i = 0; i < 32u; i++) {
        out[2u * i] = (unsigned char)hex[md[i] >> 4];
        out[2u * i + 1u] = (unsigned char)hex[md[i] & 15u];
    }
    out[64] = 0;
    return 64;
}

/* Writes 64 lowercase hex digits and returns 64, or -1 on CNG failure. */
int tsuro_native_sha256(const unsigned char *data, size_t len, unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap < 65 || (!data && len > 0)) return -1;
    Sha256Ctx ctx;
    if (sha256_open(&ctx) != 0) return -1;
    int rc = -1;
    if (sha256_update(&ctx, data, len) == 0) rc = sha256_finish(&ctx, out);
    sha256_close(&ctx);
    return rc;
}

/* Streams the file in 64 KiB blocks through CNG and writes 64 lowercase hex
   digits, or returns -1 when the file cannot be read or CNG fails. */
int tsuro_native_sha256_file(const unsigned char *path, size_t path_len,
                             unsigned char *out, size_t out_cap) {
    if (out && out_cap > 0) out[0] = 0;
    if (!out || out_cap < 65 || !path || path_len == 0 || path_len >= 4096) return -1;
    char file[4096];
    memcpy(file, path, path_len);
    file[path_len] = 0;
    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, (int)path_len, NULL, 0);
    if (wlen <= 0 || wlen >= 4096) return -1;
    wchar_t wfile[4096];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, (int)path_len, wfile, wlen) != wlen)
        return -1;
    wfile[wlen] = 0;
    FILE *fp = _wfopen(wfile, L"rb");
    if (!fp) return -1;
    Sha256Ctx ctx;
    if (sha256_open(&ctx) != 0) {
        fclose(fp);
        return -1;
    }
    unsigned char buf[65536];
    size_t got;
    int ok = 1;
    while (ok && (got = fread(buf, 1, sizeof(buf), fp)) > 0) {
        if (sha256_update(&ctx, buf, got) != 0) ok = 0;
    }
    if (ferror(fp)) ok = 0;
    fclose(fp);
    int rc = -1;
    if (ok && sha256_finish(&ctx, out) == 64) rc = 64;
    sha256_close(&ctx);
    return rc;
}

int tsuro_native_set_default_reader(void) {
    HINSTANCE r = ShellExecuteA(NULL, "open", "ms-settings:defaultapps", NULL, NULL,
                                SW_SHOWNORMAL);
    return ((intptr_t)r > 32) ? 4 : -1;
}

/* --- Opening external links (http, https, mailto, tel only). --- */

static int url_scheme_allowed(const char *url, size_t len) {
    static const char *const schemes[] = {"http:", "https:", "mailto:", "tel:"};
    if (!url || len == 0 || len > 4096 || memchr(url, 0, len) != NULL) return 0;
    for (size_t s = 0; s < sizeof(schemes) / sizeof(schemes[0]); s++) {
        size_t n = strlen(schemes[s]);
        if (len <= n) continue;
        size_t i = 0;
        for (; i < n; i++) {
            unsigned char c = (unsigned char)url[i];
            if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
            if (c != (unsigned char)schemes[s][i]) break;
        }
        if (i == n) return 1;
    }
    return 0;
}

/* Hands an allowed URL to the Windows shell opener; never reaches a command
   interpreter. The UTF-8 bytes are widened so non-ASCII URLs survive. Returns
   0 on success, -1 on a rejected URL or shell failure. */
int tsuro_native_open_url(const unsigned char *url, size_t url_len) {
    if (!url_scheme_allowed((const char *)url, url_len)) return -1;
    WCHAR *target = wide_from_utf8(url, url_len);
    if (!target) return -1;
    HINSTANCE r = ShellExecuteW(NULL, L"open", target, NULL, NULL, SW_SHOWNORMAL);
    free(target);
    return ((intptr_t)r > 32) ? 0 : -1;
}
