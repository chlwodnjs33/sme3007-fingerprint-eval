// FpEval 최종 발표 자료 생성 (pptxgenjs). 실행: node build.js  →  C:/Project/docs/presentation/객체지향프로그래밍응용_1팀_최종프로젝트.pptx
// 모든 수치는 저장소 출력에서 가져왔고 출처는 각 슬라이드 노트에 적는다.
const pptxgen = require("pptxgenjs");
const { applyTheme } = require("C:/Users/dydwn/.claude/plugins/cache/anthropic-agent-skills/document-skills/6e83444fface/skills/pptx/scripts/apply_theme.js");

const OUT = "C:/Project/docs/presentation/객체지향프로그래밍응용_1팀_최종프로젝트.pptx";
const A = "C:/Project/docs/presentation/assets/";
const MEDIA = "C:/Project/docs/presentation/media/";
const SHOT = "C:/Project/docs/design/after/";

// ---- 디자인 토큰: 프로그램 화면과 같은 "시험 성적서" 방향
const INK = "1B1F24", MUTED = "5D6673", RULE = "D5DAE1", HAIR = "E6E9EE", PANEL = "F3F4F6";
const NAVY = "1E3A8A";      // 주 색상: 구조, 남색 화면
const ACCENT = "B45309";    // 강조 색상: 핵심 수치에만
const OK = "1D7A3A", BAD = "B42318", WHITE = "FFFFFF";
const FONT = "Pretendard";

const THEME = {
  name: "FpEval Test Report",
  headFontFace: FONT,
  bodyFontFace: FONT,
  colors: { dk1: INK, lt1: WHITE, dk2: NAVY, lt2: PANEL, accent1: NAVY, accent2: ACCENT, accent3: MUTED, accent4: OK, accent5: BAD,
            accent6: "2A7FC1", hlink: NAVY, folHlink: MUTED },
};

const pres = new pptxgen();
pres.layout = "LAYOUT_WIDE";  // 13.333 × 7.5 in
pres.theme = { headFontFace: FONT, bodyFontFace: FONT };
pres.title = "FpEval 최종 발표 — 팀1";
pres.author = "SME3007 팀1";

const W = 13.333, M = 0.6;  // 가로, 바깥 여백
const CW = W - 2 * M;       // 내용 폭

// ---- 레이아웃 (슬라이드 틀)
pres.defineSlideMaster({
  title: "COVER",
  background: { color: NAVY },
  objects: [],
});
for (const [name, titleW] of [["CONTENT", 9.4]]) {  // 우상단 3 in에는 장 이름
  pres.defineSlideMaster({
    title: name,
    background: { color: WHITE },
    margin: [0.4, M, 0.6, M],
    objects: [
      { placeholder: { options: { name: "title", type: "title", x: M, y: 0.32, w: titleW, h: 1.2, fontFace: FONT, fontSize: 32, bold: true,
                                  color: INK, align: "left", valign: "middle", margin: 0 }, text: "" } },
    ],
  });
}
let slideNo = 0;  // 쪽 번호 (표지 포함)

