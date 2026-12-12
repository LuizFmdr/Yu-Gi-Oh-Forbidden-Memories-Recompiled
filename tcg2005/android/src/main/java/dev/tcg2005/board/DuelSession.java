package dev.tcg2005.board;

/** Main-thread adapter. Return a fresh snapshot after submitting a single current ID.
 * Keep the same snapshot object until the decision changes. Never retain a View or Activity.
 */
public interface DuelSession extends AutoCloseable {
    Board current();
    void submit(String choiceId);
    default void resume() {}
    default void pause() {}
    @Override default void close() {}
}
