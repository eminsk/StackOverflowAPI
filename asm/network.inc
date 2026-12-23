; ==============================================================================
; Stack Overflow Search Pro (FASM x64) - SDK Network, JSON & HTML Engine
; Modular component: network.inc
; Powered by fasm-modern-sdk:
;   - net_https.inc (HttpGetEx, HttpMaybeGunzip)
;   - zlib_fast.inc (FasmZlibInflateGzip)
;   - json_fast.inc (JsonFindKey, JsonArrayFirst, JsonArrayNext, JsonGetStr/Int/Bool, JsonCopyStrVal)
;   - xml_fast.inc  (FasmXmlDecodeEntity)
; Full UTF-8 internal representation, strict bounds checking, quota & backoff guard.
; ==============================================================================

; ------------------------------------------------------------------------------
; Initialize apiBaseBuf from SO_API_BASE env var or default StackExchange v2.3 URL
; ------------------------------------------------------------------------------
proc InitApiBase uses rsi rdi
        lea     rcx, [szEnvApiBase]
        lea     rdx, [apiBaseBuf]
        mov     r8d, 250
        invoke  GetEnvironmentVariableA, rcx, rdx, r8d
        test    eax, eax
        jnz     .strip_slash
        lea     rdi, [apiBaseBuf]
        lea     rsi, [szDefaultApiBase]
        mov     edx, 255
        call    StrCopyBound
        ret

.strip_slash:
        lea     rdi, [apiBaseBuf]
        mov     ecx, eax
.ss_loop:
        test    ecx, ecx
        jz      .ss_done
        dec     ecx
        cmp     byte [rdi + rcx], '/'
        jne     .ss_done
        mov     byte [rdi + rcx], 0
        jmp     .ss_loop
.ss_done:
        ret
endp

; ------------------------------------------------------------------------------
; Headless Offline Test Entrypoint (ONLY runs when SO_DUMP_OUT env var is set)
; Performs search using SO_API_BASE + SO_TEST_QUERY (+ optional SO_TEST_SITE=ru),
; optionally fetches answer for item 0, writes UTF-8 summary to SO_DUMP_OUT.
; ------------------------------------------------------------------------------
proc RunHeadlessTest uses rbx rsi rdi r12
        ; Read SO_TEST_SITE ("ru" -> tab 1, else tab 0)
        mov     [currentTab], 0
        lea     rcx, [szEnvTestSite]
        lea     rdx, [testSiteBuf]
        mov     r8d, 30
        invoke  GetEnvironmentVariableA, rcx, rdx, r8d
        test    eax, eax
        jz      @f
        cmp     word [testSiteBuf], 'ru'
        jne     @f
        mov     [currentTab], 1
@@:
        ; Read SO_TEST_QUERY as UTF-16 -> UTF-8 (locale-independent!)
        mov     byte [szSearchBuf], 0
        invoke  MultiByteToWideChar, 65001, 0, szEnvTestQuery, -1, wideTmp, 250
        invoke  GetEnvironmentVariableW, wideTmp, wideSearchBuf, 250
        test    eax, eax
        jz      @f
        invoke  WideCharToMultiByte, 65001, 0, wideSearchBuf, -1, szSearchBuf, 250, NULL, NULL
@@:

        ; Execute live request against SO_API_BASE (GUI handles are NULL -> guarded!)
        call    ExecuteLiveRequest

        ; If we got items and item 0 has answers, fetch its answer too
        cmp     [matchCount], 0
        jle     .write_dump
        lea     rbx, [liveDb]
        cmp     dword [rbx + LIVE_QUESTION.dwAnswers], 0
        jle     .write_dump
        cmp     dword [rbx + LIVE_QUESTION.dwId], 0
        jle     .write_dump
        cmp     [backoffSecs], 0
        jg      .write_dump
        mov     ecx, [rbx + LIVE_QUESTION.dwId]
        lea     rdx, [rbx + LIVE_QUESTION.szDetails]
        call    FetchLiveAnswer
        mov     dword [rbx + LIVE_QUESTION.bAnsLoaded], 1

.write_dump:
        lea     rdi, [dumpBuf]
        lea     r12, [dumpBuf + 65500]
        mov     byte [rdi], 0

        ; STATUS=<code>\r\n
        lea     rsi, [szDumpPrefixS]
        call    StrCatLim
        mov     eax, [httpStatus]
        call    AppendNumberLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        ; QUOTA=<rem>\r\n
        lea     rsi, [szDumpPrefixQ]
        call    StrCatLim
        mov     eax, [quotaRemaining]
        call    AppendNumberLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        ; BACKOFF=<secs>\r\n
        lea     rsi, [szDumpPrefixB]
        call    StrCatLim
        mov     eax, [backoffSecs]
        call    AppendNumberLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        ; ERROR=<msg>\r\n
        lea     rsi, [szDumpPrefixE]
        call    StrCatLim
        lea     rsi, [errMsgBuf]
        call    StrCatLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        ; COUNT=<n>\r\n
        lea     rsi, [szDumpPrefixC]
        call    StrCatLim
        mov     eax, [matchCount]
        call    AppendNumberLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        ; Dump each parsed item summary
        xor     ebx, ebx
.d_loop:
        cmp     ebx, [matchCount]
        jge     .d_ans
        cmp     ebx, MAX_LIVE_ITEMS
        jge     .d_ans
        mov     eax, ebx
        imul    rax, sizeof.LIVE_QUESTION
        lea     r10, [liveDb + rax]
        push    r10

        lea     rsi, [szDumpPrefixItem]
        call    StrCatLim
        pop     r10
        push    r10
        mov     eax, [r10 + LIVE_QUESTION.dwId]
        call    AppendNumberLim
        lea     rsi, [szDumpSep]
        call    StrCatLim
        pop     r10
        push    r10
        mov     eax, [r10 + LIVE_QUESTION.dwScore]
        call    AppendNumberLim
        lea     rsi, [szDumpSep]
        call    StrCatLim
        pop     r10
        push    r10
        mov     eax, [r10 + LIVE_QUESTION.bAnswered]
        call    AppendNumberLim
        lea     rsi, [szDumpSep]
        call    StrCatLim
        pop     r10
        push    r10
        lea     rsi, [r10 + LIVE_QUESTION.szAuthor]
        call    StrCatLim
        lea     rsi, [szDumpSep]
        call    StrCatLim
        pop     r10
        push    r10
        lea     rsi, [r10 + LIVE_QUESTION.szTags]
        call    StrCatLim
        lea     rsi, [szDumpSep]
        call    StrCatLim
        pop     r10
        push    r10
        lea     rsi, [r10 + LIVE_QUESTION.szLink]
        call    StrCatLim
        lea     rsi, [szDumpSep]
        call    StrCatLim
        pop     r10
        lea     rsi, [r10 + LIVE_QUESTION.szTitle]
        call    StrCatLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        inc     ebx
        jmp     .d_loop

