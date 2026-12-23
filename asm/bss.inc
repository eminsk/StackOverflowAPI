; ==============================================================================
; Stack Overflow Search Pro (FASM x64) - Uninitialized Variables & Buffers
; Modular component: bss.inc
; ==============================================================================

  align 16
  hInstance       dq ?
  hMainWnd        dq ?

  hBrushWin       dq ?
  hBrushPanel     dq ?
  hBrushCard      dq ?
  hBrushInput     dq ?

  hFontUI         dq ?
  hFontBold       dq ?
  hFontBadge      dq ?
  hFontTitle      dq ?
  hFontMono       dq ?

  hLogoBadge      dq ?
  hLblLogo        dq ?
  hEditSearch     dq ?
  hBtnSearch      dq ?
  hBtnClear       dq ?
  hBtnLiveApi     dq ?
  hListQuestions  dq ?
  hEditDetails    dq ?
  hMsfteditDll    dq ?

  align 16
  cf              CHARFORMAT2W
  cr              CHARRANGE
  wstrBuf         rw 32768
  wWordBuf        rw 512

  ; Chips Handles
  hChipPy         dq ?
  hChipJs         dq ?
  hChipAsync      dq ?
  hChipFast       dq ?
  hChipRs         dq ?
  hChipCpp        dq ?
  hChipDock       dq ?
  hChipReact      dq ?
  hChipPandas     dq ?

  dwDarkVal       dd 1

  ; Modern Tab Button Handles
  hTabEN          dq ?
  hTabRU          dq ?
  hTabBM          dq ?
  hTabInfo        dq ?

  ; Action Buttons
  hBtnCopyQ       dq ?
  hBtnCopyA       dq ?
  hBtnBookmark    dq ?
  hBtnBrowser     dq ?
  hStatusBar      dq ?

  hClipboardMem   dq ?
  hBmFile         dq ?
  bytesWritten    dd ?
  dwLength        dd ?

  currentTab      dd 1          ; Start on Russian tab (matches user screenshot)
  targetLang      dd 1
  matchCount      dd 0
  isLiveMode      dd 1
  quotaRemaining  dd 300
  quotaMax        dd 300
  backoffSecs     dd 0
  backoffUntil    dq 0
  httpStatus      dd 0
  lastTab         dd -1
  selectedQIndex  dq -1
  currentLinkPtr  dq 0
  bmCount         dd 0
  rawRespLen      dq 0
  decompRespLen   dq 0

  winW            dd ?
  winH            dd ?
  listW           dd ?
  detailsW        dd ?
  detailsX        dd ?
  panelH          dd ?

  msg             MSG
  wc              WNDCLASSEX sizeof.WNDCLASSEX, 0, WindowProc, 0, 0, NULL, NULL, NULL, COLOR_BTNFACE + 1, NULL, szClassName, NULL
  icc             INITCOMMONCONTROLSEX
  rcClient        RECT
  psPaint         rb 72

  ; Network buffers (0 bytes on disk in PE .bss)
  align 16
  hInternet       dq ?
  hUrl            dq ?
  bytesRead       dd ?
  itemIdx         dd ?
  pItem           dq ?
  pTitleKey       dq ?
  pItemStart      dq ?
  pItemEnd        dq ?
  pAfterTitle     dq ?
  savedChar       db ?

  apiBaseBuf      rb 256
  lastQueryBuf    rb 256
  dumpPathBuf     rb 512
  testSiteBuf     rb 32
  errMsgBuf       rb 512
  szSearchBuf     rb 256
  apiUrlBuf       rb 2048
  statusBuf       rb 1024
  numBuf          rb 32
  ansAuthorBuf    rb 128
  itemDisplayBuf  rb 512
  utf8Tmp         rb 65536
  wideTmp         rw 32768
  wideSearchBuf   rw 256

  ; 512 KB raw + 1 MB decompressed JSON response buffers
  align 16
  netRawBuf       rb 524288
  netBuffer       rb 1048576
  ansRawBuf       rb 262144
  ansNetBuf       rb 524288
  bodyTmp         rb 65536
  ansTmp          rb 65536
  bmFileBuf       rb 524288
  dumpBuf         rb 65536

  pBodyKey        dq ?
  pQIdKey         dq ?
  currQId         dd ?
  currAnsCount    dd ?
  currScore       dd ?
  inCodeBlock     dd ?

  ; Array of 30 LIVE_QUESTION structures
  align 16
  liveDb          rb sizeof.LIVE_QUESTION * MAX_LIVE_ITEMS

  ; Array of 32 BM_ITEM structures (parsed bookmarks.txt)
  align 16
  bmDb            rb sizeof.BM_ITEM * MAX_BM_ITEMS

  ; Code Snippet extraction buffers for 1-click clipboard copy
  align 16
  codeSnippetBuf  rb 65536
  hasCodeSnippet  dd ?
  pCodeSnippetCur dq ?
  padBuf          rb 128
