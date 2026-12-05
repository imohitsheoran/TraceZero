public class Sample6 {
    private final int value = 6;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample6().add(1));
    }
}
