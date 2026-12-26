---
trigger: glob
globs: "frontend/**"
---

# React Workbench Rules

- Use React 19 with TypeScript strict mode (`strict: true`, no `any`).
- Use TradingView `lightweight-charts` v5 API ONLY:
  - Create series via `chart.addSeries(CandlestickSeries, options)` (never deprecated v4 `chart.addCandlestickSeries`).
  - Attach markers via `createSeriesMarkers(series, markers)` (never deprecated v4 `series.setMarkers`).
- Format with Prettier and lint with ESLint.
