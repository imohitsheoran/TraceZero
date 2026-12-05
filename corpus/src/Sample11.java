public class Sample11 {
    private final int value = 11;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample11().add(1));
    }
}
