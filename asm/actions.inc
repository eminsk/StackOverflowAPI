; ==============================================================================
; Stack Overflow Search Pro (FASM x64) - Actions, Clipboard & Bookmarks
; Modular component: actions.inc
; Full UTF-8 -> UTF-16 (CF_UNICODETEXT) clipboard and structured bookmarks.txt
; ==============================================================================

; ------------------------------------------------------------------------------
; Clipboard Helper: Copy Question Details to Windows Clipboard (UTF-16)
; ------------------------------------------------------------------------------
proc CopyQuestionToClipboard
        mov     rax, [selectedQIndex]
        cmp     rax, -1
        je      .done

        cmp     [isLiveMode], 1
        je      .live_copy
        cmp     [isLiveMode], 2
        je      .bm_copy

        cmp     rax, TOTAL_QUESTIONS
        jge     .done
        imul    rax, sizeof.QUESTION_ITEM
        lea     rsi, [qDatabase + rax]
        mov     rcx, [rsi + QUESTION_ITEM.pszDetails]
        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCopiedQ
        ret

.live_copy:
        cmp     rax, MAX_LIVE_ITEMS
        jge     .done
        imul    rax, sizeof.LIVE_QUESTION
        lea     rsi, [liveDb + rax]
        lea     rcx, [rsi + LIVE_QUESTION.szDetails]
        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCopiedQ
        ret

.bm_copy:
        cmp     eax, [bmCount]
        jge     .done
        imul    rax, sizeof.BM_ITEM
        lea     rsi, [bmDb + rax]
        lea     rcx, [rsi + BM_ITEM.szDetails]
        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCopiedQ
.done:
        ret
endp

; ------------------------------------------------------------------------------
; Clipboard Helper: Copy Solution Code / Full Details (UTF-16)
; ------------------------------------------------------------------------------
proc CopyAnswerToClipboard
        cmp     [hasCodeSnippet], 1
        jne     .fallback_full_solution

        lea     rcx, [codeSnippetBuf]
        cmp     byte [rcx], 0
        je      .fallback_full_solution

        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCodeCopied
        ret

.fallback_full_solution:
        mov     rax, [selectedQIndex]
        cmp     rax, -1
        je      .done

        cmp     [isLiveMode], 1
        je      .live_copy
        cmp     [isLiveMode], 2
        je      .bm_copy

        cmp     rax, TOTAL_QUESTIONS
        jge     .done
        imul    rax, sizeof.QUESTION_ITEM
        lea     rsi, [qDatabase + rax]
        mov     rcx, [rsi + QUESTION_ITEM.pszDetails]
        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCopiedA
        ret

.live_copy:
        cmp     rax, MAX_LIVE_ITEMS
        jge     .done
        imul    rax, sizeof.LIVE_QUESTION
        lea     rsi, [liveDb + rax]
        lea     rcx, [rsi + LIVE_QUESTION.szDetails]
        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCopiedA
        ret

.bm_copy:
        cmp     eax, [bmCount]
        jge     .done
        imul    rax, sizeof.BM_ITEM
        lea     rsi, [bmDb + rax]
        lea     rcx, [rsi + BM_ITEM.szDetails]
        call    CopyToClipboardText
        invoke  SetWindowText, [hStatusBar], szStatusCopiedA
.done:
        ret
endp

; ------------------------------------------------------------------------------
; Universal UTF-8 -> UTF-16 Clipboard Copy Function (rcx = UTF-8 C string)
; ------------------------------------------------------------------------------
proc CopyToClipboardText uses rbx rsi rdi
        local   pSrc:QWORD
        local   nWChars:DWORD
        mov     [pSrc], rcx
        test    rcx, rcx
        jz      .exit_clip

        ; Query required UTF-16 char count (including NUL terminator)
        invoke  MultiByteToWideChar, 65001, 0, [pSrc], -1, NULL, 0
        test    eax, eax
        jle     .exit_clip
        mov     [nWChars], eax
        mov     ebx, eax
        shl     rbx, 1                  ; bytes = wchars * 2

        invoke  GlobalAlloc, GMEM_MOVEABLE, rbx
        test    rax, rax
        jz      .exit_clip
        mov     [hClipboardMem], rax

        invoke  GlobalLock, [hClipboardMem]
        test    rax, rax
        jz      .exit_clip
        mov     rdi, rax

        invoke  MultiByteToWideChar, 65001, 0, [pSrc], -1, rdi, [nWChars]

        invoke  GlobalUnlock, [hClipboardMem]

        invoke  OpenClipboard, [hMainWnd]
        test    eax, eax
        jz      .exit_clip

        invoke  EmptyClipboard
        invoke  SetClipboardData, CF_UNICODETEXT, [hClipboardMem]
        invoke  CloseClipboard