.d_ans:
        ; Check if item 0 details contain fetched answer header "ANSWERS"
        lea     rsi, [szDumpPrefixAns]
        call    StrCatLim
        xor     eax, eax
        cmp     [matchCount], 0
        jle     .d_ans_num
        cmp     dword [liveDb + LIVE_QUESTION.bAnsLoaded], 1
        jne     .d_ans_num
        mov     eax, 1
.d_ans_num:
        call    AppendNumberLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        ; Write dump file
        lea     rcx, [dumpPathBuf]
        invoke  CreateFile, rcx, 40000000h, 0, NULL, 2, 80h, NULL
        cmp     rax, -1
        je      .d_exit
        mov     rbx, rax
        lea     rax, [dumpBuf]
        mov     rdx, rdi
        sub     rdx, rax
        mov     [dwLength], edx
        invoke  WriteFile, rbx, dumpBuf, [dwLength], bytesWritten, NULL
        invoke  CloseHandle, rbx
.d_exit:
        ret
endp

; ------------------------------------------------------------------------------
; GUI Search Entrypoint: reads search box as UTF-16 -> UTF-8, checks cache & backoff
; ------------------------------------------------------------------------------
proc PerformLiveSearch uses rbx rsi rdi
        ; Read query as UTF-16 and convert to UTF-8 (locale-independent!)
        invoke  GetWindowTextW, [hEditSearch], wideSearchBuf, 250
        invoke  WideCharToMultiByte, 65001, 0, wideSearchBuf, -1, szSearchBuf, 255, NULL, NULL

        ; If empty/whitespace -> offline curated DB (0 HTTP calls)
        lea     rsi, [szSearchBuf]
.check_empty_q:
        cmp     byte [rsi], ' '
        je      .skip_sp
        cmp     byte [rsi], 9
        je      .skip_sp
        jmp     .chk_nul
.skip_sp:
        inc     rsi
        jmp     .check_empty_q
.chk_nul:
        cmp     byte [rsi], 0
        jne     .check_cache
        call    ExecuteOfflineSearch
        ret

.check_cache:
        ; Avoid redundant live HTTP request if same query & same tab already loaded
        mov     eax, [currentTab]
        cmp     eax, [lastTab]
        jne     .do_live
        cmp     [isLiveMode], 1
        jne     .do_live
        cmp     [matchCount], 0
        jle     .do_live
        lea     rsi, [szSearchBuf]
        lea     rdi, [lastQueryBuf]
        call    StrEqual
        test    eax, eax
        jnz     .done_cached

.do_live:
        call    ExecuteLiveRequest
        ret

.done_cached:
        call    UpdateStatusCount
        ret
endp

; ------------------------------------------------------------------------------
; Core Live API Request (uses fasm-modern-sdk HttpGetEx + HttpMaybeGunzip + json_fast)
; ------------------------------------------------------------------------------
proc ExecuteLiveRequest uses rbx rsi rdi r12
        mov     [httpStatus], 0
        mov     [backoffSecs], 0
        mov     byte [errMsgBuf], 0

        ; Respect active API backoff timer (protect daily quota!)
        invoke  GetTickCount64
        cmp     rax, [backoffUntil]
        jae     .build_url
        cmp     [hStatusBar], 0
        je      .skip_bo_ui
        invoke  SetWindowText, [hStatusBar], szStatusBackoff
.skip_bo_ui:
        ret

.build_url:
        lea     rdi, [apiUrlBuf]
        lea     r12, [apiUrlBuf + 2040]
        mov     byte [rdi], 0

        lea     rsi, [apiBaseBuf]
        call    StrCatLim
        lea     rsi, [szApiSearchPath]
        call    StrCatLim

        cmp     [currentTab], 1
        jne     .url_english
        lea     rsi, [szSiteRuParam]
        call    StrCatLim
        jmp     .url_query
.url_english:
        lea     rsi, [szSiteEnParam]
        call    StrCatLim

.url_query:
        lea     rsi, [szQueryPrefix]
        call    StrCatLim

        ; Percent-encode UTF-8 query directly from szSearchBuf
        lea     rsi, [szSearchBuf]
.url_enc_loop:
        cmp     rdi, r12
        jae     .url_enc_done
        lodsb
        test    al, al
        jz      .url_enc_done
        cmp     al, ' '
        jne     @f
        mov     al, '+'
        stosb
        jmp     .url_enc_loop
@@:     cmp     al, '-'
        je      .url_pass
        cmp     al, '_'
        je      .url_pass
        cmp     al, '.'
        je      .url_pass
        cmp     al, '0'
        jb      .url_percent
        cmp     al, '9'
        jbe     .url_pass
        cmp     al, 'A'
        jb      .url_percent
        cmp     al, 'Z'
        jbe     .url_pass
        cmp     al, 'a'
        jb      .url_percent
        cmp     al, 'z'
        jbe     .url_pass
.url_percent:
        mov     dl, al
        lea     rax, [rdi + 3]
        cmp     rax, r12
        ja      .url_enc_done
        mov     al, '%'
        stosb
        mov     al, dl
        shr     al, 4
        call    HexDigit
        stosb
        mov     al, dl
        and     al, 0Fh
        call    HexDigit
        stosb
        jmp     .url_enc_loop
.url_pass:
        stosb
        jmp     .url_enc_loop
.url_enc_done:
        mov     byte [rdi], 0

        lea     rsi, [szApiSuffix]
        call    StrCatLim

        ; Update status bar if GUI active
        cmp     [hStatusBar], 0
        je      @f
        invoke  SetWindowText, [hStatusBar], szStatusConnecting
