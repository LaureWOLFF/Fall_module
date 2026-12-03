package com.example.esp32.model;

import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.time.temporal.ChronoUnit;
import java.util.Locale;

/** Une chute enregistrée dans l'historique : date exacte (à la seconde), numéro envoyé par l'ESP32, probabilité. */
public record FallRecord(LocalDateTime date, int id, double probability) {

    public FallRecord {
        date = date.truncatedTo(ChronoUnit.SECONDS);
    }

    /** Une ligne du fichier : "2026-11-20T08:16:57;1;1.000". */
    public String toLine() {
        return date.format(DateTimeFormatter.ISO_LOCAL_DATE_TIME) + ";" + id + ";"
                + String.format(Locale.ROOT, "%.3f", probability);
    }

    /** Retourne null si la ligne est illisible. */
    public static FallRecord fromLine(String line) {
        try {
            String[] parts = line.trim().split(";");
            if (parts.length != 3) return null;
            return new FallRecord(
                    LocalDateTime.parse(parts[0]),
                    Integer.parseInt(parts[1]),
                    Double.parseDouble(parts[2]));
        } catch (RuntimeException e) {
            return null;
        }
    }
}