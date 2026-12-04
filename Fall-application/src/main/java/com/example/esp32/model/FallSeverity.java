package com.example.esp32.model;

import java.text.Normalizer;
import java.util.Locale;

/** Type d'événement détecté : perte d'équilibre, chute, ou chute avec alerte. */
public enum FallSeverity {
    UNKNOWN("Non qualifié"),
    LOSS_OF_BALANCE("Perte d'équilibre"),
    FALL_OK("Chute"),
    FALL_ALERT("Chute avec risque de perte de connaissance");

    private final String label;

    FallSeverity(String label) { this.label = label; }

    public String label() { return label; }

    /** Texte affiché dans le tableau et la liste déroulante. */
    @Override
    public String toString() { return label; }

    /** Relit la valeur enregistrée dans le fichier (les anciens noms MINOR et SEVERE sont repris). */
    public static FallSeverity fromName(String name) {
        if (name == null) return UNKNOWN;
        return switch (name.trim()) {
            case "MINOR" -> FALL_OK;
            case "SEVERE" -> FALL_ALERT;
            default -> {
                try { yield FallSeverity.valueOf(name.trim()); }
                catch (RuntimeException e) { yield UNKNOWN; }
            }
        };
    }

    /**
     * Type annoncé par l'ESP32 dans le champ EVT. Tolérant : majuscules, accents et séparateurs ignorés.
     * C'EST ICI qu'on adapte les mots si l'ESP32 envoie d'autres valeurs.
     */
    public static FallSeverity fromCode(String code) {
        if (code == null) return UNKNOWN;
        String c = Normalizer.normalize(code, Normalizer.Form.NFD)
                .replaceAll("\\p{M}", "")
                .replaceAll("[^A-Za-z]", "")
                .toUpperCase(Locale.ROOT);
        return switch (c) {
            case "BALANCE" -> LOSS_OF_BALANCE;
            case "FALL_OK" , "FALLOK"-> FALL_OK;
            case "FALL_ALERT", "FALLALERT" -> FALL_ALERT;
            default -> UNKNOWN;
        };
    }
}