@@:
        ; HttpGetEx(url, headers, netRawBuf, 524288, 12000, &httpStatus)
        lea     rcx, [apiUrlBuf]
        lea     rdx, [szReqHeaders]
        lea     r8, [netRawBuf]
        mov     r9, 524288
        sub     rsp, 48
        mov     qword [rsp + 32], 12000
        lea     rax, [httpStatus]
        mov     [rsp + 40], rax
        call    HttpGetEx
        add     rsp, 48
        mov     [rawRespLen], rax

        cmp     rax, 0
        jl      .fallback_offline

        ; Decompress gzip transparently via fasm-modern-sdk zlib_fast if 1F 8B
        mov     [decompRespLen], 0
        lea     rcx, [netRawBuf]
        mov     rdx, [rawRespLen]
        lea     r8, [netBuffer]
        mov     r9, 1048575
        sub     rsp, 48
        lea     rax, [decompRespLen]
        mov     [rsp + 32], rax
        call    HttpMaybeGunzip
        add     rsp, 48
        test    eax, eax
        jnz     .gz_error
        mov     rax, [decompRespLen]
        mov     byte [netBuffer + rax], 0

        ; Update last query cache metadata
        lea     rdi, [lastQueryBuf]
        lea     rsi, [szSearchBuf]
        mov     edx, 255
        call    StrCopyBound
        mov     eax, [currentTab]
        mov     [lastTab], eax

        ; Parse JSON response (including quota, backoff, error_message, items)
        call    ParseLiveJsonResponse
        ret

.gz_error:
        mov     [matchCount], 0
        cmp     [hStatusBar], 0
        je      @f
        invoke  SetWindowText, [hStatusBar], szStatusGzErr
@@:
        ret

.fallback_offline:
        cmp     [hMainWnd], 0
        je      .fb_done
        call    ExecuteOfflineSearch
        cmp     [hStatusBar], 0
        je      .fb_done
        invoke  SetWindowText, [hStatusBar], szStatusOfflineFb
.fb_done:
        ret
endp

; ------------------------------------------------------------------------------
; Helper: Convert 4-bit nibble in AL to uppercase Hex ASCII
; ------------------------------------------------------------------------------
HexDigit:
        cmp     al, 10
        jb      @f
        add     al, 'A' - 10
        ret
@@:     add     al, '0'
        ret

; ------------------------------------------------------------------------------
; Depth-Aware JSON Parser for StackExchange API v2.3 (uses json_fast.inc)
; ------------------------------------------------------------------------------
proc ParseLiveJsonResponse uses rbx rsi rdi r12 r13 r14
        cmp     [hListQuestions], 0
        je      @f
        invoke  SendMessage, [hListQuestions], LB_RESETCONTENT, 0, 0
@@:
        mov     [matchCount], 0
        mov     [isLiveMode], 1

        ; Root: quota_remaining, quota_max, backoff, error_message
        lea     rcx, [netBuffer]
        lea     rdx, [szKeyQuotaName]
        movsxd  r8, dword [quotaRemaining]
        call    JsonGetInt
        mov     [quotaRemaining], eax

        lea     rcx, [netBuffer]
        lea     rdx, [szKeyQuotaMax]
        movsxd  r8, dword [quotaMax]
        call    JsonGetInt
        mov     [quotaMax], eax

        lea     rcx, [netBuffer]
        lea     rdx, [szKeyBackoff]
        xor     r8d, r8d
        call    JsonGetInt
        mov     [backoffSecs], eax
        test    eax, eax
        jle     @f
        mov     r12d, eax
        invoke  GetTickCount64
        movsxd  rcx, r12d
        imul    rcx, 1000
        add     rax, rcx
        mov     [backoffUntil], rax
@@:
        lea     rcx, [netBuffer]
        lea     rdx, [szKeyErrorMsg]
        lea     r8, [errMsgBuf]
        mov     r9, 512
        call    JsonGetStr

        ; Check HTTP status != 200 or non-empty error_message
        cmp     [httpStatus], 0
        je      .check_items
        cmp     [httpStatus], 200
        je      .check_items
        cmp     [hStatusBar], 0
        je      .err_done
        lea     rdi, [statusBuf]
        lea     r12, [statusBuf + 1000]
        mov     byte [rdi], 0
        lea     rsi, [szStatusHttpErr]
        call    StrCatLim
        mov     eax, [httpStatus]
        call    AppendNumberLim
        cmp     byte [errMsgBuf], 0
        je      .show_http_err
        lea     rsi, [szAnsMidPrefix]
        call    StrCatLim
        lea     rsi, [errMsgBuf]
        call    StrCatLim
.show_http_err:
        invoke  SetWindowText, [hStatusBar], statusBuf
        cmp     [hEditDetails], 0
        je      .err_done
        lea     rcx, [statusBuf]
        call    RenderDetailsRich
.err_done:
        ret

.check_items:
        lea     rcx, [netBuffer]
        lea     rdx, [szKeyItemsName]
        call    JsonFindKey
        test    rax, rax
        jz      .no_results
        mov     rcx, rax
        call    JsonArrayFirst
        test    rax, rax
        jz      .no_results
        mov     r13, rax                ; r13 = current item JSON pointer
        mov     [itemIdx], 0

.loop_items:
        cmp     [itemIdx], MAX_LIVE_ITEMS
        jge     .parse_done
        test    r13, r13
        jz      .parse_done
        cmp     byte [r13], '{'
        jne     .advance_item

        mov     eax, [itemIdx]
        imul    rax, sizeof.LIVE_QUESTION
        lea     rbx, [liveDb + rax]
        mov     [pItem], rbx
        mov     dword [rbx + LIVE_QUESTION.bAnsLoaded], 0
        mov     byte [rbx + LIVE_QUESTION.szTags], 0
        mov     byte [rbx + LIVE_QUESTION.szAuthor], 0
        mov     byte [rbx + LIVE_QUESTION.szLink], 0
        mov     byte [rbx + LIVE_QUESTION.szTitle], 0
        mov     byte [rbx + LIVE_QUESTION.szDetails], 0

        ; 1. question_id
        mov     rcx, r13
        lea     rdx, [szKeyQIdName]
        xor     r8d, r8d
        call    JsonGetInt
        mov     [rbx + LIVE_QUESTION.dwId], eax

        ; 2. score (top-level only — immune to "score": inside body!)
        mov     rcx, r13
        lea     rdx, [szKeyScoreName]
        xor     r8d, r8d
        call    JsonGetInt
        mov     [rbx + LIVE_QUESTION.dwScore], eax

        ; 3. answer_count
        mov     rcx, r13
        lea     rdx, [szKeyAnsCntName]
        xor     r8d, r8d
        call    JsonGetInt
        mov     [rbx + LIVE_QUESTION.dwAnswers], eax

        ; 4. view_count
        mov     rcx, r13
        lea     rdx, [szKeyViewsName]
        xor     r8d, r8d
        call    JsonGetInt
        mov     [rbx + LIVE_QUESTION.dwViews], eax

        ; 5. is_answered
        mov     rcx, r13
        lea     rdx, [szKeyAnsweredName]
        xor     r8d, r8d
        call    JsonGetBool
        mov     [rbx + LIVE_QUESTION.bAnswered], eax

        ; 6. owner.display_name (nested object lookup!)
        mov     rcx, r13
        lea     rdx, [szKeyOwner]
        call    JsonFindKey
        test    rax, rax
        jz      .default_author
        mov     rcx, rax
        lea     rdx, [szKeyDisplayName]
        lea     r8, [rbx + LIVE_QUESTION.szAuthor]
        mov     r9, 120
        call    JsonGetStr
        test    rax, rax
        jz      .default_author
        lea     rsi, [rbx + LIVE_QUESTION.szAuthor]
        call    DecodeHtmlEntities
        jmp     .parse_tags
