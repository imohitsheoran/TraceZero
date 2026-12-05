public class Sample17 {
    private final int value = 17;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample17().add(1));
    }
}
