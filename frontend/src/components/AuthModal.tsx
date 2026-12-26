import { useState, type FormEvent } from "react";
import { X } from "lucide-react";

import { apiClient, setStoredToken } from "../api/client";
import type { UserDTO } from "../api/types";

interface AuthModalProps {
  open: boolean;
  onClose: () => void;
  onAuthenticated: (user: UserDTO) => void;
}

export function AuthModal({ open, onClose, onAuthenticated }: AuthModalProps) {
  const [mode, setMode] = useState<"login" | "register">("login");
  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [error, setError] = useState<string | null>(null);
  const [submitting, setSubmitting] = useState(false);

  if (!open) {
    return null;
  }

  const handleSubmit = async (e: FormEvent) => {
    e.preventDefault();
    setError(null);
    setSubmitting(true);
    try {
      const res =
        mode === "login"
          ? await apiClient.login(email, password)
          : await apiClient.register(email, password);
      setStoredToken(res.access_token);
      onAuthenticated(res.user);
      setEmail("");
      setPassword("");
      onClose();
    } catch (err) {
      setError(err instanceof Error ? err.message : "Authentication failed");
    } finally {
      setSubmitting(false);
    }
  };

  return (
    <div className="cb-drawer-backdrop" onClick={onClose}>
      <div
        className="cb-panel"
        style={{
          margin: "auto",
          width: "min(420px, 92vw)",
          border: "2px solid #ec4899",
          background: "#0b0b0f",
        }}
        onClick={(e) => e.stopPropagation()}
        role="dialog"
        aria-label="Account sign in"
      >
        <div className="cb-panel-header">
          <h2 className="cb-panel-title">
            {mode === "login" ? "Sign In" : "Create Account"}
          </h2>
          <button
            type="button"
            className="cb-btn-outline"
            style={{ padding: "4px 7px" }}
            onClick={onClose}
            aria-label="Close"
          >
            <X size={15} />
          </button>
        </div>

        <form onSubmit={(e) => void handleSubmit(e)} className="cb-stack" style={{ gap: 14 }}>
          {error && <div className="cb-error-banner">{error}</div>}

          <label className="cb-field">
            <span className="cb-field-label">Email</span>
            <input
              type="email"
              required
              className="cb-input"
              value={email}
              onChange={(e) => setEmail(e.target.value)}
              placeholder="you@example.com"
            />
          </label>

          <label className="cb-field">
            <span className="cb-field-label">Password (min 8 chars)</span>
            <input
              type="password"
              required
              minLength={8}
              className="cb-input"
              value={password}
              onChange={(e) => setPassword(e.target.value)}
              placeholder="••••••••"
            />
          </label>

          <button type="submit" disabled={submitting} className="cb-btn-primary">
            {submitting
              ? "Please wait..."
              : mode === "login"
                ? "Sign In"
                : "Create Account"}
          </button>

          <button
            type="button"
            className="cb-btn-secondary"
            onClick={() => {
              setMode((m) => (m === "login" ? "register" : "login"));
              setError(null);
            }}
          >
            {mode === "login"
              ? "Need an account? Register"
              : "Already have an account? Sign In"}
          </button>
        </form>
      </div>
    </div>
  );
}
