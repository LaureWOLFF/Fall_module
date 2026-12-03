package com.example.esp32.model;

import java.io.IOException;
import java.io.UncheckedIOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.time.Duration;
import java.util.ArrayList;
import java.util.Collection;
import java.util.Comparator;
import java.util.List;
import java.util.concurrent.CopyOnWriteArrayList;

/**
 * Historique des chutes d'un utilisateur, conservé dans un fichier :
 *   <dossier personnel>/.esp32-controller/falls-<utilisateur>.csv
 * Il survit donc à la fermeture de l'application et à la déconnexion Bluetooth.
 */
public class FallHistoryStore {

    /** On garde au plus ce nombre de chutes : les plus anciennes sont supprimées en premier. */
    public static final int MAX_RECORDS = 500;

    /** Deux chutes de même numéro à moins de 5 s d'écart sont la même chute (renvoyée par l'ESP32). */
    private static final long DUPLICATE_WINDOW_SECONDS = 5;

    private final Path file;
    private final List<FallRecord> records = new ArrayList<>();   // du plus récent au plus ancien
    private final List<Runnable> listeners = new CopyOnWriteArrayList<>();
    private String loadError;

    public FallHistoryStore(String username) {
        String safeName = username.replaceAll("[^A-Za-z0-9_-]", "_");
        this.file = Path.of(System.getProperty("user.home"), ".esp32-controller", "falls-" + safeName + ".csv");
        load();
    }

    // ---------- Lecture ----------

    /** Copie de l'historique, du plus récent au plus ancien. */
    public synchronized List<FallRecord> all() {
        return new ArrayList<>(records);
    }

    /** Message d'erreur si le fichier n'a pas pu être lu au démarrage (sinon null). */
    public String getLoadError() {
        return loadError;
    }

    // ---------- Modification ----------

    /** Ajoute une chute. Retourne false si elle était déjà présente (doublon). */
    public synchronized boolean add(FallRecord record) {
        for (FallRecord existing : records) {
            boolean sameId = existing.id() == record.id();
            long gap = Math.abs(Duration.between(existing.date(), record.date()).getSeconds());
            if (sameId && gap <= DUPLICATE_WINDOW_SECONDS) return false;
        }

        records.add(record);
        records.sort(Comparator.comparing(FallRecord::date).reversed());
        while (records.size() > MAX_RECORDS) records.remove(records.size() - 1);

        try {
            save();
        } finally {
            fireChanged();
        }
        return true;
    }

    /** Supprime les chutes données. */
    public synchronized void remove(Collection<FallRecord> toRemove) {
        records.removeAll(toRemove);
        try {
            save();
        } finally {
            fireChanged();
        }
    }

    /** Efface tout l'historique. */
    public synchronized void clear() {
        records.clear();
        try {
            save();
        } finally {
            fireChanged();
        }
    }

    // ---------- Notification des fenêtres ouvertes ----------

    /** Appelé après chaque modification (depuis le thread qui modifie : ne pas y faire de travail long). */
    public void addChangeListener(Runnable listener) { listeners.add(listener); }

    public void removeChangeListener(Runnable listener) { listeners.remove(listener); }

    private void fireChanged() {
        for (Runnable l : listeners) l.run();
    }

    // ---------- Fichier ----------

    private void load() {
        if (!Files.exists(file)) return;
        try {
            for (String line : Files.readAllLines(file, StandardCharsets.UTF_8)) {
                FallRecord r = FallRecord.fromLine(line);
                if (r != null) records.add(r);
            }
            records.sort(Comparator.comparing(FallRecord::date).reversed());
            while (records.size() > MAX_RECORDS) records.remove(records.size() - 1);
        } catch (IOException e) {
            loadError = "Lecture de l'historique impossible : " + e.getMessage();
        }
    }

    /** Écrit dans un fichier temporaire puis le renomme : un arrêt en plein milieu n'abîme pas l'historique. */
    private void save() {
        try {
            Files.createDirectories(file.getParent());
            Path tmp = file.resolveSibling(file.getFileName() + ".tmp");

            List<String> lines = new ArrayList<>();
            for (FallRecord r : records) lines.add(r.toLine());
            Files.write(tmp, lines, StandardCharsets.UTF_8);

            try {
                Files.move(tmp, file, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
            } catch (AtomicMoveNotSupportedException e) {
                Files.move(tmp, file, StandardCopyOption.REPLACE_EXISTING);
            }
        } catch (IOException e) {
            throw new UncheckedIOException("Sauvegarde de l'historique impossible", e);
        }
    }
}