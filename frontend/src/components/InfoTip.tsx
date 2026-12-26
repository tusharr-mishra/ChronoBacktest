interface InfoTipProps {
  text: string;
}

export function InfoTip({ text }: InfoTipProps) {
  return (
    <span className="cb-tip" tabIndex={0} aria-label={text}>
      <span className="cb-tip-icon">?</span>
      <span className="cb-tip-bubble" role="tooltip">
        {text}
      </span>
    </span>
  );
}