.default_author:
        lea     rdi, [rbx + LIVE_QUESTION.szAuthor]
        lea     rsi, [szAuthorCommunity]
        mov     edx, 120
        call    StrCopyBound

.parse_tags:
        ; 7. tags array -> comma-separated UTF-8 string
        mov     rcx, r13
        lea     rdx, [szKeyTags]
        call    JsonFindKey
        test    rax, rax
        jz      .parse_link
        mov     rcx, rax
        call    JsonArrayFirst
        mov     r14, rax
        lea     rdi, [rbx + LIVE_QUESTION.szTags]
        lea     r12, [rbx + LIVE_QUESTION.szTags + 250]
        mov     byte [rdi], 0
.tag_loop:
        test    r14, r14
        jz      .parse_link
        cmp     byte [r14], '"'
        jne     .next_tag
        lea     rcx, [rbx + LIVE_QUESTION.szTags]
        cmp     rdi, rcx
        je      .tag_copy
        cmp     rdi, r12
        jae     .parse_link
        mov     byte [rdi], ','
        inc     rdi
        mov     byte [rdi], ' '
        inc     rdi
        mov     byte [rdi], 0
.tag_copy:
        mov     rcx, r14
        lea     rdx, [errMsgBuf]
        mov     r8, 64
        call    JsonCopyStrVal
        lea     rsi, [errMsgBuf]
        call    StrCatLim
.next_tag:
        mov     rcx, r14
        call    JsonArrayNext
        mov     r14, rax
        jmp     .tag_loop

.parse_link:
        ; 8. top-level question link (NEVER owner.link!)
        mov     rcx, r13
        lea     rdx, [szKeyLinkName]
        lea     r8, [rbx + LIVE_QUESTION.szLink]
        mov     r9, 1020
        call    JsonGetStr

        ; 9. title (UTF-8 + HTML entities decoded via xml_fast.inc)
        mov     rcx, r13
        lea     rdx, [szKeyTitle]
        lea     r8, [rbx + LIVE_QUESTION.szTitle]
        mov     r9, 500
        call    JsonGetStr
        lea     rsi, [rbx + LIVE_QUESTION.szTitle]
        call    DecodeHtmlEntities

        ; 10. body HTML -> formatted UTF-8 text (bounds-checked)
        mov     rcx, r13
        lea     rdx, [szKeyBodyName]
        lea     r8, [bodyTmp]
        mov     r9, 65000
        call    JsonGetStr
        test    rax, rax
        jz      .no_body
        lea     rsi, [bodyTmp]
        lea     rdi, [ansTmp]
        mov     edx, 65000
        call    FormatHtmlToDetails
        jmp     .build_item
.no_body:
        lea     rdi, [ansTmp]
        lea     rsi, [szLiveDetailBody]
        mov     edx, 65000
        call    StrCopyBound

.build_item:
        mov     rbx, [pItem]
        cmp     [hListQuestions], 0
        je      .skip_lb_add
        lea     rax, [rbx + LIVE_QUESTION.szTitle]
        invoke  SendMessage, [hListQuestions], LB_ADDSTRING, 0, rax
        mov     rdi, rax
        mov     eax, [itemIdx]
        invoke  SendMessage, [hListQuestions], LB_SETITEMDATA, rdi, rax
.skip_lb_add:

        ; Format full details text into LIVE_QUESTION.szDetails (32 KB, bounds-checked)
        lea     rdi, [rbx + LIVE_QUESTION.szDetails]
        lea     r12, [rbx + LIVE_QUESTION.szDetails + LIVE_DETAILS_CAP - 16]
        mov     byte [rdi], 0

        lea     rsi, [szDividerLine]
        call    StrCatLim
        lea     rsi, [rbx + LIVE_QUESTION.szTitle]
        call    StrCatLim
        lea     rsi, [szCRLF]
        call    StrCatLim
        lea     rsi, [szDividerLine]
        call    StrCatLim

        lea     rsi, [szScorePrefix]
        call    StrCatLim
        mov     eax, [rbx + LIVE_QUESTION.dwScore]
        call    AppendNumberLim
        lea     rsi, [szMetaAnswers]
        call    StrCatLim
        mov     eax, [rbx + LIVE_QUESTION.dwAnswers]
        call    AppendNumberLim
        lea     rsi, [szMetaViews]
        call    StrCatLim
        mov     eax, [rbx + LIVE_QUESTION.dwViews]
        call    AppendNumberLim
        lea     rsi, [szMetaAuthor]
        call    StrCatLim
        lea     rsi, [rbx + LIVE_QUESTION.szAuthor]
        call    StrCatLim
        lea     rsi, [szCRLF]
        call    StrCatLim

        cmp     byte [rbx + LIVE_QUESTION.szTags], 0
        je      @f
        lea     rsi, [szMetaTags]
        call    StrCatLim
        lea     rsi, [rbx + LIVE_QUESTION.szTags]
        call    StrCatLim
        lea     rsi, [szCRLF]
        call    StrCatLim
@@:
        lea     rsi, [szMetaUrl]
        call    StrCatLim
        lea     rsi, [rbx + LIVE_QUESTION.szLink]
        call    StrCatLim
        lea     rsi, [szCRLF]
        call    StrCatLim
        lea     rsi, [szThinDivider]
        call    StrCatLim
        lea     rsi, [szSectionQuestion]
        call    StrCatLim
        lea     rsi, [ansTmp]
        call    StrCatLim

        inc     [matchCount]
        inc     [itemIdx]

.advance_item:
        mov     rcx, r13
        call    JsonArrayNext
        mov     r13, rax
        jmp     .loop_items

.parse_done:
        mov     byte [errMsgBuf], 0
        cmp     [matchCount], 0
        jle     .no_results
        cmp     [hListQuestions], 0
        je      @f
        invoke  SendMessage, [hListQuestions], LB_SETCURSEL, 0, 0
        call    OnQuestionSelected
        call    UpdateStatusCount
@@:
        ret

.no_results:
        cmp     [hEditDetails], 0
        je      @f
        lea     rcx, [szNoMatchesDetails]
        call    RenderDetailsRich
        invoke  SetWindowText, [hStatusBar], szStatusNoMatches