// ---- 발표 대본 → 발표자 노트. docs/presentation/발표_대본.md의 "## 슬라이드 N." 절을 그 슬라이드 노트 맨 앞에,
//      "## 질문이 나오면"의 질문 · 답은 질문 제목에 적힌 슬라이드(백업 B1–B6 등) 노트에 붙인다. 기존 노트(근거 · 메모)는 그 뒤에.
const SCRIPT_MD = "C:/Project/docs/presentation/발표_대본.md";
function cleanScript(t) {
  return t.split(/\r?\n/)
    .filter(l => l.trim() !== "(다음 슬라이드)")
    .map(l => l.replace(/^#{3,}\s*(.*)$/, "▶ $1").replace(/\*\*/g, "").replace(/`/g, ""))
    .join("\n").replace(/\n{3,}/g, "\n\n").trim();
}
function loadScript() {
  const md = require("fs").readFileSync(SCRIPT_MD, "utf8");
  const main = {}, qa = {};
  for (const part of md.split(/^## /m)) {
    const m = part.match(/^슬라이드 (\d+)\.[^\n]*?\[([^\]\n]+)\][^\n]*\n([\s\S]*)$/);
    if (m) main[+m[1]] = "[대본 " + m[2] + "]\n" + cleanScript(m[3].split(/^---\s*$/m)[0]);
    if (part.startsWith("질문이 나오면")) {
      const body = part.split(/^---\s*$/m)[0];
      for (const q of body.matchAll(/^\*\*(.+?)\*\*\s*\n([^\n]+)/gm)) {
        const [head, ans] = [q[1], q[2]];
        const nums = [...head.matchAll(/슬라이드 (\d+)/g)].map(x => +x[1]);
        const question = head.replace(/\s*→.*$/, "");
        for (const n of nums) (qa[n] = qa[n] || []).push("[예상 질문] " + question + "\n" + cleanScript(ans));
      }
    }
  }
  return { main, qa };
}
const SCRIPT = loadScript();
// 슬라이드를 만들 때 addNotes를 감싸서 대본 → 예상 질문 → 근거 · 메모 순서로 노트를 채운다
function withScript(s, n) {
  const orig = s.addNotes.bind(s);
  s.addNotes = (memo) => {
    const parts = [];
    if (SCRIPT.main[n]) parts.push(SCRIPT.main[n]);
    if (SCRIPT.qa[n]) parts.push(SCRIPT.qa[n].join("\n\n"));
    parts.push((parts.length ? "──────── 근거 · 메모 ────────\n" : "") + memo);
    return orig(parts.join("\n\n"));
  };
  return s;
}

// ---- 도우미
// 장 이름 (우상단, 목차 번호와 같다)
const CHAPTER = { "알고리즘": "2  지문인식 알고리즘", "평가 프로그램": "3  평가 프로그램 구현", "객체지향 설계": "4  객체지향 설계",
                  "시연": "5  시연", "요구사항과 검증": "6  요구사항과 검증", "개발 과정": "7  개발 과정", "백업": "백업" };
function content(title, section, chapter = CHAPTER[section]) {
  const s = pres.addSlide({ masterName: "CONTENT", sectionTitle: section });
  slideNo++;
  withScript(s, slideNo);
  s.addText(title, { placeholder: "title" });
  if (chapter) s.addText(chapter, { x: W - M - 3.0, y: 0.74, w: 3.0, h: 0.4, fontFace: FONT, fontSize: 14, bold: true, color: NAVY, align: "right", margin: 0, isTextBox: true });
  s.addText("FpEval · 팀1 최종 발표", { x: M, y: 7.02, w: 6, h: 0.3, fontFace: FONT, fontSize: 12, color: MUTED, margin: 0, isTextBox: true });
  s.addText(String(slideNo), { x: W - M - 1, y: 7.02, w: 1, h: 0.3, fontFace: FONT, fontSize: 12, color: MUTED, margin: 0, align: "right", isTextBox: true });
  return s;
}
function cover(section) { slideNo++; return withScript(pres.addSlide({ masterName: "COVER", sectionTitle: section }), slideNo); }
function text(s, t, o) {
  s.addText(t, Object.assign({ fontFace: FONT, fontSize: 18, color: INK, isTextBox: true, margin: 0, valign: "top" }, o));
}
function bullets(s, items, o) {
  const runs = items.map((it, i) => {
    const t = typeof it === "string" ? { text: it } : it;
    return { text: t.text, options: Object.assign({ bullet: { indent: 18 }, breakLine: i < items.length - 1, paraSpaceAfter: 10 }, t.options || {}) };
  });
  s.addText(runs, Object.assign({ fontFace: FONT, fontSize: 18, color: INK, isTextBox: true, margin: 0, valign: "top" }, o));
}
function caption(s, t, o) { text(s, t, Object.assign({ fontSize: 12, color: MUTED }, o)); }
function image(s, path, x, y, w, h, frame = true) {
  s.addImage({ path, x, y, w, h, sizing: { type: "contain", w, h } });
  if (frame) s.addShape(pres.shapes.RECTANGLE, { x, y, w, h, fill: { type: "none" }, line: { color: RULE, width: 0.75 } });
}
// "요구사항" 띠: 기능 슬라이드마다 같은 자리
function spec(s, t) {
  s.addShape(pres.shapes.RECTANGLE, { x: M, y: 1.65, w: CW, h: 0.62, fill: { color: PANEL }, line: { color: PANEL } });
  s.addText([
    { text: "요구사항  ", options: { bold: true, color: NAVY } },
    { text: t, options: { color: INK } },
  ], { x: M + 0.2, y: 1.65, w: CW - 0.4, h: 0.62, fontFace: FONT, fontSize: 16, valign: "middle", margin: 0, isTextBox: true });
}
function label(s, t, x, y, w) { text(s, t, { x, y, w, h: 0.36, fontSize: 14, bold: true, color: NAVY }); }
function stat(s, value, unit, desc, x, y, w, color = ACCENT) {
  s.addText([
    { text: value, options: { fontSize: 54, bold: true, color } },
    { text: unit ? " " + unit : "", options: { fontSize: 24, bold: true, color } },
  ], { x, y, w, h: 1.0, fontFace: FONT, margin: 0, valign: "bottom", isTextBox: true });
  text(s, desc, { x, y: y + 1.08, w, h: 0.9, fontSize: 16, color: MUTED });
}
function box(s, x, y, w, h, title, body, opt = {}) {
  s.addShape(pres.shapes.RECTANGLE, { x, y, w, h, fill: { color: opt.fill || WHITE }, line: { color: opt.line || RULE, width: 1 } });
  s.addText([
    { text: title, options: { bold: true, fontSize: opt.titleSize || 18, color: opt.titleColor || INK, breakLine: !!body } },
    ...(body ? [{ text: body, options: { fontSize: opt.bodySize || 14, color: opt.bodyColor || MUTED } }] : []),
  ], { x: x + 0.12, y, w: w - 0.24, h, fontFace: FONT, align: opt.align || "center", valign: "middle", margin: 0, isTextBox: true });
}
function arrow(s, x1, y1, x2, y2) {
  s.addShape(pres.shapes.LINE, { x: Math.min(x1, x2), y: Math.min(y1, y2), w: Math.abs(x2 - x1) || 0.001, h: Math.abs(y2 - y1) || 0.001,
                                 flipV: y2 < y1, line: { color: MUTED, width: 1.5, endArrowType: "triangle" } });
}
function table(s, rows, o) {
  s.addTable(rows, Object.assign({ fontFace: FONT, fontSize: 16, color: INK, border: { type: "solid", pt: 0.75, color: HAIR }, margin: [3, 6, 3, 6],
                                   valign: "middle" }, o));
}
const H = (t, o = {}) => ({ text: t, options: Object.assign({ bold: true, color: MUTED, fontSize: 14, fill: { color: PANEL } }, o) });
const C = (t, o = {}) => ({ text: t, options: o });
// =====================================================================================================
pres.addSection({ title: "시작" });
// 1. 표지
{
  const s = cover("시작");
  text(s, "SME3007 고급객체지향프로그래밍 · 최종 발표 · 팀1", { x: M, y: 0.8, w: 8, h: 0.4, fontSize: 18, color: "C7D2FE" });
  text(s, "FpEval", { x: M, y: 1.7, w: 8, h: 1.3, fontSize: 72, bold: true, color: WHITE });
  text(s, "지문인식 알고리즘 DLL 개발과\n성능 평가 프로그램 구현", { x: M, y: 3.1, w: 7.2, h: 1.4, fontSize: 30, color: WHITE });
  text(s, "최재원 · 양서준 · 김대현", { x: M, y: 5.5, w: 7, h: 0.45, fontSize: 20, bold: true, color: WHITE });
  text(s, "2026년 12월", { x: M, y: 6.0, w: 9, h: 0.4, fontSize: 16, color: "C7D2FE" });
  s.addImage({ path: A + "pipeline_skeleton.png", x: 8.55, y: 1.7, w: 4.2, h: 4.2 });
  s.addNotes("[0:20] 팀1 최종 발표. 지문인식 DLL과 성능 평가 프로그램 FpEval을 만들었다.\n" +
    "오른쪽 그림: 우리 DLL이 FVC2002 101_1 영상을 세선화하고 특징점을 찾은 결과 (bench/fpviz 출력, docs/presentation/assets/pipeline_skeleton.png).");
}
// 2. 목차
{
  const s = content("목차", "시작");
  const parts = [
    ["1", "프로젝트 개요", "과제 목표와 결과 요약"],
    ["2", "지문인식 알고리즘", "특징 추출 · 매칭 점수 · 성능 시험 · 개선 과정"],
    ["3", "평가 프로그램 구현", "구조 · 화면 · 규칙 · 공정성 · 오류 감지 · 병렬 평가 · 지표 · 리포트 · 설치"],
    ["4", "객체지향 설계", "클래스 설계, 수업 내용의 적용"],
    ["5", "시연", "시험 설정부터 리포트, 오류 감지까지"],
    ["6", "요구사항과 검증", "명세 요구사항 대응, 테스트와 검증"],
    ["7", "개발 과정", "개발 환경 · AI 활용 · 역할 분담 · 참조 문헌 및 코드"],
  ];
  parts.forEach((p, i) => {
    const y = 1.75 + i * 0.72;
    text(s, p[0], { x: M, y, w: 0.6, h: 0.6, fontSize: 28, bold: true, color: NAVY, valign: "middle" });
    text(s, p[1], { x: M + 0.75, y, w: 3.6, h: 0.6, fontSize: 22, bold: true, valign: "middle" });
    text(s, p[2], { x: M + 4.5, y, w: CW - 4.5, h: 0.6, fontSize: 18, color: MUTED, valign: "middle" });
    if (i < parts.length - 1) s.addShape(pres.shapes.LINE, { x: M, y: y + 0.66, w: CW, h: 0, line: { color: HAIR, width: 0.75 } });
  });
  s.addNotes("[0:20] 목차. 알고리즘을 먼저 설명하고, 평가 프로그램을 어떻게 구현했는지, 수업에서 배운 객체지향 개념을 어디에 썼는지 보여 드린 뒤 시연한다.\n" +
    "마지막에 명세 요구사항을 어떻게 지켰는지 표로 정리하고 개발 과정을 소개한다.");
}

// 3. 프로젝트 개요
{
  const s = content("프로젝트 개요", "시작", "1  프로젝트 개요");
  const cols = [
    ["과제 1  지문인식 알고리즘 DLL", "FpAlgo.dll",
     ["KISA 규격 함수 3개 (Enroll · Attempt · Compare)", "고전 영상처리로 특징점 추출, 점수 4개 결합", "32 · 64비트 빌드"],
     "4.24", "%", "평균 EER (FVC DB 3개)"],
    ["과제 2  성능 평가 프로그램", "FpEval",
     ["어느 팀의 DLL이든 불러와 같은 조건으로 평가", "명세의 시험 규칙 · 지표 · 리포트 형식을 그대로 구현", "Qt GUI, 명령줄 버전, 설치 파일"],
     "9 / 9", "", "명세 평가 항목 모두 구현"],
  ];
  cols.forEach((c, i) => {
    const x = M + i * 6.13, w = 6.0;
    s.addShape(pres.shapes.RECTANGLE, { x, y: 1.75, w, h: 4.45, fill: { color: WHITE }, line: { color: RULE, width: 1 } });
    text(s, c[0], { x: x + 0.3, y: 1.95, w: w - 0.6, h: 0.45, fontSize: 20, bold: true, color: NAVY });
    text(s, c[1], { x: x + 0.3, y: 2.42, w: w - 0.6, h: 0.4, fontSize: 16, color: MUTED });
    bullets(s, c[2], { x: x + 0.3, y: 3.0, w: w - 0.6, h: 1.7, fontSize: 18 });
    s.addText([
      { text: c[3], options: { fontSize: 44, bold: true, color: ACCENT } },
      { text: c[4] ? " " + c[4] : "", options: { fontSize: 20, bold: true, color: ACCENT } },
    ], { x: x + 0.3, y: 4.55, w: w - 0.6, h: 0.85, fontFace: FONT, margin: 0, valign: "bottom", isTextBox: true });
    text(s, c[5], { x: x + 0.3, y: 5.5, w: w - 0.6, h: 0.4, fontSize: 16, color: MUTED });
  });
  text(s, "개발: C++20 · Visual Studio 2022 · Qt 6     검증: 단위 테스트 검사 1,333건 통과, 교수님 호환성 검사기 RESULT PASS",
       { x: M, y: 6.4, w: CW, h: 0.4, fontSize: 16, color: MUTED });
  s.addNotes("[0:40] 과제는 두 가지. 지문인식 DLL(FpAlgo.dll)과, 다른 팀 DLL까지 같은 조건으로 재는 성능 평가 프로그램(FpEval).\n" +
    "- 평균 EER 4.24 % = (4.717 + 1.582 + 6.426) / 3. 명세 12쪽 'DB 3개의 EER의 평균', 8쪽 EER(EER* 아님).\n" +
    "  출처: FpEvalCli --preset all --workers 16, 64비트 build-x64/Release/FpAlgo.dll (docs/presentation/evidence/measure.log, assets/metrics_*.csv).\n" +
    "- 평가 항목 9개: 명세 13쪽. 어디서 보여 주는지는 슬라이드 20 표.\n" +
    "- 단위 테스트 검사 1,333건 (테스트 함수 27개): build-x64·build-win32 evaltests.exe 모두 '1333 passed, 0 failed'.\n" +
    "- 교수님 검사기: TestDLL.zip의 test_fingerDLL_x64.exe FpAlgo.dll 104_1.tif 104_4.tif 1 → Score 0.671, RESULT PASS (evidence/professor_testdll_log.txt).");
}
// =====================================================================================================
pres.addSection({ title: "알고리즘" });
// 5. 추출
{
  const s = content("특징 추출 과정", "알고리즘");
  image(s, A + "pipeline_2002_101_1.png", M, 1.75, 8.1, 2.7);
  const cap = ["① 지문 영역 분리 + 찾은 특징점", "② 방향에 맞춘 Gabor 강화 (2회)", "③ 이진화 · 세선화 + 특징점"];
  cap.forEach((c, i) => caption(s, c, { x: M + i * 2.7, y: 4.52, w: 2.7, h: 0.3, align: "center", fontSize: 14 }));
  label(s, "추출 8단계 (KISA_Enroll · KISA_Attempt)", 9.0, 1.75, 3.8);
  bullets(s, ["지문 영역 분리", "밝기 · 대비 정규화", "블록 방향장", "Gabor 강화 2회", "이진화 · 세선화", "특징점 (Crossing Number)",
              "거짓 특징점 제거 (최대 120개)", "템플릿 저장"].map(t => ({ text: t, options: { paraSpaceAfter: 4 } })),
          { x: 9.0, y: 2.2, w: 3.75, h: 2.85, fontSize: 17 });
  s.addShape(pres.shapes.RECTANGLE, { x: M, y: 5.2, w: CW, h: 1.5, fill: { color: PANEL }, line: { color: PANEL } });
  text(s, [
    { text: "템플릿 = 특징점 + 블록 방향장 + 절반 크기 융선 영상", options: { bold: true, breakLine: true } },
    { text: "특징점이 3개 미만이면 지문이 아닌 영상으로 보고 등록 실패(FTE)로 돌려준다. 딥러닝 없이 고전 영상처리만 사용", options: { fontSize: 16, color: MUTED } },
  ], { x: M + 0.3, y: 5.3, w: CW - 0.6, h: 1.3, fontSize: 18, valign: "middle" });
  s.addNotes("[1:00] 등록·인식 템플릿 만들기. 그림은 실제 DLL 처리 결과 (bench/fpviz로 FVC2002 101_1 → assets/pipeline_2002_101_1.png).\n" +
    "8단계: algo/DESIGN.md 1장, PROJECT.md 2.2절. 평균 템플릿 크기 약 24 KB (FVC2002, metrics: enroll_template_avg_bytes 23,985 B).\n" +
    "최소 특징점 3개 미만 → ExtractError → KISA 등록 실패. FVC 영상은 최소 11개라 FTE 0 % 유지.");
}
// 6. 비교
{
  const s = content("매칭 점수 계산", "알고리즘");
  const parts = [["MCC 국소 유사도", 0.5, NAVY], ["전역 짝짓기", 0.2, "3B5BAE"], ["방향장 유사도", 0.15, "6B84C4"], ["융선 상관 (NCC)", 0.15, "9AAAD8"]];
  let x = M; const bw = CW;
  parts.forEach(p => {
    const w = bw * p[1];
    s.addShape(pres.shapes.RECTANGLE, { x, y: 1.9, w, h: 0.9, fill: { color: p[2] }, line: { color: WHITE, width: 2 } });
    text(s, `${Math.round(p[1] * 100)} %`, { x, y: 1.9, w, h: 0.9, fontSize: 24, bold: true, color: WHITE, align: "center", valign: "middle" });
    text(s, p[0], { x, y: 2.9, w, h: 0.4, fontSize: 16, bold: true, align: "center" });
    x += w;
  });
  const notes = [
    ["MCC", "특징점마다 주변 특징점 분포를 원통형 코드로 만들어 비교 (LSS-R 이완)"],
    ["정렬", "MCC로 찾은 정렬 후보 30개를 모두 맞춰 보고 가장 좋은 것을 고른다"],
    ["탄성", "피부가 많이 늘어나는 FVC2004(iType 3)는 TPS 탄성 정렬로 다시 채점"],
    ["대칭", "A→B · B→A 각각 1 − exp(−s / 0.3)로 0~1에 맞춘 뒤 평균, 소수 셋째 자리 반올림"],
  ];
  notes.forEach((n, i) => {
    const y = 3.75 + i * 0.75;
    text(s, n[0], { x: M, y, w: 1.3, h: 0.5, fontSize: 18, bold: true, color: NAVY });
    text(s, n[1], { x: M + 1.4, y, w: CW - 1.4, h: 0.6, fontSize: 18 });
  });
  s.addNotes("[0:50] KISA_Compare. 가중치 0.5 / 0.2 / 0.15 / 0.15 (algo/DESIGN.md 1장, PROJECT.md 2.3절).\n" +
    "MCC만 쓰면 특징점이 적은 흐린 영상에서 약하고, 방향장·융선 상관은 특징점이 없어도 전체 무늬로 비교한다.\n" +
    "TPS는 FVC2000에서는 오히려 나빠져서(잘못된 짝을 휘어 맞춤) iType 3에만 켰다.\n" +
    "점수 순서: 방향마다 결합 점수 s를 1 − exp(−s/0.3)로 변환 → 두 방향 평균 → 0~1로 자른 뒤 소수 셋째 자리 반올림 (Matcher.cpp compareOneWay · compare, KisaApi.cpp).");
}
// 7. 자체 성능시험
{
  const s = content("알고리즘 성능 시험 결과", "알고리즘");
  const rows = [[H("DB"), H("EER", { align: "right" }), H("FMR100", { align: "right" }), H("FMR1000", { align: "right" }), H("FTE", { align: "right" })],
    [C("FVC2000 DB3"), C("4.717 %", { align: "right", bold: true }), C("8.571 %", { align: "right" }), C("25.357 %", { align: "right" }), C("0 %", { align: "right" })],
    [C("FVC2002 DB3"), C("1.582 %", { align: "right", bold: true }), C("2.500 %", { align: "right" }), C("6.786 %", { align: "right" }), C("0 %", { align: "right" })],
    [C("FVC2004 DB1"), C("6.426 %", { align: "right", bold: true }), C("10.714 %", { align: "right" }), C("15.357 %", { align: "right" }), C("0 %", { align: "right" })],
    [C("평균", { bold: true }), C("4.24 %", { align: "right", bold: true, color: ACCENT, fontSize: 20 }), C(""), C(""), C("")]];
  table(s, rows, { x: M, y: 1.8, w: 6.6, colW: [1.85, 1.2, 1.3, 1.3, 0.95], rowH: 0.5, fontSize: 18 });
  bullets(s, [
    "명세 8쪽 EER (EER* 아님): 등록 · 매칭 실패도 not-match",
    "DB마다 가능한 모든 순서쌍: 본인 560 + 타인 5,760 = 6,320회",
    "평균 = DB별 EER의 산술평균 (4.717 + 1.582 + 6.426) / 3",
    "제출하는 64비트 DLL을 우리 평가 프로그램으로 측정",
  ], { x: M, y: 4.55, w: 6.6, h: 2.3, fontSize: 18 });
  image(s, A + "det_curve_FVC2002_DB3_B.png", 7.55, 1.8, 5.18, 3.9);
  caption(s, "FVC2002 DB3 DET 곡선 (평가 프로그램 출력)", { x: 7.55, y: 5.78, w: 5.18, h: 0.3 });
  s.addNotes("[1:00] 자체 성능시험 결과.\n" +
    "출처: FpEvalCli --dll build-x64/Release/FpAlgo.dll --db data/<DB> --itype <1|2|3> --preset all --workers 16 --report html,docx\n" +
    "→ assets/metrics_FVC2000_DB3_B.csv 등 (EER 0.04717262 / 0.01582341 / 0.06426091, FMR100·FMR1000 같은 파일), DET 그림은 report/figures/det_curve.pdf를 PNG로 변환.\n" +
    "평균 EER: 명세 12쪽 'DB 3개의 EER의 평균' → 산술평균 4.242 %. 32비트 DLL도 같은 값 (슬라이드 21).\n" +
    "참고: 평가 프로그램 기본값인 FVC 프로토콜(타인 비교 45회)로 재면 FVC2002가 2.183 %로 나온다 — 비교 조합이 달라서다. 발표 수치는 모든 순서쌍 기준.");
}
// 8. 개선 과정
{
  const s = content("알고리즘 개선 과정", "알고리즘");
  const labels = ["기본 MCC", "방향 · 영역\n조정", "Gabor 2회\n+ 짝짓기", "방향장\n+ 함께 정렬", "융선 상관\n+ 양방향", "방향 보정\n+ 영역", "TPS\n탄성 정렬", "제출 DLL"];
  const values = [11.17, 9.36, 8.04, 5.23, 5.16, 4.43, 4.22, 4.24];
  s.addChart(pres.charts.LINE, [{ name: "평균 EER (%)", labels, values }], {
    x: M, y: 1.75, w: 8.2, h: 4.6, chartColors: [NAVY], lineSize: 3, lineDataSymbol: "circle", lineDataSymbolSize: 9,
    showValue: true, dataLabelPosition: "t", dataLabelFontSize: 14, dataLabelFontFace: FONT, dataLabelColor: INK, dataLabelFormatCode: "0.00",
    catAxisLabelFontSize: 12, catAxisLabelFontFace: FONT, catAxisLabelColor: MUTED, catAxisLabelRotate: 0.0001, catAxisLabelFrequency: 1,  // 0이면 pptxgenjs가 rot를 쓰지 않아 PowerPoint가 자동으로 기울인다 valAxisLabelFontSize: 12, valAxisLabelFontFace: FONT,
    valAxisLabelColor: MUTED, valAxisMinVal: 0, valAxisMaxVal: 14, valAxisMajorUnit: 2, valGridLine: { color: HAIR, size: 0.75 },
    catGridLine: { style: "none" }, showLegend: false, showTitle: true, title: "평균 EER (%) — DB 3개, 모든 순서쌍", titleFontSize: 14,
    titleFontFace: FONT, titleColor: MUTED,
  });
  label(s, "효과가 없어 뺀 시도", 9.15, 1.8, 3.6);
  bullets(s, ["Hough 투표 정렬 후보", "학습한 점수 결합 가중치 (손으로 정한 값과 같음)", "영상 품질 기반 점수 보정", "느슨한 지문 영역"],
          { x: 9.15, y: 2.2, w: 3.6, h: 2.3, fontSize: 16 });
  label(s, "남은 오류", 9.15, 4.55, 3.6);
  text(s, "약 55 %는 흐리거나 건조한 영상,\n나머지는 피부가 심하게 늘어난 영상", { x: 9.15, y: 4.95, w: 3.6, h: 1.2, fontSize: 16 });
  caption(s, "출처: experiments/results.csv (225개 설정). 앞 두 단계는 점수 재조정 전 측정이라 EER이 실제보다 낮게(좋게) 나왔을 수 있다.",
          { x: M, y: 6.45, w: CW, h: 0.32, fontSize: 14 });
  s.addNotes("[1:10] 개선 과정. 각 점은 experiments/results.csv에서 채택한 설정의 평균 EER:\n" +
    "baseline-mcc-lssr 11.17 → defaults-v0.2 9.36 → LP-tau0.1 8.04 (커밋 1e48ead) → v06-defaults 5.23 (2431ed5) → v08-defaults 5.16 (f461d9e) → v10-check 4.43 → v14-profile 4.22 (7a5a5dc) → 제출 MSVC DLL 4.242.\n" +
    "가장 크게 줄인 것: 방향장 점수 결합과 정렬을 함께 고르기(8.0 → 5.2). 실험은 손가락 단위 부트스트랩으로 비교해 우연한 개선은 채택하지 않았다.\n" +
    "TPS 탄성 정렬은 FVC2004(iType 3)에만 적용. TPS 단계는 실험용 MinGW 빌드(4.22 %), 제출 DLL은 MSVC 빌드(4.24 %).\n" +
    "주의: 초기 두 값은 소수 셋째 자리 반올림으로 타인 점수가 동점이 되던 시기의 측정이라 실제보다 약 1 %p 좋게 보였을 수 있다 (점수 재조정 1e48ead에서 해결).");
}
// =====================================================================================================
pres.addSection({ title: "평가 프로그램" });
// 4. 전체 구조
{
  const s = content("평가 프로그램 구조", "평가 프로그램");
  box(s, M, 1.95, 2.6, 0.95, "FpEval.exe", "Qt GUI · 5단계 화면", { fill: PANEL, line: PANEL });
  box(s, M, 3.1, 2.6, 0.95, "FpEvalCli.exe", "명령줄 · 같은 엔진", { fill: PANEL, line: PANEL });
  box(s, 3.75, 1.95, 3.1, 2.1, "evalcore", "평가 엔진 라이브러리\nDB 읽기 · 시험 계획 · 병렬 실행\n지표 · 그래프 · 리포트", { line: NAVY, titleColor: NAVY });
  arrow(s, M + 2.6, 2.42, 3.75, 2.75); arrow(s, M + 2.6, 3.57, 3.75, 3.25);
  box(s, 7.65, 1.95, 2.6, 2.1, "AlgoHost32 / 64", "워커마다 1개\n충돌 · 시간 초과\n버퍼 넘침 감지", { line: NAVY, titleColor: NAVY });
  arrow(s, 6.85, 3.0, 7.65, 3.0);
  text(s, "이름 있는\n파이프", { x: 6.88, y: 2.35, w: 0.74, h: 0.6, fontSize: 12, color: MUTED, align: "center", valign: "bottom", margin: 0 });
  box(s, 10.95, 1.95, 1.78, 2.1, "평가 대상 DLL", "KISA_Enroll\nKISA_Attempt\nKISA_Compare", { fill: PANEL, line: PANEL, bodySize: 13 });
  arrow(s, 10.25, 3.0, 10.95, 3.0);
  label(s, "DLL을 별도 프로세스에서 실행하는 이유", M, 4.55, 6);
  bullets(s, [
    "DLL이 메모리를 잘못 건드려 죽어도, 죽는 것은 호스트 프로세스 하나 → 그 호출만 '충돌'로 기록하고 호스트를 다시 띄운다",
    "제한 시간 안에 답이 없으면 호스트를 끝내고 '시간 초과'로 기록한 뒤 평가를 이어 간다",
    "32비트 · 64비트 DLL 모두 평가 (호스트를 비트 수에 맞춰 고른다)",
  ], { x: M, y: 4.95, w: CW, h: 1.9, fontSize: 18 });
  s.addNotes("[1:00] 전체 구조. GUI와 명령줄은 같은 엔진(evalcore)을 쓴다. 평가 대상 DLL은 평가 프로그램 안에서 직접 부르지 않고, 워커마다 하나씩 띄운 AlgoHost 프로세스 안에서 부른다.\n" +
    "같은 프로세스에서 부르면 DLL이 죽을 때 평가 프로그램도 같이 죽는다. 이 구조가 오류 감지의 기반이다.\n" +
    "Job 객체로 평가 프로그램이 끝나면 호스트도 함께 정리된다 (eval/core/src/AlgoWorker.cpp). 관련 설계: eval/DESIGN.md 1장.");
}
// 10. ① GUI
{
  const s = content("화면 구성과 시험 환경 설정", "평가 프로그램");
  spec(s, "DLL · 테스트 DB 폴더 선택, 등록 · 본인 · 타인 비교 규칙, 리포트 항목, 저장 폴더 선택 (3쪽)");
  image(s, SHOT + "11_setup.png", M, 2.5, 6.1, 3.81);
  image(s, A + "crop_setup_error.png", 6.95, 2.5, 5.78, 1.57);
  caption(s, "검증 실패: 잘못된 칸에 빨간 테두리 + × 와 이유", { x: 6.95, y: 4.12, w: 5.78, h: 0.3 });
  bullets(s, ["DLL 비트 수 · KISA 함수 3개 · SHA-256 자동 확인", "DB 영상 수 · 센서 종류(iType) 자동 판별, 미리보기",
              "저장 폴더 3개: 템플릿 · 평가 결과(로그) · 리포트", "왼쪽 단계 목차: 완료 ✓ · 지금 단계 · 실행 중 잠김",
              "어두운 모드 · 150 % 배율 · 1280×720 대응"].map(t => ({ text: t, options: { paraSpaceAfter: 6 } })),
          { x: 6.95, y: 4.55, w: 5.78, h: 2.2, fontSize: 16 });
  s.addNotes("[0:40] 명세 3쪽 GUI 요구 6가지를 1·2·5단계 화면에서 모두 고른다.\n" +
    "근거: docs/design/after/11_setup.png(정상), 06_setup_error.png(DLL이 아닌 파일 · 영상 없는 폴더), after-150/(150 % 배율, 1280×720).\n" +
    "단계 목차는 MainWindow + StepList/StepDelegate, 검증 표시는 PathEdit::setError (eval/gui).");
}
// 11. ② 완성도
{
  const s = content("시험 규칙과 리포트 항목", "평가 프로그램");
  spec(s, "1장 등록, 본인 · 타인 비교의 다양한 조합, 리포트 항목 on/off와 특정 항목의 적용 수식 선택 (5쪽)");
  image(s, A + "crop_rules.png", M, 2.5, 6.1, 2.55);
  caption(s, "2 시험 규칙: 규칙을 바꾸면 오른쪽 계획이 바로 다시 만들어진다", { x: M, y: 5.1, w: 6.1, h: 0.3, fontSize: 14 });
  label(s, "수식 선택 (결과 · 리포트 화면)", M, 5.6, 6.1);
  text(s, "EER: FVC 추정(t₁, t₂, 명세 수식) 또는 FMR · FNMR 교차점 선형 보간\nFTA: 인식 템플릿 실패를 N_EF 또는 N_MF로 집계", { x: M, y: 5.98, w: 6.1, h: 0.75, fontSize: 15 });
  const rows = [[H("구분"), H("지원하는 것")],
    [C("등록", { bold: true }), C("모든 영상 · 첫 장 · 지정 순번 · 무작위 k장")],
    [C("본인 비교", { bold: true }), C("모든 순서쌍 · 중복 제거(i<j) · 무작위 k개 · 안 함")],
    [C("타인 비교", { bold: true }), C("모두 · 첫 장끼리 · 지정 순번 · 무작위 k개 · 안 함")],
    [C("규칙 묶음", { bold: true }), C("FVC 프로토콜 · K-NBTC식 ·\n전체 조합(모든 순서쌍)")],
    [C("리포트", { bold: true }), C("항목 21개 on/off, 형식 HTML · Word")],
    [C("수식 선택", { bold: true }), C("EER 2종 · 인식 템플릿 실패 처리 2종")]];
  table(s, rows, { x: 6.95, y: 2.5, w: 5.78, colW: [1.35, 4.43], rowH: 0.62, fontSize: 16 });
  s.addNotes("[0:50] 규칙 클래스: EnrollRule / GenuineRule / ImpostorRule와 파생 12개 (eval/core/include/eval/).\n" +
    "수식 선택: MetricOptionsBox — 결과 화면과 리포트 화면이 같은 설정을 공유, 바꾸면 지표가 바로 다시 계산된다 (시연 영상 결과 화면).\n" +
    "근거 화면: docs/design/after/12_rules.png, 18_report_ready.png.");
}
// 12. ③ 공정성·재현성
{
  const s = content("평가 공정성과 재현성", "평가 프로그램");
  spec(s, "알고리즘이 유추할 수 있는 규칙 차단(비교 순서 무작위), 동일 이미지 비교 금지, random 조합의 저장 · 불러오기 (4~5쪽)");
  const flow = [["시드 20261118", "시험 규칙에 표시"], ["계획 325회", "실행 순서 무작위"], ["계획 저장…", "plan.csv (시드 포함)"], ["계획 불러오기…", "순서까지 그대로 재현"]];
  flow.forEach((f, i) => {
    const x = M + i * 3.178;
    box(s, x, 2.6, 2.6, 1.05, f[0], f[1], { fill: i === 3 ? "EEF2FA" : WHITE, line: NAVY, titleColor: NAVY });
    if (i < 3) arrow(s, x + 2.6, 3.12, x + 3.178, 3.12);
  });
  label(s, "공정성", M, 4.05, 5.8);
  bullets(s, ["추출 순서와 비교 순서를 모두 섞는다", "시드 줄이 없는 비교쌍 목록도 시드로 섞는다", "자기 자신과의 비교는 규칙과 관계없이 제외"],
          { x: M, y: 4.45, w: 5.9, h: 2.4, fontSize: 18 });
  label(s, "같은 영상 판정", 6.95, 4.05, 5.8);
  bullets(s, ["파일 이름이 아니라 화소 내용으로 판정", "형식(TIFF · BMP · PGM · RAW)이 달라도 제외", "제외 건수를 계획 요약에 표시"],
          { x: 6.95, y: 4.45, w: 5.78, h: 2.4, fontSize: 18 });
  s.addNotes("[0:40] 시연 영상 0:20 이후 '새 시드'를 눌러 순서가 바뀌는 것을 보여 준다. 계획 저장 · 불러오기는 2 시험 규칙 화면의 '계획 저장…' · '계획 · 비교쌍 목록 불러오기…' 버튼.\n" +
    "코드: PlanGenerator (순서 섞기, 자기 비교 · 같은 화소 제외), PlanFile::load (시드 줄이 없는 비교쌍 목록은 항상 시드로 섞음), Database::pixelHash.\n" +
    "단위 테스트: 같은 규칙·시드 → 같은 계획, 다른 시드 → 다른 순서 (eval/tests/test_main.cpp testSelectionRules 등).");
}
// 13. ④ 오류 감지
{
  const s = content("오류 감지와 안정성", "평가 프로그램");
  spec(s, "알고리즘 오류 감지(timeout, crash, 출력과 동작 불일치 등), 알고리즘 강제 종료 (4쪽)");
  const rows = [[H("시험용 DLL (동작)"), H("평가 프로그램이 기록한 것")],
    [C("정상"), C("추출 149 · 비교 325 모두 성공", { color: OK })],
    [C("충돌 (널 포인터 쓰기 · abort)"), C("× 충돌 14건 — 워커 다시 시작, 평가 계속", { color: BAD })],
    [C("출력 버퍼 넘겨 쓰기"), C("× 충돌 12건 (보호 영역 침범)", { color: BAD })],
    [C("입력 버퍼 넘겨 읽기"), C("× 충돌 12건 (보호 영역 침범)", { color: BAD })],
    [C("프로세스 종료 exit(77)"), C("× 충돌 22건 (종료 코드 77)", { color: BAD })],
    [C("응답 없음"), C("! 시간 초과 2건 (2초 후 프로세스 종료)", { color: ACCENT })],
    [C("템플릿 크기 거짓 보고"), C("× 출력 불일치 25건", { color: BAD })],
    [C("범위 밖 점수 (1.5)"), C("× 출력 불일치 16건", { color: BAD })],
    [C("소수 넷째 자리 점수"), C("× 출력 불일치 23건", { color: BAD })],
    [C("실패 반환"), C("! 실패 반환 15건", { color: ACCENT })]];
  table(s, rows, { x: M, y: 2.45, w: 7.0, colW: [2.85, 4.15], rowH: 0.38, fontSize: 16 });
  image(s, A + "crop_run_errors.png", 7.95, 2.45, 4.78, 3.3);
  caption(s, "3 실행 화면 (dummy_crash.dll): 상태마다 아이콘 + 색, 0건은 흐리게", { x: 7.95, y: 5.8, w: 4.78, h: 0.3 });
  label(s, "강제 종료 · 오류 건만 재수행", 7.95, 6.2, 4.78);
  text(s, "실행 중 언제든 강제 종료, 실패한 호출만 다시 실행", { x: 7.95, y: 6.5, w: 4.78, h: 0.3, fontSize: 14 });
  s.addNotes("[1:00] 시험용 DLL 10종(eval/tests/dummy_algo.cpp)을 FVC2002로 평가한 실측값.\n" +
    "명령: FpEvalCli --dll build-x64/eval/Release/dummy_<종류>.dll --db FVC2002_DB3_B --itype 2 --workers 8 --timeout-extract 3000 --timeout-compare 2000 (evidence/measure.log, 각 run의 logs/extract.csv · compare.csv 상태 열).\n" +
    "범위 밖 점수: 시험용 DLL은 1.5를 돌려준다. NaN · 음수도 같은 검사로 잡는다(AlgoWorker.cpp).\n" +
    "충돌은 추출 13 + 비교 1 = 14건. 등록 실패 영상과의 비교는 미수행(SKIPPED)으로 FNMR에 들어간다.\n" +
    "보호 영역: 출력·입력 버퍼 뒤에 접근 금지 페이지(GuardedBuffer)를 붙여 넘겨 쓰기/읽기를 바로 잡는다. 충돌 처리는 SEH(host/SafeCall.cpp).");
}
// 14. ⑤ 병렬·부분
{
  const s = content("병렬 평가와 부분 평가", "평가 프로그램");
  spec(s, "동시 수행 개수를 고르는 병렬 평가, 파일에 나열된 비교쌍만 시험하는 부분 평가 (4쪽)");
  s.addChart(pres.charts.BAR, [{ name: "소요 시간 (초)", labels: ["병렬 1", "병렬 4", "병렬 16"], values: [28.0, 7.7, 4.5] }], {
    x: M, y: 2.5, w: 6.4, h: 3.9, barDir: "bar", chartColors: [NAVY], showValue: true, dataLabelPosition: "outEnd", dataLabelFontSize: 16,
    dataLabelFontFace: FONT, dataLabelColor: INK, dataLabelFormatCode: "0.0\" 초\"", catAxisLabelFontSize: 16, catAxisLabelFontFace: FONT,
    catAxisLabelColor: INK, valAxisHidden: true, valAxisMinVal: 0, valAxisMaxVal: 34, valGridLine: { style: "none" }, catGridLine: { style: "none" }, showLegend: false,
    showTitle: true, title: "FVC2002 모든 순서쌍 (템플릿 160 + 비교 6,320)", titleFontSize: 14, titleFontFace: FONT, titleColor: MUTED, barGapWidthPct: 60,
    catAxisOrientation: "maxMin",
  });
  caption(s, "같은 결과(EER 1.582 %)가 병렬 수와 관계없이 나온다. 16코어 PC, 64비트 DLL", { x: M, y: 6.45, w: 6.4, h: 0.4 });
  label(s, "부분 평가 3가지", 7.35, 2.5, 5.4);
  box(s, 7.35, 2.95, 5.38, 1.0, "비교쌍 목록 파일", "\"등록 영상,인식 영상\" 줄만 평가 (예시 파일 동봉)", { align: "left" });
  box(s, 7.35, 4.1, 5.38, 1.0, "실행 순번 범위", "예: 10001 ~ 20000번 비교만 실행", { align: "left" });
  box(s, 7.35, 5.25, 5.38, 1.0, "오류 건만 재수행", "실패한 호출만 다시 실행, 나머지 결과는 그대로", { align: "left" });
  s.addNotes("[0:40] 측정: FpEvalCli --preset all --workers 1 / 4 / 16 --no-templates --report none (evidence/measure.log: 28.0 s / 7.7 s / 4.5 s, 이 PC CPU 16코어).\n" +
    "병렬 4에서 3.6배, 16에서 6.2배. 워커마다 AlgoHost 프로세스를 하나씩 띄운다. EER은 세 경우 모두 1.582 %로 같다.\n" +
    "부분 평가: installer/examples/pairs_example.csv, GUI 2단계 '계획 · 비교쌍 목록 불러오기…', CLI --plan / --range / --retry.");
}
// 15. ⑥ 지표 정확성
{
  const s = content("성능 지표 계산", "평가 프로그램");
  spec(s, "FTE · REJ · FMR · FNMR(7쪽), EER · EER*(8쪽), ZeroFMR · ZeroFNMR · FMR100 · FMR1000 · 시간 · 크기(9쪽)");
  const rows = [[H("지표"), H("명세"), H("코드")],
    [C("FTE · REJ", { bold: true }), C("등록 실패율 · 수행한 비교 중 실패율(본인 · 타인)"), C("MetricsCalculator")],
    [C("FMR(t)", { bold: true }), C("N_I,s≥t / N_I (실패 포함 전체 타인)"), C("MetricsCalculator")],
    [C("FNMR(t)", { bold: true }), C("(N_G,EF + N_G,MF + N_G,s<t) / N_G"), C("MetricsCalculator")],
    [C("EER", { bold: true }), C("t₁ = max{FNMR≤FMR}, t₂ = min{FNMR≥FMR}"), C("FvcEerEstimator")],
    [C("EER*", { bold: true }), C("성공한 비교만으로 FMR* · FNMR*"), C("MetricsCalculator")],
    [C("기타\n(9쪽)", { bold: true }), C("Zero 2종 · FMR100 · FMR1000 · 시간 · 크기"), C("MetricsCalculator")]];
  table(s, rows, { x: M, y: 2.45, w: 7.2, colW: [1.1, 4.15, 1.95], rowH: 0.42, fontSize: 14 });
  s.addText([
    { text: "for (size_t i = 0; i < last; ++i) {\n", options: {} },
    { text: "    if (c[i].fnmr <= c[i].fmr) i1 = i;            // 가장 큰 t₁\n", options: {} },
    { text: "    if (i2 < 0 && c[i].fnmr >= c[i].fmr) i2 = i;  // 가장 작은 t₂\n", options: {} },
    { text: "}\n", options: {} },
    { text: "r.eer = 0.5 * (r.low + r.high);  // [low, high]의 가운데", options: {} },
  ], { x: M, y: 5.8, w: 7.2, h: 1.1, fontFace: "Consolas", fontSize: 12, color: INK, fill: { color: PANEL }, margin: 8, valign: "middle", isTextBox: true });
  caption(s, "왼쪽 코드: eval/core/src/FvcEerEstimator.cpp (줄였음)", { x: 8.15, y: 6.45, w: 4.58, h: 0.28 });
  label(s, "검증", 8.15, 2.5, 4.6);
  bullets(s, [
    { text: "손 계산 단위 테스트: FVC EER 두 분기, FMR100 · FMR1000, 실패 처리" },
    { text: "교수님 검사기와 같은 점수 (104_1 vs 104_4 = 0.671)" },
    { text: "명세 수식 ↔ 코드 줄 대조표 작성 (docs/AUDIT.md)" },
    { text: "적용 수식은 리포트 부록에 그대로 기록" },
  ], { x: 8.15, y: 2.95, w: 4.58, h: 3.4, fontSize: 18 });
  s.addNotes("[1:00] 지표 계산은 evalcore의 MetricsCalculator + EerEstimator 계열(EerEstimator → FvcEerEstimator → InterpolatedEerEstimator, 보간은 FVC 추정의 파생).\n" +
    "9쪽 항목(ZeroFMR · ZeroFNMR · FMR100 · FMR1000, 평균 등록 · 매칭 시간(전체 · 본인 · 타인), 템플릿 크기(평균 · 최대))은 결과 화면과 리포트 표에 모두 나온다.\n" +
    "줄 단위 대조: docs/AUDIT.md 2절 (FTE, REJ, FMR, FNMR, EER, EER*, ZeroFMR, ZeroFNMR 모두 '일치').\n" +
    "손 계산 테스트 예: testFvcFirstBranch — 본인 {.2,.6,.6,.9}, 타인 {.1,.65} → t₁ .6, t₂ .65, EER 3/8 (eval/tests/test_main.cpp).\n" +
    "교수님 검사기 점수 0.671 = 우리 평가 프로그램 compare.csv의 104_1,104_4 점수 0.671000 (FVC2000_DB3_B, iType 1).");
}
// 16. ⑦ 리포트
{
  const s = content("성능 리포트 생성", "평가 프로그램");
  spec(s, "MS-Word 형식 · HTML 형식 리포트, 리포트의 그래프는 벡터 그림(또는 PDF)으로 별도 저장 (5쪽)");
  image(s, A + "report_page1.png", M, 2.45, 3.05, 4.05);
  caption(s, "report.html 첫 쪽 (A4 인쇄)", { x: M, y: 6.55, w: 3.05, h: 0.25 });
  image(s, A + "score_distribution_FVC2002_DB3_B.png", 3.9, 2.45, 2.9, 1.95);
  image(s, A + "fmr_fnmr_FVC2002_DB3_B.png", 3.9, 4.55, 2.9, 1.95);
  const rows = [[H("만드는 것"), H("형식")],
    [C("리포트 문서", { bold: true }), C("HTML (그래프 내장) · Word .docx")],
    [C("그래프 4종", { bold: true }), C("DET · 점수 분포 · FMR/FNMR · ROC")],
    [C("별도 저장", { bold: true }), C("그래프마다 SVG · PDF · EMF = 12개")],
    [C("데이터", { bold: true }), C("지표 · 오류 곡선 CSV")],
    [C("부록", { bold: true }), C("적용 수식, 오류 · 이상 동작 목록")]];
  table(s, rows, { x: 7.15, y: 2.45, w: 5.58, colW: [1.7, 3.88], rowH: 0.55, fontSize: 16 });
  text(s, "첫 쪽 요약 카드 6개: EER · FMR100 · FMR1000,\nFTE/FTA · 호출 오류 · K-NBTC 판정", { x: 7.15, y: 5.85, w: 5.58, h: 0.75, fontSize: 16, color: MUTED });
  s.addNotes("[0:40] 시연 영상 1:22부터 실제로 만든다. 그림은 FVC2002 모든 순서쌍 평가의 report.html(Edge 인쇄)과 report/figures의 그래프.\n" +
    "생성: ReportGenerator → ReportBuilder(내용) → HtmlReportWriter / DocxReportWriter(형식), 그래프는 Chart를 SvgCanvas / PdfCanvas / EmfCanvas에 그린다.\n" +
    "Word 리포트 화면은 백업 B3 (슬라이드 29).");
}
// 19. ⑨ 설치
{
  const s = content("설치 파일과 배포", "평가 프로그램");
  spec(s, "실행 코드(DLL, EXE)와 구동에 필요한 파일 제출 (14쪽), 설치 패키지까지 배포 (2쪽)");
  image(s, A + "installer_components.png", M, 2.5, 5.2, 5.2 * 460 / 595);  // 595 × 460 캡처
  caption(s, "설치 마법사: 구성 요소 선택 (전체 설치)", { x: M, y: 2.5 + 5.2 * 460 / 595 + 0.05, w: 5.2, h: 0.25 });
  const rows = [[H("항목"), H("내용")],
    [C("설치 파일", { bold: true }), C("FpEval-Setup-1.0.0.exe (17.2 MB, Inno Setup 6)")],
    [C("권한", { bold: true }), C("관리자 권한 없이 '현재 사용자'로 설치 가능")],
    [C("구성요소", { bold: true }), C("평가 프로그램, 알고리즘 DLL(64 · 32비트), 시험용 DLL")],
    [C("포함", { bold: true }), C("Qt · VC++ 런타임, 비교쌍 예시, 사용 안내")],
    [C("제거", { bold: true }), C("제거 프로그램 포함, 제거 후 설치 폴더 남지 않음 확인")],
    [C("고지", { bold: true }), C("Qt(LGPL v3) · Pretendard(OFL 1.1) 라이선스")]];
  table(s, rows, { x: 6.1, y: 2.5, w: 6.633, colW: [1.3, 5.333], rowH: 0.58, fontSize: 16 });
  s.addNotes("[0:30] 설치 파일 하나에 평가 프로그램, 64 · 32비트 알고리즘 DLL, 시험용 DLL이 들어 있다 (시연 영상 2:02에서 설치 폴더의 testdll 사용).\n" +
    "근거: installer/FpEval.iss, build_installer.ps1(빌드 · 테스트 · KISA 호출 검사 · 파일 모으기 · 컴파일), THIRD_PARTY_NOTICES.txt.\n" +
    "무인 설치 시험: /VERYSILENT /CURRENTUSER → FpEvalCli로 32·64비트 DLL 평가 → unins000.exe /VERYSILENT → 설치 폴더 없음 (docs/AUDIT.md 8절).\n" +
    "왼쪽 그림: 설치 마법사의 구성 요소 선택 화면 (평가 프로그램 48.2 MB는 필수, 알고리즘 DLL 64 · 32비트, 시험용 DLL 10종은 선택).");
}
// =====================================================================================================
pres.addSection({ title: "객체지향 설계" });
// 17. ⑧ 상속 구조
{
  const s = content("클래스 설계: 추상 클래스와 파생 클래스", "객체지향 설계");
  spec(s, "객체지향 설계 (13쪽 평가 항목). 팀 설계 원칙: 바뀌는 부분은 추상 · 파생 클래스로 분리, 클래스 하나당 파일 하나");
  const groups = [
    ["Chart", "DetChart · ScoreDistributionChart · ErrorRateChart · RocChart", "그래프 4종"],
    ["Canvas", "SvgCanvas · PdfCanvas · EmfCanvas", "그림 파일 3종"],
    ["ReportWriter", "HtmlReportWriter · DocxReportWriter", "리포트 형식"],
    ["ImageReader", "TiffReader · BmpReader · PgmReader · RawReader", "영상 형식"],
    ["Enroll · Genuine · ImpostorRule", "규칙마다 파생 클래스 4개 (모두 12개)", "시험 규칙"],
    ["EerEstimator", "FvcEerEstimator → InterpolatedEerEstimator", "EER 수식 선택"],
    ["StepPage", "SetupPage · RulesPage · RunPage · ResultsPage · ReportPage", "GUI 5단계 화면"],
    ["AlignmentMap (DLL)", "RigidAlignmentMap · ElasticAlignmentMap", "강체 · 탄성 정렬"],
  ];
  groups.forEach((g, i) => {
    const col = i % 2, row = Math.floor(i / 2);
    const x = M + col * 6.13, y = 2.5 + row * 1.08, w = 6.0;
    s.addShape(pres.shapes.RECTANGLE, { x, y, w, h: 0.95, fill: { color: WHITE }, line: { color: RULE, width: 1 } });
    text(s, g[0], { x: x + 0.15, y: y + 0.08, w: w - 1.95, h: 0.38, fontSize: 17, bold: true, color: NAVY });
    text(s, g[2], { x: x + w - 1.8, y: y + 0.1, w: 1.65, h: 0.36, fontSize: 14, color: MUTED, bold: true, align: "right" });
    text(s, "→ " + g[1], { x: x + 0.15, y: y + 0.5, w: w - 0.3, h: 0.38, fontSize: 14, color: INK });
  });
  s.addNotes("[1:00] 각 칸 윗줄의 굵은 남색 이름이 추상 기반 클래스(순수 가상 함수 + 가상 소멸자), 아랫줄 화살표 뒤가 파생 클래스. 추상 기반 클래스는 모두 10개(규칙 칸에 3개).\n" +
    "새 그래프·형식·규칙을 더할 때 호출하는 쪽(ReportGenerator, PlanGenerator, MainWindow)은 고치지 않는다.\n" +
    "전체 목록: eval/DESIGN.md 2장(클래스 목록, 상속도), algo/DESIGN.md 2장. 클래스 하나당 파일 하나로 분리한 기록: 리팩토링 커밋(3c97835, d287937, c55ce98).");
}
// 18. ⑧ 수업 개념 ↔ 코드
{
  const s = content("수업 내용의 적용", "객체지향 설계");
  const rows = [[H("수업 개념"), H("대표 코드")],
    [C("가상 함수 · 동적 바인딩"), C("ImageReader::read(), EerEstimator::estimate()")],
    [C("추상 클래스 · 인터페이스"), C("Canvas, ImageReader, StepPage")],
    [C("템플릿 메서드"), C("Chart::draw(), MainWindow::buildDocument()")],
    [C("연산자 오버로딩"), C("CsvLine <<, IniFile[], Image<T>(x, y)")],
    [C("클래스 · 함수 템플릿"), C("Image<T>, Accumulator<T>, Rng::shuffle<T>")],
    [C("예외 처리"), C("EvalError 계층, DLL은 KISA 오류 코드로")],
    [C("RAII · 복사 금지"), C("GuardedBuffer, PipeChannel (= delete)")],
    [C("static · friend · 멤버 포인터"), C("Chart::create, EvaluationSession, ParamTable")]];
  table(s, rows, { x: M, y: 1.75, w: 7.1, colW: [2.75, 4.35], rowH: 0.52, fontSize: 14 });
  label(s, "템플릿 메서드: 순서는 기반, 내용은 파생", 8.0, 1.75, 4.73);
  s.addText([
    { text: "void Chart::draw(Canvas& c) const {\n" },
    { text: "  const Frame f{80, topMargin(), ...};\n" },
    { text: "  drawPlot(c, f);  // 파생 클래스가 그림\n" },
    { text: "  c.text(..., title() ...);\n" },
    { text: "  c.strokeRect(f.x0, f.y0, ...);\n" },
    { text: "  c.text(..., xAxisLabel() ...);\n" },
    { text: "}" },
  ], { x: 8.0, y: 2.25, w: 4.73, h: 2.2, fontFace: "Consolas", fontSize: 14, color: INK, fill: { color: PANEL }, margin: 12, valign: "middle", isTextBox: true });
  caption(s, "eval/core/src/Chart.cpp (줄였음). 그래프 4종은 drawPlot() · title() 등만 재정의한다", { x: 8.0, y: 4.55, w: 4.73, h: 0.55, fontSize: 14 });
  s.addNotes("[0:50] 표의 전체판: eval/DESIGN.md 3장(수업 주제 ↔ 코드 위치 30여 줄), algo/DESIGN.md 3장.\n" +
    "Chart::draw(): 그리기 순서를 기반 클래스가 정하고, 그래프마다 다른 drawPlot()/title()/축 이름만 파생 클래스가 재정의 — 강의 07(가상 함수)의 동적 바인딩.\n" +
    "GUI도 같은 패턴: MainWindow::buildDocument()가 화면 틀(머리말 → 내용 → 이전/다음)을 만들고, StepPage 파생 클래스가 제목·설명·버튼을 가상 함수로 알려 준다.");
}
// =====================================================================================================
pres.addSection({ title: "시연" });
// 9. 시연
{
  const s = content("시연: 시험 설정부터 리포트까지", "시연");
  // 녹화 영상 1920 × 1030 (H.264, 소리 없음, 2:50). 표지 그림은 영상 0:57의 결과 화면
  const vh = 4.6, vw = vh * 1920 / 1030, vx = M, vy = 1.75;
  const poster = "data:image/png;base64," + require("fs").readFileSync(MEDIA + "demo_poster.png").toString("base64");
  s.addMedia({ type: "video", path: MEDIA + "demo.mp4", x: vx, y: vy, w: vw, h: vh, cover: poster, objectName: "시연 영상" });
  s.addShape(pres.shapes.RECTANGLE, { x: vx, y: vy, w: vw, h: vh, fill: { type: "none" }, line: { color: RULE, width: 0.75 } });
  const marks = [
    ["0:00", "시험 설정", "DLL 확인 · DB 선택"],
    ["0:20", "시험 규칙", "규칙 변경 · 새 시드"],
    ["0:50", "실행", "병렬 16개 프로세스"],
    ["0:56", "결과", "지표 · 그래프"],
    ["1:22", "리포트", "HTML · 그래프 파일"],
    ["2:02", "오류 감지", "dummy_crash.dll"],
  ];
  caption(s, "시연은 기본 규칙(FVC 프로토콜, 타인 비교 45회)이라 FVC2002 EER 2.183 %. 성능 시험(슬라이드 6)은 모든 순서쌍 기준 1.582 %",
          { x: vx, y: vy + vh + 0.1, w: CW, h: 0.3, fontSize: 14 });
  const lx = vx + vw + 0.3, lw = W - M - lx;
  marks.forEach((m, i) => {
    const y = vy + i * (vh / marks.length);
    text(s, m[0], { x: lx, y, w: 0.75, h: 0.42, fontSize: 16, bold: true, color: NAVY, valign: "middle" });
    text(s, m[1], { x: lx + 0.8, y, w: lw - 0.8, h: 0.42, fontSize: 16, bold: true, valign: "middle" });
    text(s, m[2], { x: lx + 0.8, y: y + 0.4, w: lw - 0.8, h: 0.34, fontSize: 12, color: MUTED, valign: "top" });
    if (i < marks.length - 1) s.addShape(pres.shapes.LINE, { x: lx, y: y + vh / marks.length - 0.06, w: lw, h: 0, line: { color: HAIR, width: 0.75 } });
  });
  s.addNotes("[3:00] 시연 영상 (2:50, 소리 없음). 영상을 클릭하면 재생된다. 화면이 바뀔 때마다 무엇을 하는지 말로 설명한다.\n" +
    "0:00 시험 설정: 64비트 FpAlgo.dll — 초록 확인 줄(64비트 · KISA 함수 3개 · SHA-256). DB 찾아보기 → FVC2002_DB3_B, 영상 80장, iType 자동, 미리보기.\n" +
    "0:20 시험 규칙: 규칙 묶음과 타인 비교를 바꾸면 오른쪽 시험 계획이 바뀐다. 새 시드 → 실행 순서가 바뀐다. 같은 시드면 항상 같은 계획.\n" +
    "0:50 실행: 병렬 16개 프로세스로 평가 시작 → 진행률, 상태별 호출 수 칸 → 끝나면 결과 화면으로 자동 이동.\n" +
    "0:56 결과: EER 2.183 %, K-NBTC 기준(EER ≤ 1 %) 미달 표시. 1:02 EER 계산을 선형 보간으로 바꾸면 2.222 %, 다시 FVC 추정으로 2.183 %. 그래프 탭: DET 곡선, 점수 분포, FMR/FNMR, ROC.\n" +
    "1:22 리포트: 리포트 만들기 → 브라우저에 report.html → 리포트 폴더의 figures에 그래프가 SVG · PDF · EMF로 따로 저장된다.\n" +
    "2:02 오류 감지 (2:02부터는 '실패 반환' 수정 후 다시 녹화한 장면): DLL을 설치 폴더 testdll의 dummy_crash.dll(32비트)로 바꿈 → 2:30 실행: 충돌 칸이 올라가고 실패 반환은 0 그대로, 평가는 끝까지 진행 → 2:31 결과: 판정 '결과 무효'(FTE · FTA 5 % 이상), 호출 오류 14건(충돌 14, 미수행 56), EER 44.365 % → 2:35 EER 계산을 선형 보간으로 바꾸면 44.444 %, 되돌림 → 2:38 그래프 탭 → 2:44 오류 목록 탭에 영상별 오류.\n" +
    "영상이 재생되지 않으면: 백업 슬라이드 B1(정상 흐름), B2(오류 감지), B3(리포트). 원본 영상: docs/presentation/media/demo.mp4");
}
// =====================================================================================================
pres.addSection({ title: "요구사항과 검증" });
// 요구사항 대응
{
  const s = content("명세 요구사항 대응", "요구사항과 검증");
  const items = [
    ["GUI 및 시험 환경 설정", "5단계 화면, DLL · DB 자동 확인, 잘못된 입력 표시", "9", "0:00"],
    ["성능 평가 기능 완성도", "등록 · 본인 · 타인 규칙, 리포트 항목 21개, 수식 선택", "10", "0:20, 0:56"],
    ["평가 공정성 및 재현성", "실행 순서 무작위, 같은 영상 제외, 계획 저장 · 불러오기", "11", "0:20"],
    ["오류 감지 및 안정성", "별도 프로세스, 충돌 · 시간 초과 · 출력 불일치, 강제 종료", "8, 12", "2:02"],
    ["병렬 평가 및 부분 평가", "병렬 수 선택, 비교쌍 목록 · 순번 범위 · 오류 재수행", "13", "0:50"],
    ["성능 평가 지표 산출 정확성", "명세 수식대로 FTE · FMR · FNMR · EER, 손 계산 테스트", "14", "0:56"],
    ["성능 리포트 생성", "HTML · Word, 그래프 SVG · PDF · EMF 별도 저장", "15", "1:22"],
    ["객체지향 설계", "추상 기반 클래스 10개(DLL 포함), 클래스 하나당 파일 하나", "17–18", "–"],
    ["설치 및 배포 완성도", "단일 설치 파일, 32 · 64비트 DLL과 시험용 DLL 포함", "16", "–"],
  ];
  const rows = [[H("명세 평가 항목 (13쪽)"), H("구현 내용"), H("상태", { align: "center" }), H("슬라이드", { align: "center" }), H("시연 영상", { align: "center" })]];
  items.forEach(it => rows.push([C(it[0], { bold: true }), C(it[1]), C("✓ 완료", { align: "center", bold: true, color: OK }), C(it[2], { align: "center" }), C(it[3], { align: "center" })]));
  table(s, rows, { x: M, y: 1.75, w: CW, colW: [3.3, 4.98, 1.1, 1.2, 1.553], rowH: 0.5, fontSize: 15 });
  s.addNotes("[0:40] 명세 13쪽의 평가 소프트웨어 항목 9개와, 각 항목을 구현한 내용과 설명한 슬라이드.\n" +
    "모든 항목을 구현했고, 각 항목은 해당 슬라이드와 시연 영상(슬라이드 19, 오른쪽 열의 시각)으로 보여 드렸다.");
}
// 20. 검증
{
  const s = content("테스트와 검증", "요구사항과 검증");
  stat(s, "1,333", "건", "단위 테스트 검사 통과\n지표 손 계산, 규칙,\n파일 형식, 예외", M, 1.85, 2.85, NAVY);
  stat(s, "18", "가지", "리팩토링 전후 같은 입력\n계획 · 로그 · 지표가\n바이트까지 동일", M + 3.095, 1.85, 2.85, NAVY);
  stat(s, "18,960", "", "알고리즘 리팩토링 전후\n비교 점수 전부 동일", M + 6.19, 1.85, 2.85, NAVY);
  stat(s, "PASS", "", "교수님 호환성 검사기\ntest_fingerDLL_x64", M + 9.285, 1.85, 2.85, OK);
  s.addText([
    { text: "DLL=FpAlgo.dll process=64-bit\n" },
    { text: "GetProcAddress KISA_Enroll: OK   KISA_Attempt: OK   KISA_Compare: OK\n" },
    { text: "END   KISA_Enroll rc=1 size=56902 error_code=0 message=OK\n" },
    { text: "END   KISA_Compare rc=1 score=0.671 error_code=0 message=OK\n" },
    { text: "RESULT PASS" },
  ], { x: M, y: 4.55, w: 7.6, h: 1.85, fontFace: "Consolas", fontSize: 13, color: INK, fill: { color: PANEL }, margin: 10, valign: "middle", isTextBox: true });
  caption(s, "교수님 검사기 log.txt 발췌 (104_1.tif, 104_4.tif, iType 1)", { x: M, y: 6.45, w: 7.6, h: 0.3 });
  bullets(s, ["32비트 DLL도 DB 3개 EER이 64비트와 같다", "수업 샘플 DLL(0.8f 점수)도 정상 평가", "팀원 리뷰 2회에서 나온 문제 모두 수정",
              "설치 파일: 설치 → 실행 → 제거 시험"], { x: 8.45, y: 4.55, w: 4.28, h: 2.3, fontSize: 16 });
  s.addNotes("[0:40] 검증 근거.\n" +
    "- evaltests.exe: build-x64 · build-win32 모두 '1333 passed, 0 failed' (테스트 함수 27개 안의 검사 1,333건).\n" +
    "- 리팩토링 전후 비교: 같은 입력 18가지(FVC DB 3개, 전체 조합, 순번 범위, 계획 재현, 비교쌍 목록, 오류 DLL 10종, 재수행, 리포트 다시 만들기)로 계획·로그·지표 파일 바이트 비교 (eval/DESIGN.md 4장, docs/AUDIT.md 8절).\n" +
    "- 알고리즘: 18,960 비교 점수 리팩토링 전후 동일 (algo/DESIGN.md 4장).\n" +
    "- 교수님 검사기: evidence/professor_testdll_log.txt. 32비트 DLL을 넣으면 64비트 검사기가 불러오지 못해(Win32 오류 193) FAIL → 제출은 64비트 DLL.");
}
// =====================================================================================================
pres.addSection({ title: "개발 과정" });
// 21. 개발 환경
{
  const s = content("개발 환경", "개발 과정");
  const rows = [[H("구분"), H("사용한 것")],
    [C("OS · PC", { bold: true }), C("Windows 11, 16코어 PC (성능 · 병렬 측정)")],
    [C("언어 · 컴파일러", { bold: true }), C("C++20, Visual Studio 2022 (MSVC), 32 · 64비트 빌드")],
    [C("빌드", { bold: true }), C("CMake, 설치 파일 빌드 스크립트(PowerShell)")],
    [C("GUI", { bold: true }), C("Qt 6.8.3 Widgets · Svg (LGPL v3, 동적 링크)")],
    [C("설치 파일", { bold: true }), C("Inno Setup 6")],
    [C("버전 관리", { bold: true }), C("Git, GitHub 공개 저장소")],
    [C("자체 도구", { bold: true }), C("fpbench · fpviz · dllcheck (C++), compare.py · dll_smoke.py (Python, 점검용 · 설치본 미포함)")],
    [C("테스트 데이터", { bold: true }), C("FVC2000 DB3 · 2002 DB3 · 2004 DB1 (각 80장)")]];
  table(s, rows, { x: M, y: 1.8, w: 7.6, colW: [2.1, 5.5], rowH: 0.54, fontSize: 16 });
  label(s, "직접 구현한 것 (외부 라이브러리 없이)", 8.5, 1.8, 4.23);
  bullets(s, ["지문 영상처리와 매칭 전부", "지표 계산 · EER 추정", "그래프 SVG · PDF · EMF", "Word(docx) · ZIP 쓰기", "TIFF · BMP · PGM 읽기, SHA-256", "프로세스 격리 · 파이프 통신"],
          { x: 8.5, y: 2.25, w: 4.23, h: 4.2, fontSize: 18 });
  s.addNotes("[0:25] 개발 환경 (명세 14쪽 필수). 외부 라이브러리는 GUI용 Qt 하나, 글꼴 Pretendard(OFL). 나머지는 직접 구현 (PROJECT.md 1장).\n" +
    "빌드: build-win32(32비트 DLL · AlgoHost32 · 시험용 DLL), build-x64(64비트 DLL · GUI · CLI · AlgoHost64). README.md에 명령.");
}
// 22. AI 활용
{
  const s = content("AI 활용", "개발 과정");
  // 왼쪽: 팀이 한 일 (판단 · 결정 · 확인), 오른쪽: AI가 도운 일 (도구)
  const teamW = 5.75, aiX = M + teamW + 0.2, aiW = W - M - aiX;
  s.addShape(pres.shapes.RECTANGLE, { x: M, y: 1.75, w: teamW, h: 3.15, fill: { color: "EEF2FA" }, line: { color: "EEF2FA" } });
  text(s, "팀이 한 일", { x: M + 0.25, y: 1.88, w: teamW - 0.5, h: 0.4, fontSize: 18, bold: true, color: NAVY });
  bullets(s, ["명세 분석, 요구사항과 평가 항목 정리", "알고리즘 방향 결정, 실험 결과로 설정 채택",
              "팀원 코드 리뷰 2회, AI 코드와 결과 검토", "화면 디자인 결정 (시안 3개 중 투표)",
              "설치 · 실행 직접 시험, 시연 구성과 녹화", "발표 구성과 발표"].map(t => ({ text: t, options: { paraSpaceAfter: 4 } })),
          { x: M + 0.25, y: 2.36, w: teamW - 0.4, h: 2.45, fontSize: 15 });
  // 오른쪽: 단계별로 AI를 어디에 썼는지 (도구 · 기간 · 확인 방법 포함)
  s.addShape(pres.shapes.RECTANGLE, { x: aiX, y: 1.75, w: aiW, h: 3.15, fill: { color: PANEL }, line: { color: PANEL } });
  text(s, "AI가 도운 일 (단계별)", { x: aiX + 0.25, y: 1.88, w: aiW - 0.5, h: 0.4, fontSize: 18, bold: true, color: NAVY });
  text(s, "Claude Code · 11월 18일부터 사용", { x: aiX + 0.25, y: 1.88, w: aiW - 0.5, h: 0.4, fontSize: 13, color: MUTED, align: "right", valign: "middle" });
  const aiRows = [
    ["알고리즘", "실험 코드 작성, 설정 225개 비교 자동화"],
    ["평가 프로그램", "클래스 · GUI 코드 초안, 리팩토링"],
    ["점검", "명세 ↔ 코드 대조 보고서 (docs/AUDIT.md)"],
    ["문서 · 발표", "설계 문서, 디자인 시안 3개, 발표 자료 초안"],
  ];
  aiRows.forEach((r, i) => {
    const y = 2.38 + i * 0.47;
    text(s, r[0], { x: aiX + 0.25, y, w: 1.45, h: 0.4, fontSize: 15, bold: true, valign: "middle" });
    text(s, r[1], { x: aiX + 1.75, y, w: aiW - 1.95, h: 0.4, fontSize: 15, valign: "middle" });
  });
  text(s, "확인 방법: 단위 테스트 1,333건, 리팩토링 전후 같은 입력 18가지로\n결과 파일 바이트 비교, 성능은 직접 다시 측정한 뒤 반영",
       { x: aiX + 0.25, y: 4.28, w: aiW - 0.5, h: 0.55, fontSize: 13, color: MUTED });
  label(s, "AI가 틀렸고 사람이 바로잡은 사례", M, 5.1, 8);
  const cases = [
    ["반올림 동점", "소수 셋째 자리 반올림으로 타인 점수가 몰려 EER이 약 1 %p 좋게 보임 → 점수 재조정 후 다시 측정"],
    ["명세 오독", "6쪽 iType 표를 1 / 2 / 2로 읽음 → 원문 쪽을 직접 확인해 1 / 2 / 3"],
    ["숫자 섞임", "문서의 평균 EER에 다른 빌드 값이 섞임 → 점검 보고서에서 찾아 4.24 %로 통일"],
  ];
  cases.forEach((c, i) => {
    const y = 5.5 + i * 0.47;
    text(s, c[0], { x: M, y, w: 1.6, h: 0.42, fontSize: 15, bold: true, color: ACCENT });
    text(s, c[1], { x: M + 1.7, y, w: CW - 1.7, h: 0.42, fontSize: 15 });
  });
  s.addNotes("[1:30] AI 활용 (명세 14쪽: 상세 설명 필수). 사용한 AI 도구: Claude Code (Anthropic).\n" +
    "핵심 메시지: 무엇을 만들지, 무엇을 채택할지, 결과가 맞는지는 팀이 판단했고, AI는 코드 초안 · 실험 · 점검을 빠르게 하는 도구로 썼다.\n" +
    "팀이 한 일: 명세를 읽고 평가 항목을 정리, 실험 결과를 비교해 알고리즘 설정 채택, 팀원 리뷰 2회로 문제를 찾아 수정(슬라이드 21), 디자인 시안 3개 중 C안을 투표로 결정, 설치 파일로 설치 · 실행 시험, 시연 순서를 정하고 직접 조작해 녹화(슬라이드 19).\n" +
    "AI 결과는 그대로 믿지 않고 바이트 비교 · 손 계산 테스트 · 실측으로 검증했다. 아래 세 사례가 그 과정에서 사람이 잡아낸 것.\n" +
    "사례 근거: 반올림 동점 — 커밋 1e48ead(score rescale); 명세 오독 — 팀원 리뷰에서 iType 표를 1/2/2로 읽은 것을 원문으로 확인; 숫자 섞임 — docs/AUDIT.md 3절(평균 EER 4.24 % vs 4.22 %).\n" +
    "추가로 말할 수 있는 것: 설치 시험 중 호스트 고아 프로세스 버그를 재현해 원인을 찾고 고침(커밋 f159a61).");
}
// 24. 역할과 기여도
{
  const s = content("역할 분담과 기여도", "개발 과정");
  const people = [  // [이름, 기여도 %, 맡은 일] — 팀 합의, 합계 100
    ["최재원", 50, ["알고리즘 DLL 개발 · 성능 실험", "평가 프로그램 설계 · 구현", "설치 파일 · 발표 자료 제작"]],
    ["양서준", 35, ["알고리즘 DLL 개발", "GUI 화면 설계 참여", "최종 발표"]],
    ["김대현", 15, ["중간 발표"]],
  ];
  people.forEach(([p, pct, roles], i) => {
    const x = M + i * 4.1;
    s.addShape(pres.shapes.RECTANGLE, { x, y: 1.85, w: 3.93, h: 4.2, fill: { color: WHITE }, line: { color: RULE, width: 1 } });
    text(s, p, { x: x + 0.25, y: 2.05, w: 3.4, h: 0.5, fontSize: 24, bold: true });
    text(s, pct + " %", { x: x + 0.25, y: 2.65, w: 3.4, h: 0.7, fontSize: 28, bold: true, color: ACCENT });
    text(s, "맡은 일", { x: x + 0.25, y: 3.55, w: 3.4, h: 0.4, fontSize: 16, bold: true, color: MUTED });
    bullets(s, roles.map(t => ({ text: t, options: { paraSpaceAfter: 6 } })), { x: x + 0.25, y: 4.0, w: 3.5, h: 1.9, fontSize: 17 });
  });
  text(s, "합계 100 %", { x: M, y: 6.25, w: CW, h: 0.45, fontSize: 18, bold: true, align: "right" });
  s.addNotes("[0:25] 팀원 역할과 기여도 (명세 14쪽: 합계 100 %로 표시). 기여도 최재원 50 %, 양서준 35 %, 김대현 15 % (팀 합의).\n" +
    "팀 편성은 명세 15쪽 '팀1: 최재원, 양서준, 김대현'.");
}
// 23. 참조 문헌
{
  const s = content("참조 문헌 및 코드", "개발 과정");
  const refs = [
    ["Gabor 강화", "L. Hong, Y. Wan, A. K. Jain, \"Fingerprint Image Enhancement: Algorithm and Performance Evaluation,\" IEEE TPAMI, 1998"],
    ["세선화", "T. Y. Zhang, C. Y. Suen, \"A Fast Parallel Algorithm for Thinning Digital Patterns,\" Communications of the ACM, 1984"],
    ["MCC · LSS-R", "R. Cappelli, M. Ferrara, D. Maltoni, \"Minutia Cylinder-Code,\" IEEE TPAMI, 2010"],
    ["TPS 탄성 정렬", "A. M. Bazen, S. H. Gerez, \"Fingerprint Matching by Thin-Plate Spline Modelling of Elastic Deformations,\" Pattern Recognition, 2003"],
    ["Crossing Number · 방향장", "D. Maltoni et al., Handbook of Fingerprint Recognition, Springer"],
    ["EER 추정 · DB", "D. Maio et al., \"FVC2000: Fingerprint Verification Competition,\" IEEE TPAMI, 2002"],
    ["DB", "D. Maio et al., \"FVC2002: Second Fingerprint Verification Competition,\" ICPR, 2002"],
    ["DB", "D. Maio et al., \"FVC2004: Third Fingerprint Verification Competition,\" ICBA, LNCS 3072, 2004"],
    ["DLL 규격 · 판정", "한국인터넷진흥원, 생체인식시스템 시험 · 인증 안내서 (2025.11), DLL 규격 26~29쪽 (명세 6쪽 지정) · 판정 기준 15~16쪽"],
    ["외부 라이브러리", "Qt 6.8.3, LGPL v3 (qt.io) — GUI에만 사용. Qt 외의 외부 코드는 없고, 나머지는 AI 도움을 받아 팀이 작성 (슬라이드 23)"],
    ["글꼴 · 설치 도구", "Pretendard 1.3.9, OFL 1.1 (github.com/orioncactus/pretendard) · Inno Setup 6 (jrsoftware.org)"],
    ["우리 소스 코드", "github.com/chlwodnjs33/sme3007-fingerprint-eval (알고리즘 DLL · 평가 프로그램 · 설치 파일)"],
  ];
  const rows = [[H("주제"), H("문헌 · 자원")]];
  refs.forEach(r => rows.push([C(r[0], { bold: true }), C(r[1])]));
  table(s, rows, { x: M, y: 1.7, w: CW, colW: [2.3, CW - 2.3], rowH: 0.37, fontSize: 13 });
  s.addNotes("[0:20] 참조 문헌 (PROJECT.md 8장). 서지 정보는 제출 전에 원문과 한 번 더 대조한다.\n" +
    "Qt 외의 외부 코드는 가져다 쓰지 않았고, 논문의 방법을 AI 도움을 받아 직접 구현했다 (슬라이드 23). KISA 안내서 쪽 번호는 명세 6쪽(규격 p26–p29)과 docs/AUDIT.md(판정 15~16쪽) 기준.\n" +
    " 라이선스 고지는 설치본 THIRD_PARTY_NOTICES.txt.");
}
// 25. 마무리
{
  const s = cover("개발 과정");
  text(s, "정리", { x: M, y: 0.8, w: 6, h: 0.5, fontSize: 20, color: "C7D2FE", bold: true });
  const items = [
    ["지문인식 알고리즘", "특징점 추출과 점수 4개 결합, 평균 EER 4.24 %"],
    ["평가 프로그램", "명세 평가 항목 9개 구현, 오류가 있는 DLL도 끝까지 평가"],
    ["객체지향 설계", "바뀌는 부분을 추상 클래스로 분리, 단위 테스트 검사 1,333건으로 검증"],
  ];
  items.forEach((it, i) => {
    const y = 1.6 + i * 1.05;
    text(s, it[0], { x: M, y, w: 3.6, h: 0.8, fontSize: 24, bold: true, color: WHITE, valign: "middle" });
    text(s, it[1], { x: M + 3.7, y, w: CW - 3.7, h: 0.8, fontSize: 20, color: "E0E7FF", valign: "middle" });
  });
  text(s, "감사합니다", { x: M, y: 5.0, w: 8, h: 0.9, fontSize: 44, bold: true, color: WHITE });
  text(s, "질문 받겠습니다", { x: M, y: 5.95, w: 6, h: 0.5, fontSize: 20, color: "C7D2FE" });
  s.addNotes("[0:20] 정리: 알고리즘, 평가 프로그램, 객체지향 설계 세 가지. 질의응답.\n" +
    "예상 질문 대비: B4(EER 계산), B5(지표 정의), B6(DLL을 별도 프로세스에서 실행하는 이유). 시연 실패 시 B1~B3.");
}
// =====================================================================================================
pres.addSection({ title: "백업" });
// B1 정상 흐름
{
  const s = content("[백업 B1] 시연 화면", "백업");
  const shots = [["11_setup.png", "1 시험 설정"], ["12_rules.png", "2 시험 규칙"], ["13_run_ready.png", "3 실행 (준비)"],
                 ["15_run_done.png", "3 실행 (완료)"], ["16_results.png", "4 결과"], ["19_report_done.png", "5 리포트"]];
  shots.forEach((sh, i) => {
    const col = i % 3, row = Math.floor(i / 3);
    const x = M + col * 4.1, y = 1.6 + row * 2.7;
    image(s, SHOT + sh[0], x, y, 3.93, 2.25);
    caption(s, sh[1], { x, y: y + 2.3, w: 3.93, h: 0.25, fontSize: 12 });
  });
  s.addNotes("시연 실패 대비 (백업). docs/design/after/ 캡처를 순서대로 넘기며 슬라이드 19 노트의 순서대로 설명한다.\n" +
    "캡처는 FpEval.exe --screenshot 으로 같은 입력(64비트 FpAlgo.dll + FVC2002 DB3)을 넣고 찍었다.");
}
// B2 오류 감지
{
  const s = content("[백업 B2] 오류 감지 화면", "백업");
  image(s, SHOT + "21_run_errors.png", M, 1.75, 6.0, 3.75);
  caption(s, "3 실행: 충돌 14건, 워커를 다시 띄우고 평가 계속", { x: M, y: 5.55, w: 6.0, h: 0.3, fontSize: 14 });
  image(s, SHOT + "22_results_errors.png", 6.73, 1.75, 6.0, 3.75);
  caption(s, "4 결과: 결과 무효 (FTE · FTA 5 % 이상), 호출 오류 14건", { x: 6.73, y: 5.55, w: 6.0, h: 0.3, fontSize: 14 });
  s.addNotes("시연 실패 대비 (백업). dummy_crash.dll: 일부 영상에서 널 포인터에 쓰거나(등록 · 인식) abort하는(비교) 시험용 DLL. 평가는 끝까지 진행되고 결과는 '결과 무효'로 판정.\n" +
    "이 캡처는 64비트 dummy_crash.dll로 찍어서, 시연 영상(설치 폴더의 32비트판)과 비트 수만 다르다(EER 44.365 %, 충돌 14건은 같다). 영상 대신 쓸 때는 비트 수를 말하지 않는다.\n" +
    "근거: docs/design/after/21_run_errors.png, 22_results_errors.png, 23_results_failure_list.png.");
}
// B3 리포트
{
  const s = content("[백업 B3] 리포트 화면", "백업");
  // 세 장을 같은 높이로: HTML A4(1190 × 1684), Word 캡처(622 × 826)
  const ph = 4.75, hw = ph * 1190 / 1684, dw = ph * 622 / 826, gap = 0.35;
  const pages = [["report_page1.png", "report.html 1쪽", hw], ["report_page2_clean.png", "report.html 2쪽", hw], ["report_docx_page1.png", "report.docx 1쪽 (Word)", dw]];
  let px = M;
  pages.forEach(p => {
    image(s, A + p[0], px, 1.75, p[2], ph);
    caption(s, p[1], { x: px, y: 1.75 + ph + 0.08, w: p[2], h: 0.3, fontSize: 14, align: "center" });
    px += p[2] + gap;
  });
  s.addNotes("시연 실패 대비 (백업). report.html 1·2쪽(Edge 인쇄, 12-05 실행)과 Word 리포트(report.docx를 Word로 연 화면, 12-07 실행). 같은 조건(FVC2002 모든 순서쌍)으로 두 번 돌린 것이라 EER 1.582 %로 같다.\n" +
    "Word 리포트 원본: docs/presentation/evidence/report_FVC2002_all/run_20261207_180308/report/report.docx (FpEvalCli --preset all, EER 1.582 %).");
}
// B4 EER 계산
{
  const s = content("[백업 B4] EER 계산 방법", "백업");
  bullets(s, [
    "t₁ = FNMR(t) ≤ FMR(t)를 만족하는 가장 큰 t,  t₂ = FNMR(t) ≥ FMR(t)를 만족하는 가장 작은 t",
    "두 점 중 FMR + FNMR이 작은 쪽의 [EER_low, EER_high]를 고르고 EER = (low + high) / 2",
    "FMR(t) = FNMR(t)인 t가 있으면 그 값 (t₁ = t₂ = t)",
    "EER은 실패 포함 (8쪽 EER), EER*은 성공한 비교만 (명세 점수는 EER)",
  ], { x: M, y: 1.8, w: CW, h: 1.9, fontSize: 18 });
  const rows = [[H("FVC2002 DB3 (모든 순서쌍)"), H("값", { align: "right" })],
    [C("t₁ / t₂"), C("0.638 / 0.639", { align: "right" })],
    [C("[EER_low, EER_high]"), C("[1.429 %, 1.736 %]", { align: "right" })],
    [C("EER = (low + high) / 2", { bold: true }), C("1.582 %", { align: "right", bold: true, color: ACCENT })],
    [C("EER*"), C("1.582 % (실패 0건이라 같음)", { align: "right" })]];
  table(s, rows, { x: M, y: 3.95, w: CW, colW: [6.0, CW - 6.0], rowH: 0.48, fontSize: 16 });
  s.addNotes("질문 대비 (백업). 값 출처: assets/metrics_FVC2002_DB3_B.csv (EER_t1 0.638, EER_t2 0.639, EER_low 0.01428571, EER_high 0.01736111, EER 0.01582341, EER_star 0.01582341).\n" +
    "코드: eval/core/src/FvcEerEstimator.cpp, 손 계산 테스트 testFvcFirstBranch.");
}
// B5 지표 정의
{
  const s = content("[백업 B5] 지표 정의", "백업");
  const rows = [[H("지표"), H("정의")],
    [C("FTE", { bold: true }), C("N_EF / N_Enroll — 등록 템플릿을 만들지 못한 비율")],
    [C("FTA", { bold: true }), C("인식 템플릿을 만들지 못한 비율 (N_EF 또는 N_MF로 집계 선택)")],
    [C("REJ", { bold: true }), C("N_MF / 실제 수행한 비교 수 (본인 · 타인 따로)")],
    [C("FMR(t)", { bold: true }), C("N_I,s≥t / N_I — 타인을 받아들이는 비율")],
    [C("FNMR(t)", { bold: true }), C("(N_G,EF + N_G,MF + N_G,s<t) / N_G — 본인을 거부하는 비율")],
    [C("ZeroFMR", { bold: true }), C("FMR = 0에서 가장 낮은 FNMR")],
    [C("ZeroFNMR", { bold: true }), C("FNMR = 0에서 가장 낮은 FMR")],
    [C("FMR100 / FMR1000", { bold: true }), C("FMR ≤ 1 % / ≤ 0.1 %에서 가장 낮은 FNMR")]];
  table(s, rows, { x: M, y: 1.75, w: CW, colW: [2.6, CW - 2.6], rowH: 0.56, fontSize: 16 });
  s.addNotes("질문 대비 (백업). 명세 7~9쪽. 코드와의 줄 단위 대조는 docs/AUDIT.md 2절.");
}
// B6 왜 별도 프로세스인가
{
  const s = content("[백업 B6] DLL 별도 프로세스 실행", "백업");
  box(s, M, 1.9, 5.95, 1.7, "같은 프로세스에서 부르면", "DLL이 메모리를 잘못 건드리면 평가 프로그램 전체가 죽는다\n멈춘 DLL을 끊을 방법이 없다 (스레드 강제 종료는 위험)",
      { fill: "FDF1F0", line: "F3C7C2", titleColor: BAD, bodySize: 16, bodyColor: INK });
  box(s, 6.78, 1.9, 5.953, 1.7, "별도 프로세스(AlgoHost)에서 부르면", "죽는 것은 호스트 하나 → '충돌'로 기록하고 다시 띄운다\n시간을 넘기면 프로세스를 끝낸다 → '시간 초과'",
      { fill: "EEF6F0", line: "C7E3CF", titleColor: OK, bodySize: 16, bodyColor: INK });
  bullets(s, ["워커마다 호스트 1개, 이름 있는 파이프로 요청 · 응답", "Job 객체: 평가 프로그램이 끝나면 호스트도 함께 정리 (호스트를 처음부터 Job 안에서 만든다)",
              "보호 페이지: 입력 · 출력 버퍼 뒤에 접근 금지 페이지를 붙여 넘겨 읽기 · 쓰기를 바로 잡는다"],
          { x: M, y: 3.95, w: CW, h: 2.2, fontSize: 18 });
  s.addNotes("질문 대비 (백업). 코드: eval/core/src/AlgoWorker.cpp(HostConnection, Job), eval/host/(AlgorithmHost, GuardedBuffer, SafeCall, PipeChannel).");
}

// 한글 단어가 줄 끝에서 쪼개지지 않게: 모든 문단에 eaLnBrk="0"
async function noKoreanWordBreak(file) {
  const JSZip = require("jszip");
  const fs = require("fs");
  const zip = await JSZip.loadAsync(fs.readFileSync(file), { createFolders: false });
  const names = Object.keys(zip.files).filter(n => /^ppt\/(slides|slideLayouts|slideMasters)\/[^/]+\.xml$/.test(n));
  for (const n of names) {
    let x = await zip.file(n).async("string");
    x = x.replace(/<a:pPr(?![^>]*eaLnBrk)/g, '<a:pPr eaLnBrk="0"');
    x = x.replace(/<a:p>(?!<a:pPr)/g, '<a:p><a:pPr eaLnBrk="0"/>');
    zip.file(n, x);
  }
  // 폴더 항목은 클라우드 열기에서 문제가 되므로 항목 자체만 뺀다 (zip.remove는 하위 파일까지 지움)
  for (const n of Object.keys(zip.files)) if (zip.files[n].dir) delete zip.files[n];
  fs.writeFileSync(file, await zip.generateAsync({ type: "nodebuffer", compression: "DEFLATE" }));
}

pres.writeFile({ fileName: OUT }).then(async () => {
  await applyTheme(OUT, THEME);
  await noKoreanWordBreak(OUT);
  console.log("written", OUT);
});
