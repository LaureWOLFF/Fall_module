package com.example.esp32.model;

import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.time.temporal.ChronoUnit;
import java.util.Locale;

/** Une chute enregistrée dans l'historique : date exacte (à la seconde), gravité, numéro envoyé par l'ESP32, probabilité. */
public record FallRecord(LocalDateTime date, FallSeverity severity, int id, double probability) {

    public FallRecord {
        date = date.truncatedTo(ChronoUnit.SECONDS);
        severity = (severity != null) ? severity : FallSeverity.UNKNOWN;
    }

    /** Une ligne du fichier : "2026-11-20T08:16:57;FALL_ALERT;1;1.000". */
    public String toLine() {
        return date.format(DateTimeFormatter.ISO_LOCAL_DATE_TIME)
                + ";" + severity.name()
                + ";" + id
                + ";" + String.format(Locale.ROOT, "%.3f", probability);
    }

    /** Retourne null si la ligne est illisible. Compatible avec l'ancien format à 3 colonnes. */
    public static FallRecord fromLine(String line) {
        try {
            String[] parts = line.trim().split(";");
            if (parts.length == 4) {
                return new FallRecord(
                        LocalDateTime.parse(parts[0]),
                        FallSeverity.fromName(parts[1]),
                        Integer.parseInt(parts[2]),
                        Double.parseDouble(parts[3]));
            }
            if (parts.length == 3) {
                return new FallRecord(
                        LocalDateTime.parse(parts[0]),
                        FallSeverity.UNKNOWN,
                        Integer.parseInt(parts[1]),
                        Double.parseDouble(parts[2]));
            }
            return null;
        } catch (RuntimeException e) {
            return null;
        }
    }
}