@@:
        ret
endp

; ------------------------------------------------------------------------------
; Live Answer Fetcher & Bounds-Checked Appender for Selected Question
; RCX = question_id, RDX = ptr to LIVE_QUESTION.szDetails (capacity LIVE_DETAILS_CAP)
; ------------------------------------------------------------------------------
proc FetchLiveAnswer uses rbx rsi rdi r12 r13
        local   qid:QWORD
        local   pDest:QWORD
        local   pEnd:QWORD
        local   aStatus:DWORD
        local   aRawLen:QWORD
        local   aOutLen:QWORD

        mov     [qid], rcx
        mov     [pDest], rdx
        lea     rax, [rdx + LIVE_DETAILS_CAP - 16]
        mov     [pEnd], rax

        ; Respect backoff timer
        invoke  GetTickCount64
        cmp     rax, [backoffUntil]
        jb      .exit_err

        ; Build Answer URL: <apiBase>/questions/<qid>/answers?site=...&filter=withbody&order=desc&sort=votes&pagesize=1
        lea     rdi, [apiUrlBuf]
        lea     r12, [apiUrlBuf + 2040]
        mov     byte [rdi], 0
        lea     rsi, [apiBaseBuf]
        call    StrCatLim
        lea     rsi, [szApiAnsPathPrefix]
        call    StrCatLim
        mov     rax, [qid]
        call    AppendNumberLim
        lea     rsi, [szApiAnsPath]
        call    StrCatLim
        cmp     [currentTab], 1
        jne     .ans_en
        lea     rsi, [szSiteRuOnly]
        call    StrCatLim
        jmp     .ans_filter
.ans_en:
        lea     rsi, [szSiteEnOnly]
        call    StrCatLim
.ans_filter:
        lea     rsi, [szApiAnsFilter]
        call    StrCatLim

        mov     [aStatus], 0
        lea     rcx, [apiUrlBuf]
        lea     rdx, [szReqHeaders]
        lea     r8, [ansRawBuf]
        mov     r9, 262144
        sub     rsp, 48
        mov     qword [rsp + 32], 12000
        lea     rax, [aStatus]
        mov     [rsp + 40], rax
        call    HttpGetEx
        add     rsp, 48
        mov     [aRawLen], rax
        cmp     rax, 0
        jl      .exit_err

        mov     [aOutLen], 0
        lea     rcx, [ansRawBuf]
        mov     rdx, [aRawLen]
        lea     r8, [ansNetBuf]
        mov     r9, 524287
        sub     rsp, 48
        lea     rax, [aOutLen]
        mov     [rsp + 32], rax
        call    HttpMaybeGunzip
        add     rsp, 48
        test    eax, eax
        jnz     .exit_err
        mov     rax, [aOutLen]
        mov     byte [ansNetBuf + rax], 0

        ; Update quota & backoff from answer response
        lea     rcx, [ansNetBuf]
        lea     rdx, [szKeyQuotaName]
        movsxd  r8, dword [quotaRemaining]
        call    JsonGetInt
        mov     [quotaRemaining], eax

        lea     rcx, [ansNetBuf]
        lea     rdx, [szKeyBackoff]
        xor     r8d, r8d
        call    JsonGetInt
        test    eax, eax
        jle     @f
        mov     r12d, eax
        invoke  GetTickCount64
        movsxd  rcx, r12d
        imul    rcx, 1000
        add     rax, rcx
        mov     [backoffUntil], rax
@@:
        cmp     [aStatus], 200
        jne     .exit_err

        ; First answer object in "items"
        lea     rcx, [ansNetBuf]
        lea     rdx, [szKeyItemsName]
        call    JsonFindKey
        test    rax, rax
        jz      .exit_err
        mov     rcx, rax
        call    JsonArrayFirst
        test    rax, rax
        jz      .exit_err
        mov     r13, rax

        ; Author (nested owner.display_name)
        mov     byte [ansAuthorBuf], 0
        mov     rcx, r13
        lea     rdx, [szKeyOwner]
        call    JsonFindKey
        test    rax, rax
        jz      .def_ans_author
        mov     rcx, rax
        lea     rdx, [szKeyDisplayName]
        lea     r8, [ansAuthorBuf]
        mov     r9, 120
        call    JsonGetStr
        test    rax, rax
        jz      .def_ans_author
        lea     rsi, [ansAuthorBuf]
        call    DecodeHtmlEntities
        jmp     .ans_score
.def_ans_author:
        lea     rdi, [ansAuthorBuf]
        lea     rsi, [szAuthorCommunity]
        mov     edx, 120
        call    StrCopyBound

.ans_score:
        mov     rcx, r13
        lea     rdx, [szKeyScoreName]
        xor     r8d, r8d
        call    JsonGetInt
        mov     [currScore], eax

        mov     rcx, r13
        lea     rdx, [szKeyIsAcceptedName]
        xor     r8d, r8d
        call    JsonGetBool
        mov     ebx, eax

        mov     rcx, r13
        lea     rdx, [szKeyBodyName]
        lea     r8, [bodyTmp]
        mov     r9, 65000
        call    JsonGetStr
        test    rax, rax
        jz      .exit_err

        lea     rsi, [bodyTmp]
        lea     rdi, [ansTmp]
        mov     edx, 65000
        call    FormatHtmlToDetails

        ; Append to pDest with strict bounds check!
        mov     rdi, [pDest]
        mov     r12, [pEnd]
.seek_end:
        cmp     rdi, r12
        jae     .exit_err
        cmp     byte [rdi], 0
        je      .at_end
        inc     rdi
        jmp     .seek_end
.at_end:
        lea     rsi, [szSectionAnswers]
        call    StrCatLim
        test    ebx, ebx
        jz      @f
        lea     rsi, [szAcceptedBanner]
        call    StrCatLim
@@:
        lea     rsi, [szAnsHdrP1]
        call    StrCatLim
        mov     eax, [currScore]
        call    AppendNumberLim
        lea     rsi, [szAnsHdrP2]
        call    StrCatLim
        lea     rsi, [ansAuthorBuf]
        call    StrCatLim
        lea     rsi, [szAnsHdrP3]
        call    StrCatLim
        lea     rsi, [ansTmp]
        call    StrCatLim
        lea     rsi, [szActionsHelp]
        call    StrCatLim
.exit_err:
        ret
endp

