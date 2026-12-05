public class Sample1 {
    private final int value = 1;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample1().add(1));
    }
}