.exit_clip:
        ret
endp

; ------------------------------------------------------------------------------
; Action: Open in Web Browser
; ------------------------------------------------------------------------------
proc OpenInBrowser
        mov     rax, [currentLinkPtr]
        test    rax, rax
        jz      .done
        cmp     byte [rax], 0
        je      .done
        invoke  ShellExecute, [hMainWnd], NULL, rax, NULL, NULL, 1
        invoke  SetWindowText, [hStatusBar], szStatusBrowserOpened
.done:
        ret
endp

; ------------------------------------------------------------------------------
; Action: Save Selected Question to structured UTF-8 bookmarks.txt
; Skips duplicates by checking existing URL in bookmarks.txt.
; ------------------------------------------------------------------------------
proc SaveBookmark uses rbx rsi rdi r12 r13 r14
        mov     rax, [selectedQIndex]
        cmp     rax, -1
        je      .done

        ; Resolve title (r12), link (r13), details (r14)
        cmp     [isLiveMode], 1
        je      .src_live
        cmp     [isLiveMode], 2
        je      .done                   ; already a bookmark

        cmp     rax, TOTAL_QUESTIONS
        jge     .done
        imul    rax, sizeof.QUESTION_ITEM
        lea     rsi, [qDatabase + rax]
        mov     r12, [rsi + QUESTION_ITEM.pszTitle]
        mov     r13, [rsi + QUESTION_ITEM.pszLink]
        mov     r14, [rsi + QUESTION_ITEM.pszDetails]
        jmp     .check_dup

.src_live:
        cmp     rax, MAX_LIVE_ITEMS
        jge     .done
        imul    rax, sizeof.LIVE_QUESTION
        lea     rsi, [liveDb + rax]
        lea     r12, [rsi + LIVE_QUESTION.szTitle]
        lea     r13, [rsi + LIVE_QUESTION.szLink]
        lea     r14, [rsi + LIVE_QUESTION.szDetails]

.check_dup:
        ; Check if URL already exists in bookmarks.txt
        invoke  CreateFile, szBookmarkFile, 80000000h, 1, NULL, 3, 80h, NULL
        cmp     rax, -1
        je      .append_bm
        mov     [hBmFile], rax
        invoke  ReadFile, [hBmFile], bmFileBuf, 524280, bytesRead, NULL
        invoke  CloseHandle, [hBmFile]
        mov     eax, [bytesRead]
        mov     byte [bmFileBuf + rax], 0
        test    eax, eax
        jz      .append_bm
        cmp     byte [r13], 0
        je      .append_bm
        lea     rsi, [bmFileBuf]
        mov     rdi, r13
        call    FindSubStr
        test    rax, rax
        jz      .append_bm
        invoke  SetWindowText, [hStatusBar], szBmDup
        ret

.append_bm:
        invoke  CreateFile, szBookmarkFile, 40000000h, 0, NULL, 4, 80h, NULL
        cmp     rax, -1
        je      .error
        mov     [hBmFile], rax

        invoke  SetFilePointer, [hBmFile], 0, NULL, 2 ; FILE_END

        ; Write delimiter
        lea     rsi, [szBmDelim]
        call    .write_cstr

        ; Write "TITLE: <title>\r\n"
        lea     rsi, [szBmTitleTag]
        call    .write_cstr
        mov     rsi, r12
        call    .write_cstr
        lea     rsi, [szCRLF]
        call    .write_cstr

        ; Write "URL: <link>\r\n"
        lea     rsi, [szBmUrlTag]
        call    .write_cstr
        mov     rsi, r13
        call    .write_cstr
        lea     rsi, [szCRLF]
        call    .write_cstr

        ; Write "BODY:\r\n<details>\r\n"
        lea     rsi, [szBmBodyTag]
        call    .write_cstr
        mov     rsi, r14
        call    .write_cstr
        lea     rsi, [szCRLF]
        call    .write_cstr

        invoke  CloseHandle, [hBmFile]
        invoke  SetWindowText, [hStatusBar], szStatusSavedBm
        ret

.write_cstr:
        test    rsi, rsi
        jz      .wcs_done
        xor     edx, edx
.wcs_len:
        cmp     byte [rsi + rdx], 0
        je      .wcs_go
        inc     edx
        jmp     .wcs_len
.wcs_go:
        test    edx, edx
        jz      .wcs_done
        mov     [dwLength], edx
        invoke  WriteFile, [hBmFile], rsi, [dwLength], bytesWritten, NULL
.wcs_done:
        retn

.error:
        invoke  SetWindowText, [hStatusBar], szStatusBmErr
.done:
        ret
endp