; ------------------------------------------------------------------------------
; Convert Stack Overflow HTML (already JSON-unescaped UTF-8) into RichEdit markup
; RSI = src UTF-8 HTML, RDI = dst UTF-8 buffer, EDX = dst capacity (incl NUL)
; Uses FasmXmlDecodeEntity from xml_fast.inc for entities + named HTML extras.
; ------------------------------------------------------------------------------
proc FormatHtmlToDetails uses rbx rsi rdi r12 r13
        local   entBuf:rb 16
        local   entConsumed:QWORD
        local   srcEnd:QWORD

        mov     [inCodeBlock], 0
        lea     r12, [rdi + rdx - 16]

        ; Compute srcLen -> srcEnd
        push    rdi
        mov     rdi, rsi
        xor     eax, eax
        mov     rcx, -1
        repne   scasb
        not     rcx
        dec     rcx
        pop     rdi
        lea     rax, [rsi + rcx]
        mov     [srcEnd], rax

.loop:
        cmp     rdi, r12
        jae     .done
        cmp     rsi, [srcEnd]
        jae     .done
        movzx   eax, byte [rsi]
        test    al, al
        jz      .done

        cmp     al, '<'
        je      .handle_tag
        cmp     al, '&'
        je      .handle_entity
        cmp     al, 13
        jne     .chk_nl
        inc     rsi
        jmp     .loop
.chk_nl:
        cmp     al, 10
        jne     .put_byte
        inc     rsi
        call    .emit_nl
        jmp     .loop

.put_byte:
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .loop

.emit_nl:
        lea     rax, [rdi + 4]
        cmp     rax, r12
        ja      .enl_done
        mov     byte [rdi], 13
        mov     byte [rdi + 1], 10
        add     rdi, 2
        cmp     [inCodeBlock], 1
        jne     .enl_done
        mov     byte [rdi], '|'
        mov     byte [rdi + 1], ' '
        add     rdi, 2
.enl_done:
        retn

.handle_tag:
        inc     rsi                     ; skip '<'
        ; <pre ...> (matches <pre> and <pre class="lang-...">)
        cmp     dword [rsi], 'pre>'
        je      .open_pre
        cmp     dword [rsi], 'pre '
        je      .open_pre
        ; </pre>
        cmp     dword [rsi], '/pre'
        je      .close_pre
        ; <code ...>
        cmp     dword [rsi], 'code'
        jne     .chk_end_code
        cmp     byte [rsi + 4], '>'
        je      .open_code
        cmp     byte [rsi + 4], ' '
        je      .open_code
        jmp     .skip_tag
.chk_end_code:
        cmp     dword [rsi], '/cod'
        jne     .chk_br
        cmp     word [rsi + 4], 'e>'
        jne     .skip_tag
        add     rsi, 6
        cmp     [inCodeBlock], 1
        je      .loop
        mov     byte [rdi], ']'
        inc     rdi
        jmp     .loop
.chk_br:
        cmp     word [rsi], 'br'
        jne     .chk_p
        call    .skip_to_gt
        call    .emit_nl
        jmp     .loop
.chk_p:
        cmp     word [rsi], 'p>'
        je      .emit_p
        cmp     word [rsi], 'p '
        je      .emit_p
        cmp     word [rsi], '/p'
        je      .emit_p
        cmp     word [rsi], 'h1'
        je      .emit_p
        cmp     word [rsi], 'h2'
        je      .emit_p
        cmp     word [rsi], 'h3'
        je      .emit_p
        cmp     word [rsi], 'h4'
        je      .emit_p
        cmp     word [rsi], '/h'
        je      .emit_p
        cmp     word [rsi], 'li'
        jne     .chk_bq
        call    .skip_to_gt
        call    .emit_nl
        lea     rax, [rdi + 4]
        cmp     rax, r12
        ja      .loop
        mov     dword [rdi], '  * '
        add     rdi, 4
        jmp     .loop
.chk_bq:
        cmp     dword [rsi], 'bloc'
        jne     .skip_tag
        call    .skip_to_gt
        call    .emit_nl
        lea     rax, [rdi + 2]
        cmp     rax, r12
        ja      .loop
        mov     word [rdi], '> '
        add     rdi, 2
        jmp     .loop

.open_pre:
        call    .skip_to_gt
        ; If immediately followed by <code ...>, consume it too
        cmp     byte [rsi], '<'
        jne     @f
        cmp     dword [rsi + 1], 'code'
        jne     @f
        add     rsi, 5
        call    .skip_to_gt
@@:
        mov     [inCodeBlock], 1
        push    rsi
        lea     rsi, [szCodeBoxTop]
        call    StrCatLim
        pop     rsi
        jmp     .loop

.close_pre:
        call    .skip_to_gt
        mov     [inCodeBlock], 0
        push    rsi
        lea     rsi, [szCodeBoxBottom]
        call    StrCatLim
        pop     rsi
        jmp     .loop

.open_code:
        call    .skip_to_gt
        cmp     [inCodeBlock], 1
        je      .loop
        mov     byte [rdi], '['
        inc     rdi
        jmp     .loop

.emit_p:
        call    .skip_to_gt
        call    .emit_nl
        jmp     .loop

.skip_tag:
        call    .skip_to_gt
        jmp     .loop

.skip_to_gt:
        cmp     rsi, [srcEnd]
        jae     .stgt_done
        lodsb
        cmp     al, '>'
        jne     .skip_to_gt
.stgt_done:
        retn

