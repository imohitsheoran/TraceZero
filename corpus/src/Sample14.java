public class Sample14 {
    private final int value = 14;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample14().add(1));
    }
}
