public class Sample2 {
    private final int value = 2;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample2().add(1));
    }
}