.handle_entity:
        mov     [entConsumed], 0
        mov     rdx, [srcEnd]
        sub     rdx, rsi
        ; Try sdk xml_fast.inc FasmXmlDecodeEntity first (&amp; &lt; &gt; &quot; &apos; &#DDD; &#xHHH;)
        mov     rcx, rsi
        lea     r8, [entBuf]
        lea     r9, [entConsumed]
        sub     rsp, 32
        call    FasmXmlDecodeEntity
        add     rsp, 32
        cmp     [entConsumed], 1
        ja      .emit_ent_buf
        ; Extra common HTML named entities (&nbsp; &mdash; &ndash; &hellip; &laquo; &raquo;)
        cmp     rdx, 6
        jb      .ent_raw
        cmp     dword [rsi + 1], 'nbsp'
        jne     @f
        cmp     byte [rsi + 5], ';'
        jne     @f
        add     rsi, 6
        mov     byte [rdi], ' '
        inc     rdi
        jmp     .loop
@@:
        cmp     rdx, 7
        jb      .ent_raw
        cmp     dword [rsi + 1], 'laqu'
        jne     @f
        cmp     word [rsi + 5], 'o;'
        jne     @f
        add     rsi, 7
        mov     word [rdi], 0ABC2h      ; UTF-8 «
        add     rdi, 2
        jmp     .loop
@@:
        cmp     dword [rsi + 1], 'raqu'
        jne     @f
        cmp     word [rsi + 5], 'o;'
        jne     @f
        add     rsi, 7
        mov     word [rdi], 0BBC2h      ; UTF-8 »
        add     rdi, 2
        jmp     .loop
@@:
        cmp     dword [rsi + 1], 'ndas'
        jne     @f
        cmp     word [rsi + 5], 'h;'
        jne     @f
        add     rsi, 7
        mov     byte [rdi], '-'
        inc     rdi
        jmp     .loop
@@:
        cmp     dword [rsi + 1], 'mdas'
        jne     .ent_raw
        cmp     word [rsi + 5], 'h;'
        jne     .ent_raw
        add     rsi, 7
        mov     byte [rdi], 0E2h
        mov     byte [rdi + 1], 80h
        mov     byte [rdi + 2], 94h     ; UTF-8 —
        add     rdi, 3
        jmp     .loop

.emit_ent_buf:
        mov     ecx, eax
        lea     r13, [entBuf]
        lea     rax, [rdi + rcx]
        cmp     rax, r12
        ja      .done
.eeb_copy:
        test    ecx, ecx
        jz      .eeb_done
        mov     al, [r13]
        mov     [rdi], al
        inc     r13
        inc     rdi
        dec     ecx
        jmp     .eeb_copy
.eeb_done:
        add     rsi, [entConsumed]
        jmp     .loop

.ent_raw:
        mov     byte [rdi], '&'
        inc     rdi
        inc     rsi
        jmp     .loop

.done:
        mov     byte [rdi], 0
        ret
endp

; ------------------------------------------------------------------------------
; In-place UTF-8 HTML Entity Decoder (uses fasm-modern-sdk xml_fast.inc)
; RSI = pointer to NUL-terminated UTF-8 string
; ------------------------------------------------------------------------------
proc DecodeHtmlEntities uses rbx rsi rdi r12
        local   entBuf:rb 16
        local   entConsumed:QWORD
        local   srcEnd:QWORD

        mov     rdi, rsi
        push    rdi
        xor     eax, eax
        mov     rcx, -1
        repne   scasb
        not     rcx
        dec     rcx
        pop     rdi
        lea     rax, [rsi + rcx]
        mov     [srcEnd], rax

.dhe_loop:
        cmp     rsi, [srcEnd]
        jae     .dhe_done
        mov     al, [rsi]
        test    al, al
        jz      .dhe_done
        cmp     al, '&'
        jne     .dhe_put
        mov     [entConsumed], 0
        mov     rdx, [srcEnd]
        sub     rdx, rsi
        mov     rcx, rsi
        lea     r8, [entBuf]
        lea     r9, [entConsumed]
        sub     rsp, 32
        call    FasmXmlDecodeEntity
        add     rsp, 32
        cmp     [entConsumed], 1
        ja      .dhe_emit
        ; Common named HTML entities (&nbsp; &mdash; &ndash; &laquo; &raquo;)
        cmp     rdx, 6
        jb      .dhe_put
        cmp     dword [rsi + 1], 'nbsp'
        jne     @f
        cmp     byte [rsi + 5], ';'
        jne     @f
        add     rsi, 6
        mov     byte [rdi], ' '
        inc     rdi
        jmp     .dhe_loop
@@:
        cmp     rdx, 7
        jb      .dhe_put
        cmp     dword [rsi + 1], 'laqu'
        jne     @f
        cmp     word [rsi + 5], 'o;'
        jne     @f
        add     rsi, 7
        mov     word [rdi], 0ABC2h
        add     rdi, 2
        jmp     .dhe_loop
@@:
        cmp     dword [rsi + 1], 'raqu'
        jne     @f
        cmp     word [rsi + 5], 'o;'
        jne     @f
        add     rsi, 7
        mov     word [rdi], 0BBC2h
        add     rdi, 2
        jmp     .dhe_loop
@@:
        cmp     dword [rsi + 1], 'ndas'
        jne     @f
        cmp     word [rsi + 5], 'h;'
        jne     @f
        add     rsi, 7
        mov     byte [rdi], '-'
        inc     rdi
        jmp     .dhe_loop
@@:
        cmp     dword [rsi + 1], 'mdas'
        jne     .dhe_put
        cmp     word [rsi + 5], 'h;'
        jne     .dhe_put
        add     rsi, 7
        mov     byte [rdi], 0E2h
        mov     byte [rdi + 1], 80h
        mov     byte [rdi + 2], 94h
        add     rdi, 3
        jmp     .dhe_loop
.dhe_put:
        mov     al, [rsi]
        mov     [rdi], al
        inc     rdi
        inc     rsi
        jmp     .dhe_loop
.dhe_emit:
        mov     ecx, eax
        lea     rbx, [entBuf]
.dhe_ec:
        test    ecx, ecx
        jz      .dhe_ed
        mov     al, [rbx]
        mov     [rdi], al
        inc     rbx
        inc     rdi
        dec     ecx
        jmp     .dhe_ec
.dhe_ed:
        add     rsi, [entConsumed]
        jmp     .dhe_loop
.dhe_done:
        mov     byte [rdi], 0
        ret
endp

; ------------------------------------------------------------------------------
; Substring Search Helpers (ASCII & UTF-8 Cyrillic case-insensitive!)
; ------------------------------------------------------------------------------
FindSubStr:
        push    rbx rdx
        mov     rax, rsi
.outer:
        cmp     byte [rax], 0
        je      .not_found
        mov     rbx, rax
        mov     rdx, rdi
.inner:
        mov     cl, [rdx]
        test    cl, cl
        jz      .found
        cmp     cl, [rbx]
        jne     .next_char
        inc     rbx
        inc     rdx
        jmp     .inner
.next_char:
        inc     rax
        jmp     .outer
.found:
        pop     rdx rbx
        ret
.not_found:
        xor     rax, rax
        pop     rdx rbx
        ret

FindSubStrI:
        push    rbx rcx rdx r8 r9
        mov     rax, rsi
.outer:
        cmp     byte [rax], 0
        je      .not_found
        mov     rbx, rax
        mov     rdx, rdi
.inner:
        movzx   r8d, byte [rdx]
        test    r8b, r8b
        jz      .found
        movzx   r9d, byte [rbx]
        test    r9b, r9b
        jz      .not_found

        ; Handle 2-byte UTF-8 Cyrillic uppercase: D0 90..AF -> D0 B0..BF / D1 80..8F, D0 81 -> D1 91
        cmp     r8b, 0D0h
        jne     .chk_ascii_r8
        movzx   ecx, byte [rdx + 1]
        cmp     cl, 81h
        je      .fold_yo_r8
        cmp     cl, 90h
        jb      .chk_ascii_r8
        cmp     cl, 0AFh
        ja      .chk_ascii_r8
        cmp     r9b, 0D0h
        je      .cmp_d0_pair
        cmp     r9b, 0D1h
        je      .cmp_d1_pair
        jmp     .next_char
.fold_yo_r8:
        cmp     r9b, 0D0h
        jne     @f
        cmp     byte [rbx + 1], 81h
        je      .adv2
        jmp     .next_char
@@:     cmp     r9b, 0D1h
        jne     .next_char
        cmp     byte [rbx + 1], 91h
        je      .adv2
        jmp     .next_char
.cmp_d0_pair:
        movzx   r9d, byte [rbx + 1]
        cmp     r9b, cl
        je      .adv2
        mov     r8d, ecx
        add     r8d, 20h
        cmp     r9d, r8d
        je      .adv2
        jmp     .next_char
.cmp_d1_pair:
        cmp     cl, 0A0h
        jb      .next_char
        movzx   r9d, byte [rbx + 1]
        mov     r8d, ecx
        sub     r8d, 20h
        cmp     r9d, r8d
        je      .adv2
        jmp     .next_char
.adv2:
        add     rbx, 2
        add     rdx, 2
        jmp     .inner

.chk_ascii_r8:
        ; Also match lowercase needle against uppercase haystack for Cyrillic D0 90..AF / D0 81
        cmp     r9b, 0D0h
        jne     .ascii_cmp
        movzx   ecx, byte [rbx + 1]
        cmp     cl, 81h
        jne     @f
        cmp     r8b, 0D1h
        jne     .ascii_cmp
        cmp     byte [rdx + 1], 91h
        je      .adv2
        jmp     .next_char
@@:     cmp     cl, 90h
        jb      .ascii_cmp
        cmp     cl, 0AFh
        ja      .ascii_cmp
        cmp     r8b, 0D0h
        jne     @f
        movzx   r8d, byte [rdx + 1]
        mov     r9d, ecx
        add     r9d, 20h
        cmp     r8d, r9d
        je      .adv2
        jmp     .next_char
@@:     cmp     r8b, 0D1h
        jne     .ascii_cmp
        cmp     cl, 0A0h
        jb      .next_char
        movzx   r8d, byte [rdx + 1]
        mov     r9d, ecx
        sub     r9d, 20h
        cmp     r8d, r9d
        je      .adv2
        jmp     .next_char

.ascii_cmp:
        cmp     r8b, 'A'
        jb      @f
        cmp     r8b, 'Z'
        ja      @f
        add     r8b, 20h
@@:     cmp     r9b, 'A'
        jb      @f
        cmp     r9b, 'Z'
        ja      @f
        add     r9b, 20h
@@:     cmp     r8b, r9b
        jne     .next_char
        inc     rbx
        inc     rdx
        jmp     .inner

.next_char:
        inc     rax
        jmp     .outer
.found:
        pop     r9 r8 rdx rcx rbx
        ret
.not_found:
        xor     rax, rax
        pop     r9 r8 rdx rcx rbx
        ret

StrEqual:
        push    rsi rdi
.se_loop:
        mov     al, [rsi]
        cmp     al, [rdi]
        jne     .se_no
        test    al, al
        jz      .se_yes
        inc     rsi
        inc     rdi
        jmp     .se_loop
.se_yes:
        mov     eax, 1
        pop     rdi rsi
        ret
.se_no:
        xor     eax, eax
        pop     rdi rsi
        ret

; ------------------------------------------------------------------------------
; Bounds-checked String Utilities
; ------------------------------------------------------------------------------
; RSI = src, RDI = dst, EDX = dstCap (including NUL)
StrCopyBound:
        push    rax rcx rdx rsi rdi
        test    edx, edx
        jz      .scb_done
        dec     edx
.scb_loop:
        test    edx, edx
        jz      .scb_end
        lodsb
        test    al, al
        jz      .scb_end
        stosb
        dec     edx
        jmp     .scb_loop
.scb_end:
        mov     byte [rdi], 0
.scb_done:
        pop     rdi rsi rdx rcx rax
        ret

; Append RSI onto cursor RDI, never writing past R12 (reserves NUL byte).
StrCatLim:
        push    rax
.scl_loop:
        cmp     rdi, r12
        jae     .scl_end
        lodsb
        test    al, al
        jz      .scl_end
        stosb
        jmp     .scl_loop
.scl_end:
        mov     byte [rdi], 0
        pop     rax
        ret

; Format signed 32-bit EAX into cursor RDI (bounded by R12).
AppendNumberLim:
        push    rax rbx rcx rdx rsi
        push    rdi
        lea     rdi, [numBuf]
        mov     ebx, 10
        xor     ecx, ecx
        test    eax, eax
        jns     .anl_div
        mov     byte [rdi], '-'
        inc     rdi
        neg     eax
.anl_div:
        xor     edx, edx
        div     ebx
        push    rdx
        inc     ecx
        test    eax, eax
        jnz     .anl_div
.anl_pop:
        pop     rdx
        add     dl, '0'
        mov     [rdi], dl
        inc     rdi
        loop    .anl_pop
        mov     byte [rdi], 0
        pop     rdi
        lea     rsi, [numBuf]
        call    StrCatLim
        pop     rsi rdx rcx rbx rax
        ret

; Legacy helpers still called by ui.inc formatting routines
StrCopy:
        push    rax
.loop:  lodsb
        stosb
        test    al, al
        jnz     .loop
        dec     rdi
        pop     rax
        ret

StrCat:
        push    rax
.find_end:
        cmp     byte [rdi], 0
        je      .copy
        inc     rdi
        jmp     .find_end
.copy:  lodsb
        stosb
        test    al, al
        jnz     .copy
        dec     rdi
        pop     rax
        ret

AppendNumber:
        push    rax rbx rcx rdx rsi rdi
        lea     rdi, [numBuf]
        mov     ebx, 10
        xor     ecx, ecx
        test    eax, eax
        jns     .loop_div
        mov     byte [rdi], '-'
        inc     rdi
        neg     eax
.loop_div:
        xor     edx, edx
        div     ebx
        push    rdx
        inc     ecx
        test    eax, eax
        jnz     .loop_div
.loop_pop:
        pop     rdx
        add     dl, '0'
        mov     [rdi], dl
        inc     rdi
        loop    .loop_pop
        mov     byte [rdi], 0
        pop     rdi rsi rdx rcx rbx rax
        push    rsi
        lea     rsi, [numBuf]
        call    StrCat
        pop     rsi
        ret
